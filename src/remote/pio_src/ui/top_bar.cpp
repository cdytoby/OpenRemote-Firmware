#include "ui/top_bar.h"

#include <Arduino.h>
#include <lvgl.h>

#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/device_picker.h"
#include "ui/page_ui.h"
#include "ui/status_bar.h"

/*
  The top bar - the title and the status pill (clock/battery) - is a single
  object shared by every page (see its creation, once, beside pageDotsBar),
  not part of the page tiles the pageStrip drags. It survives every page
  render untouched: renderTopBar() below updates it in place rather than
  rebuilding it, which is what keeps the pill genuinely fixed on screen while
  pages swipe underneath it, and lets a changed title animate instead of
  jumping.
*/
static lv_obj_t *topBarTitleLabel = nullptr;
static lv_obj_t *topBarDownHint = nullptr;
static bool topBarAllowDevices = false;
static char topBarCurrentTitle[40] = "";
static char topBarPendingTitle[40] = "";

// Which side the incoming title arrives from: +1 from the right (the page
// strip moved forwards), -1 from the left. Set from the swipe that caused
// the change, so the name travels the same way the pages and dots do.
int8_t topBarTitleSlideDirection = 1;
static const int32_t TOP_BAR_TITLE_SLIDE = 18;

static void topBarTitleOpacityExec(void *target, int32_t value) {
  lv_obj_t *label = static_cast<lv_obj_t *>(target);
  if (label && lv_obj_is_valid(label)) lv_obj_set_style_text_opa(label, (lv_opa_t)value, 0);
}

static void topBarTitleTranslateExec(void *target, int32_t value) {
  lv_obj_t *label = static_cast<lv_obj_t *>(target);
  if (label && lv_obj_is_valid(label)) lv_obj_set_style_translate_x(label, value, 0);
}

// Second half of the change: the new name is set while it is off to one side
// and invisible, then travels back to rest as it fades up.
static void topBarTitleSlideOutReady(lv_anim_t *animation) {
  (void)animation;
  if (!topBarTitleLabel || !lv_obj_is_valid(topBarTitleLabel)) return;
  lv_label_set_text(topBarTitleLabel, topBarPendingTitle);
  int32_t from = topBarTitleSlideDirection >= 0 ? TOP_BAR_TITLE_SLIDE : -TOP_BAR_TITLE_SLIDE;
  lv_obj_set_style_translate_x(topBarTitleLabel, from, 0);

  lv_anim_t slideIn;
  lv_anim_init(&slideIn);
  lv_anim_set_var(&slideIn, topBarTitleLabel);
  lv_anim_set_exec_cb(&slideIn, topBarTitleTranslateExec);
  lv_anim_set_values(&slideIn, from, 0);
  lv_anim_set_time(&slideIn, 170);
  lv_anim_set_path_cb(&slideIn, lv_anim_path_ease_out);
  lv_anim_start(&slideIn);

  lv_anim_t fadeIn;
  lv_anim_init(&fadeIn);
  lv_anim_set_var(&fadeIn, topBarTitleLabel);
  lv_anim_set_exec_cb(&fadeIn, topBarTitleOpacityExec);
  lv_anim_set_values(&fadeIn, 0, 255);
  lv_anim_set_time(&fadeIn, 170);
  lv_anim_set_path_cb(&fadeIn, lv_anim_path_ease_out);
  lv_anim_start(&fadeIn);
}

/*
  The title slides out the way the pages are going and the new one slides in
  behind it, rather than the text jumping from one name to the next. Starting
  values are read back from the label so a second change part-way through the
  first continues from where it actually is instead of snapping to rest.
*/
static void animateTopBarTitleChange(const char *title) {
  strlcpy(topBarPendingTitle, title, sizeof(topBarPendingTitle));
  lv_anim_del(topBarTitleLabel, topBarTitleOpacityExec);
  lv_anim_del(topBarTitleLabel, topBarTitleTranslateExec);
  int32_t fromX = lv_obj_get_style_translate_x(topBarTitleLabel, 0);
  int32_t fromOpa = (int32_t)lv_obj_get_style_text_opa(topBarTitleLabel, 0);
  int32_t toX = topBarTitleSlideDirection >= 0 ? -TOP_BAR_TITLE_SLIDE : TOP_BAR_TITLE_SLIDE;

  lv_anim_t slideOut;
  lv_anim_init(&slideOut);
  lv_anim_set_var(&slideOut, topBarTitleLabel);
  lv_anim_set_exec_cb(&slideOut, topBarTitleTranslateExec);
  lv_anim_set_values(&slideOut, fromX, toX);
  lv_anim_set_time(&slideOut, 110);
  lv_anim_set_path_cb(&slideOut, lv_anim_path_ease_in);
  lv_anim_set_ready_cb(&slideOut, topBarTitleSlideOutReady);
  lv_anim_start(&slideOut);

  lv_anim_t fadeOut;
  lv_anim_init(&fadeOut);
  lv_anim_set_var(&fadeOut, topBarTitleLabel);
  lv_anim_set_exec_cb(&fadeOut, topBarTitleOpacityExec);
  lv_anim_set_values(&fadeOut, fromOpa, 0);
  lv_anim_set_time(&fadeOut, 110);
  lv_anim_set_path_cb(&fadeOut, lv_anim_path_ease_in);
  lv_anim_start(&fadeOut);
}

// The title and its hint end where the pill begins, which moves with the
// Wi-Fi and Bluetooth symbols.
void layoutTopBarTitle() {
  if (!topBarTitleLabel) return;
  const int extra = statusPillExtraWidth();
  lv_obj_set_width(topBarTitleLabel, (clockEnabled ? 126 : 182) - extra);
  if (topBarDownHint) lv_obj_set_x(topBarDownHint, 119 - (clockEnabled ? extra : 0));
}

/*
  Puts one name on the shared bar. Split out of renderTopBar() because a
  swipe between already-rendered tiles changes which page is visible without
  re-rendering anything, and the bar still has to follow - see
  applyTopBarForBoundPage() below.
*/
static void setTopBarTitle(const char *title, bool allowDevices) {
  int titleX = 8;
  // A long title (e.g. "Backup / Restore") at 20pt doesn't fit the title's width and
  // was getting cut down to almost nothing by LV_LABEL_LONG_DOT; drop to 16pt
  // for anything past ~10 characters so it still fits and truncates gracefully.
  bool longTitle = strlen(title) > 10;

  if (!topBarTitleLabel) {
    topBarTitleLabel = lv_label_create(topBar);
    lv_label_set_long_mode(topBarTitleLabel, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(topBarTitleLabel, LV_TEXT_ALIGN_LEFT, 0);
    lv_obj_set_style_text_color(topBarTitleLabel, textPrimary(), 0);
    lv_obj_set_ext_click_area(topBarTitleLabel, 6);
    lv_obj_add_event_cb(topBarTitleLabel,
      [](lv_event_t *e) { if (topBarAllowDevices) showDevicePicker(); }, LV_EVENT_CLICKED, nullptr);
    topBarDownHint = makeLabel(topBar, LV_SYMBOL_DOWN, 119, 13, &lv_font_montserrat_10, textPrimary());
    lv_obj_set_style_text_opa(topBarDownHint, LV_OPA_60, 0);
  }
  lv_obj_set_pos(topBarTitleLabel, titleX, 9);
  layoutTopBarTitle();
  lv_obj_set_style_text_font(topBarTitleLabel,
    (allowDevices || longTitle) ? &lv_font_montserrat_16 : &lv_font_montserrat_20, 0);
  topBarAllowDevices = allowDevices;
  if (allowDevices) {
    lv_obj_add_flag(topBarTitleLabel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
  } else {
    lv_obj_clear_flag(topBarTitleLabel, LV_OBJ_FLAG_CLICKABLE | LV_OBJ_FLAG_PRESS_LOCK);
  }
  if (allowDevices) lv_obj_add_flag(topBarDownHint, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_clear_flag(topBarDownHint, LV_OBJ_FLAG_HIDDEN);

  if (strcmp(topBarCurrentTitle, title) == 0) {
    // The same title as before (a data refresh re-rendering the current
    // page, say) - just make sure it is showing, with no slide to replay.
    lv_label_set_text(topBarTitleLabel, title);
    lv_obj_set_style_text_opa(topBarTitleLabel, LV_OPA_COVER, 0);
    lv_obj_set_style_translate_x(topBarTitleLabel, 0, 0);
  } else {
    strlcpy(topBarCurrentTitle, title, sizeof(topBarCurrentTitle));
    animateTopBarTitleChange(title);
  }
}

void renderTopBar(const char *title, bool allowDevices) {
  lv_obj_set_style_bg_opa(topBar, LV_OPA_TRANSP, 0);
  ensureStatusPill();
  repositionStatusPill();
  setTopBarTitle(title, allowDevices);
  // Remembered per slot: a later swipe onto this tile re-applies this name
  // without rendering the page again.
  if (boundPageUi) {
    strlcpy(boundPageUi->title, title, sizeof(boundPageUi->title));
    boundPageUi->allowDevices = allowDevices;
  }
  // Not raised to the foreground here any more: topBar is now a direct child
  // of uiRoot, created once right after pageStrip (see its creation), and
  // that fixed position already keeps it above every page's sliding tiles.
  // Re-raising it on every render would risk popping it in front of a
  // later-created overlay - the charging animation, a backup's progress -
  // that also lives on uiRoot and is meant to cover it.
}

// Shows whatever the currently bound slot last rendered as its title. Used by
// the swipe path, which rebinds without re-rendering.
void applyTopBarForBoundPage() {
  if (!boundPageUi || !boundPageUi->title[0]) return;
  setTopBarTitle(boundPageUi->title, boundPageUi->allowDevices);
}
