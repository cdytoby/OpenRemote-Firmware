#include "ui/page_transition.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "model/runtime_pages.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/page_dots.h"
#include "ui/page_snapshots.h"
#include "ui/page_strip.h"
#include "ui/page_ui.h"

bool pageTransitionSwitching = false;
bool pageTransitionActive = false;

/*
  Page transitions for every swipe style but Glide (5.93). A layer above the
  strip (below the title bar and dots) holds two images, the page being left
  and the page arriving, both snapshots, plus a shade for Stack. The strip
  switches instantly underneath it; the animation then moves only the images,
  and the page change itself is applied by servicePageStripChange() once the
  layer is gone. Each frame is two image copies, whatever the pages contain.
*/
static lv_obj_t *pageTransitionLayer = nullptr;
static lv_obj_t *pageTransitionFrom = nullptr;
static lv_obj_t *pageTransitionShade = nullptr;
static lv_obj_t *pageTransitionTo = nullptr;
static int8_t pageTransitionDirection = 1;
static int16_t pageTransitionDotFromX = 0;
static int16_t pageTransitionDotToX = 0;

void createPageTransitionLayer(lv_obj_t *parent) {
  pageTransitionLayer = lv_obj_create(parent);
  lv_obj_remove_style_all(pageTransitionLayer);
  lv_obj_set_size(pageTransitionLayer, LCD_W, LCD_H);
  lv_obj_set_pos(pageTransitionLayer, 0, 0);
  lv_obj_set_style_bg_color(pageTransitionLayer, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(pageTransitionLayer, LV_OPA_COVER, 0);
  lv_obj_clear_flag(pageTransitionLayer, LV_OBJ_FLAG_SCROLLABLE);
  // Clickable, so a tap during a transition lands here and not on a page.
  lv_obj_add_flag(pageTransitionLayer, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(pageTransitionLayer, LV_OBJ_FLAG_HIDDEN);

  pageTransitionFrom = lv_img_create(pageTransitionLayer);
  pageTransitionShade = lv_obj_create(pageTransitionLayer);
  lv_obj_remove_style_all(pageTransitionShade);
  lv_obj_set_size(pageTransitionShade, LCD_W, LCD_H);
  lv_obj_set_style_bg_color(pageTransitionShade, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(pageTransitionShade, LV_OPA_TRANSP, 0);
  pageTransitionTo = lv_img_create(pageTransitionLayer);
  lv_obj_t *parts[] = {pageTransitionFrom, pageTransitionShade, pageTransitionTo};
  for (lv_obj_t *part : parts) {
    lv_obj_clear_flag(part, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(part, LV_OBJ_FLAG_SCROLLABLE);
  }
}

// Moves the strip to `target` without animation and queues the page change,
// as pageStripEvent() would. LVGL's tileview ignores a scroll end while the
// finger is still down - and a flick is reported while it is - so the active
// tile is set here as well.
static void switchPageStripInstantly(uint8_t target) {
  pageTransitionSwitching = true;
  lv_obj_set_tile(pageStrip, pageUi[target].tile, LV_ANIM_OFF);
  reinterpret_cast<lv_tileview_t *>(pageStrip)->tile_act = pageUi[target].tile;
  pageTransitionSwitching = false;
  pageStripPendingPage = target;
  pageStripChangePending = true;
}

static void pageTransitionAnimExec(void *var, int32_t value) {
  (void)var;
  float t = (float)value / 1024.0f;   // may pass 1.0 on Stack's overshoot
  int dir = pageTransitionDirection;
  switch (pageSwipeStyle) {
    case PAGE_SWIPE_SNAP:
      lv_obj_set_x(pageTransitionFrom, (lv_coord_t)(-dir * LCD_W * t));
      lv_obj_set_x(pageTransitionTo, (lv_coord_t)(dir * LCD_W * (1.0f - t)));
      break;
    case PAGE_SWIPE_STACK: {
      // The old page eases back a quarter of the way and darkens; the new one
      // arrives over it.
      float under = t > 1.0f ? 1.0f : t;
      lv_obj_set_x(pageTransitionFrom, (lv_coord_t)(-dir * LCD_W * 0.25f * under));
      lv_obj_set_style_bg_opa(pageTransitionShade, (lv_opa_t)(150.0f * under), 0);
      lv_obj_set_x(pageTransitionTo, (lv_coord_t)(dir * LCD_W * (1.0f - t)));
      break;
    }
    case PAGE_SWIPE_FADE:
      lv_obj_set_style_img_opa(pageTransitionTo, (lv_opa_t)(255.0f * (t > 1.0f ? 1.0f : t)), 0);
      break;
    default:
      break;
  }
  if (pageDotsActive && lv_obj_is_valid(pageDotsActive)) {
    float d = t > 1.0f ? 1.0f : t;
    lv_obj_set_x(pageDotsActive, pageTransitionDotFromX +
                 (lv_coord_t)((pageTransitionDotToX - pageTransitionDotFromX) * d));
  }
}

static void pageTransitionAnimReady(lv_anim_t *a) {
  (void)a;
  lv_obj_add_flag(pageTransitionLayer, LV_OBJ_FLAG_HIDDEN);
  pageTransitionActive = false;
  positionPageDotsActive();
  lastWakeMs = millis();
}

/*
  Goes to `target` in the chosen style. Glide keeps the strip's own animated
  scroll. If either snapshot cannot be had, it falls back to an instant change
  rather than slide live pages.
*/
void startPageTransition(uint8_t target) {
  if (!pageStrip || target >= pageCount || target == currentPage ||
      pageTransitionActive || pageStripRendering) return;
  if (pageSwipeStyle == PAGE_SWIPE_GLIDE) {
    pageStripPendingPage = target;
    lv_obj_set_tile(pageStrip, pageUi[target].tile, LV_ANIM_ON);
    return;
  }
  uint8_t from = currentPage;
  bool animate = pageSwipeStyle != PAGE_SWIPE_NONE && pageTransitionLayer &&
                 from < PAGE_SLOT_COUNT && target < PAGE_SLOT_COUNT;
  if (animate) {
    uint32_t started = millis();
    if (!pageSnapshots[from].valid || pageSnapshots[from].stale) takePageSnapshot(from);
    if (!pageSnapshots[target].valid) takePageSnapshot(target);
    animate = pageSnapshots[from].valid && pageSnapshots[target].valid;
    uint32_t took = millis() - started;
    if (took) Serial.printf("Page transition: snapshots retaken in %lu ms\n", (unsigned long)took);
  }
  if (!animate) {
    switchPageStripInstantly(target);
    return;
  }

  pageTransitionDirection = target > from ? 1 : -1;
  lv_img_set_src(pageTransitionFrom, &pageSnapshots[from].dsc);
  lv_img_set_src(pageTransitionTo, &pageSnapshots[target].dsc);
  lv_obj_set_pos(pageTransitionFrom, 0, 0);
  lv_obj_set_pos(pageTransitionTo,
                 pageSwipeStyle == PAGE_SWIPE_FADE ? 0 : pageTransitionDirection * LCD_W, 0);
  lv_obj_set_style_img_opa(pageTransitionTo,
                           pageSwipeStyle == PAGE_SWIPE_FADE ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
  lv_obj_set_style_bg_opa(pageTransitionShade, LV_OPA_TRANSP, 0);
  pageTransitionDotFromX = PAGE_DOT_INSET + from * PAGE_DOT_PITCH;
  pageTransitionDotToX = PAGE_DOT_INSET + target * PAGE_DOT_PITCH;
  lv_obj_clear_flag(pageTransitionLayer, LV_OBJ_FLAG_HIDDEN);
  pageTransitionActive = true;
  switchPageStripInstantly(target);

  lv_anim_t a;
  lv_anim_init(&a);
  lv_anim_set_var(&a, pageTransitionLayer);
  lv_anim_set_values(&a, 0, 1024);
  lv_anim_set_exec_cb(&a, pageTransitionAnimExec);
  lv_anim_set_ready_cb(&a, pageTransitionAnimReady);
  lv_anim_set_time(&a, pageSwipeMs);
  switch (pageSwipeStyle) {
    case PAGE_SWIPE_SNAP:  lv_anim_set_path_cb(&a, lv_anim_path_ease_out); break;
    case PAGE_SWIPE_STACK: lv_anim_set_path_cb(&a, lv_anim_path_overshoot); break;
    default:               lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out); break;   // Fade
  }
  lv_anim_start(&a);
}
