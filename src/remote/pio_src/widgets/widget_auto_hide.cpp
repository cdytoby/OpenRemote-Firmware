#include "widgets/widget_auto_hide.h"

#include <Arduino.h>
#include <lvgl.h>

#include "model/runtime_pages.h"
#include "ui/activities_page.h"
#include "ui/page_layout.h"
#include "ui/page_ui.h"
#include "widgets/widget_media.h"

/*
  Auto-hiding media widgets on the current page - see captureAutoHideLayout().
  Positions are those of the finished page with everything shown; every move
  is an offset from them, so nothing drifts however often media comes and goes.
*/
struct AutoHideWidget {
  lv_obj_t *card;
  int16_t y;          // where it sits with everything shown
  int16_t height;
  int16_t pitch;      // the rows it frees: one row, or two and the gap between
  int16_t progress;   // 0 collapsed .. 256 shown
  bool shown;
};

struct AutoHideChild {
  lv_obj_t *obj;
  int16_t y;
};

static const uint8_t MAX_AUTO_HIDE_WIDGETS = 6;
static const uint8_t MAX_AUTO_HIDE_CHILDREN = 96;
static AutoHideWidget autoHideWidgets[MAX_AUTO_HIDE_WIDGETS] = {};
static uint8_t autoHideWidgetCount = 0;
static AutoHideChild autoHideChildren[MAX_AUTO_HIDE_CHILDREN] = {};
static uint8_t autoHideChildCount = 0;
static lv_obj_t *autoHideContent = nullptr;

void clearAutoHideWidgets() {
  for (uint8_t i = 0; i < MAX_AUTO_HIDE_WIDGETS; i++) lv_anim_del(&autoHideWidgets[i], nullptr);
  memset(autoHideWidgets, 0, sizeof(autoHideWidgets));
  memset(autoHideChildren, 0, sizeof(autoHideChildren));
  autoHideWidgetCount = 0;
  autoHideChildCount = 0;
  autoHideContent = nullptr;
}

void registerAutoHideWidget(lv_obj_t *card, int height, int pitch) {
  if (!card || autoHideWidgetCount >= MAX_AUTO_HIDE_WIDGETS) return;
  AutoHideWidget &widget = autoHideWidgets[autoHideWidgetCount++];
  widget.card = card;
  widget.y = (int16_t)lv_obj_get_y(card);
  widget.height = (int16_t)height;
  widget.pitch = (int16_t)pitch;
  widget.progress = 256;
  widget.shown = true;
}

/* --------------------------------------------------- auto-hiding media *
   A media-only widget placed with Auto hiding takes no rows while nothing is
   playing: everything below it moves up by its one or two rows. When media
   data arrives the widget grows from its top edge to full height while
   everything below slides back down, and the reverse when playback stops.
   The card clips its own contents, so growing reveals it top first.
 * ---------------------------------------------------------------------- */
static const uint16_t AUTO_HIDE_MOTION_MS = 420;

static void applyAutoHideLayout() {
  if (!autoHideContent || !lv_obj_is_valid(autoHideContent)) return;
  for (uint8_t i = 0; i < autoHideChildCount; i++) {
    AutoHideChild &child = autoHideChildren[i];
    if (!child.obj || !lv_obj_is_valid(child.obj)) continue;
    int offset = 0;
    AutoHideWidget *own = nullptr;
    for (uint8_t w = 0; w < autoHideWidgetCount; w++) {
      AutoHideWidget &widget = autoHideWidgets[w];
      if (widget.card == child.obj) {
        own = &widget;
        continue;
      }
      // Widgets span the full width, so anything below one's top is below it.
      if (child.y > widget.y) offset += ((256 - widget.progress) * widget.pitch) / 256;
    }
    lv_obj_set_y(child.obj, child.y - offset);
    if (own) {
      int height = (own->progress * own->height) / 256;
      lv_obj_set_height(child.obj, height);
      if (height <= 0) lv_obj_add_flag(child.obj, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_clear_flag(child.obj, LV_OBJ_FLAG_HIDDEN);
    }
  }
}

// Records the finished page, then draws it in the state playback calls for.
void captureAutoHideLayout() {
  if (!autoHideWidgetCount || !content) return;
  autoHideContent = content;
  autoHideChildCount = 0;
  // A freshly placed object's coordinates are only worked out on the next
  // layout pass; read before it, every child reports y = 0.
  lv_obj_update_layout(content);
  uint32_t children = lv_obj_get_child_cnt(content);
  for (uint32_t i = 0; i < children && autoHideChildCount < MAX_AUTO_HIDE_CHILDREN; i++) {
    lv_obj_t *obj = lv_obj_get_child(content, i);
    autoHideChildren[autoHideChildCount].obj = obj;
    autoHideChildren[autoHideChildCount].y = (int16_t)lv_obj_get_y(obj);
    for (uint8_t w = 0; w < autoHideWidgetCount; w++) {
      if (autoHideWidgets[w].card == obj) autoHideWidgets[w].y = autoHideChildren[autoHideChildCount].y;
    }
    autoHideChildCount++;
  }
  bool data = widgetMediaHasData();
  for (uint8_t w = 0; w < autoHideWidgetCount; w++) {
    autoHideWidgets[w].shown = data;
    autoHideWidgets[w].progress = data ? 256 : 0;
  }
  applyAutoHideLayout();
}

// Scroll travel follows the page's new height once a move has finished.
static void autoHideAnimReady(lv_anim_t *animation) {
  (void)animation;
  if (!autoHideContent || autoHideContent != content || !lv_obj_is_valid(content)) return;
  if (currentPage >= pageCount) return;
  PageKind kind = pages[currentPage].kind;
  if (kind != PAGE_DEVICE && kind != PAGE_ACTIVITY && kind != PAGE_ACTIVITIES) return;
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
  if (kind == PAGE_ACTIVITIES) finaliseActivitiesPageScrolling();
  else finaliseRemotePageScrolling();
}

static void autoHideAnimExec(void *var, int32_t value) {
  AutoHideWidget *widget = static_cast<AutoHideWidget *>(var);
  widget->progress = (int16_t)value;
  applyAutoHideLayout();
}

void updateAutoHideWidgets() {
  if (!autoHideWidgetCount || autoHideContent != content) return;
  bool data = widgetMediaHasData();
  for (uint8_t w = 0; w < autoHideWidgetCount; w++) {
    AutoHideWidget &widget = autoHideWidgets[w];
    if (widget.shown == data || !widget.card || !lv_obj_is_valid(widget.card)) continue;
    widget.shown = data;
    lv_anim_del(&widget, autoHideAnimExec);
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, &widget);
    lv_anim_set_exec_cb(&animation, autoHideAnimExec);
    lv_anim_set_values(&animation, widget.progress, data ? 256 : 0);
    lv_anim_set_time(&animation, AUTO_HIDE_MOTION_MS);
    lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
    lv_anim_set_ready_cb(&animation, autoHideAnimReady);
    lv_anim_start(&animation);
  }
}
