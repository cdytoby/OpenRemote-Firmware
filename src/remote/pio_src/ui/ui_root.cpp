#include "ui/ui_root.h"

#include <Arduino.h>
#include <lvgl.h>
#include "ui/cinema_wallpaper.h"

#include "display/lcd_panel.h"
#include "ui/debug_overlay.h"
#include "ui/page_dots.h"
#include "ui/page_snapshots.h"
#include "ui/page_strip.h"
#include "ui/page_transition.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/touch_diagnostics.h"

void setupUiRoot() {
  uiRoot = lv_obj_create(lv_scr_act());
  lv_obj_remove_style_all(uiRoot);
  lv_obj_set_size(uiRoot, LCD_W, LCD_H);
  lv_obj_set_style_bg_color(uiRoot, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(uiRoot, LV_OPA_COVER, 0);

  pageStrip = lv_tileview_create(uiRoot);
  lv_obj_remove_style_all(pageStrip);
  lv_obj_set_size(pageStrip, LCD_W, LCD_H);
  lv_obj_set_pos(pageStrip, 0, 0);
  lv_obj_set_style_bg_color(pageStrip, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(pageStrip, LV_OPA_COVER, 0);
  lv_obj_set_scrollbar_mode(pageStrip, LV_SCROLLBAR_MODE_OFF);
  lv_obj_clear_flag(pageStrip, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_add_flag(pageStrip, LV_OBJ_FLAG_SCROLL_MOMENTUM | LV_OBJ_FLAG_SCROLL_ONE);
  lv_obj_add_event_cb(pageStrip, pageStripEvent, LV_EVENT_VALUE_CHANGED, nullptr);

  for (uint8_t i = 0; i < PAGE_SLOT_COUNT; i++) {
    PageUi &slot = pageUi[i];
    slot.tile = lv_tileview_add_tile(pageStrip, i, 0, LV_DIR_HOR);
    lv_obj_remove_style_all(slot.tile);
    lv_obj_set_size(slot.tile, LCD_W, LCD_H);
    // lv_obj_remove_style_all() above wipes the x position the tileview
    // constructor just assigned (it's stored as a local style property), so
    // every tile ended up stacked at (0,0) instead of (i*LCD_W, 0). Restore it.
    lv_obj_set_pos(slot.tile, i * LCD_W, 0);
    lv_obj_clear_flag(slot.tile, LV_OBJ_FLAG_SCROLLABLE);

    slot.root = lv_obj_create(slot.tile);
    lv_obj_remove_style_all(slot.root);
    lv_obj_set_size(slot.root, LCD_W, LCD_H);
    lv_obj_set_pos(slot.root, 0, 0);
    lv_obj_set_style_bg_color(slot.root, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(slot.root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(slot.root, LV_OBJ_FLAG_SCROLLABLE);

    slot.wallpaper = lv_img_create(slot.root);
    lv_img_set_src(slot.wallpaper, &cinemaWallpaper);
    lv_obj_set_pos(slot.wallpaper, 0, 0);
    lv_obj_set_style_img_opa(slot.wallpaper, LV_OPA_COVER, 0);
    lv_obj_set_style_img_recolor_opa(slot.wallpaper, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(slot.wallpaper, LV_OBJ_FLAG_CLICKABLE);

    slot.content = lv_obj_create(slot.root);
    lv_obj_remove_style_all(slot.content);
    lv_obj_set_pos(slot.content, 0, 42);
    lv_obj_set_size(slot.content, LCD_W, 250);
    lv_obj_set_style_bg_color(slot.content, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(slot.content, LV_OPA_COVER, 0);
    lv_obj_add_flag(slot.content, LV_OBJ_FLAG_SCROLL_CHAIN_HOR);

    // Above root, so it covers the live page while a swipe shows it.
    PageSnapshot &snapshot = pageSnapshots[i];
    snapshot.img = lv_img_create(slot.tile);
    lv_obj_set_pos(snapshot.img, 0, 0);
    lv_obj_clear_flag(snapshot.img, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(snapshot.img, LV_OBJ_FLAG_HIDDEN);

    // No per-tile topBar or dots any more: one title/pill bar and one dots
    // bar are shared by every page (created below, after this loop), so both
    // stay still while the pages slide beneath them - see renderTopBar() and
    // drawDots().
  }

  // Resolve all tile x positions before the first call to lv_obj_set_tile().
  // This is essential because startup normally selects Activities (tile 1),
  // not the tile at the strip's initial x=0 position.
  lv_obj_update_layout(pageStrip);

  // Above the strip, below the title bar and dots created next.
  createPageTransitionLayer(uiRoot);

  // Created after the strip so it draws above the sliding tiles, and on uiRoot
  // rather than lv_layer_top() so the charging and backup overlays still cover
  // it. Not clickable itself, so a tap not on the title or the pill (both
  // clickable children) passes through to the page underneath. Shared by
  // every page rather than living inside each tile - see renderTopBar() -
  // which is what keeps the title and the status pill in one fixed place on
  // screen instead of dragging with a finger-swipe between pages.
  topBar = lv_obj_create(uiRoot);
  lv_obj_remove_style_all(topBar);
  lv_obj_set_pos(topBar, 0, 0);
  lv_obj_set_size(topBar, LCD_W, 42);
  lv_obj_set_style_bg_opa(topBar, LV_OPA_TRANSP, 0);
  lv_obj_clear_flag(topBar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(topBar, LV_OBJ_FLAG_CLICKABLE);

  pageDotsBar = lv_obj_create(uiRoot);
  lv_obj_remove_style_all(pageDotsBar);
  lv_obj_clear_flag(pageDotsBar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(pageDotsBar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(pageDotsBar, LV_OBJ_FLAG_HIDDEN);
  lv_obj_add_event_cb(pageStrip, pageStripScrollEvent, LV_EVENT_SCROLL, nullptr);
  lv_obj_add_event_cb(pageStrip, pageStripSnapshotEvent, LV_EVENT_SCROLL_BEGIN, nullptr);
  lv_obj_add_event_cb(pageStrip, pageStripSnapshotEvent, LV_EVENT_SCROLL_END, nullptr);
  lv_obj_add_event_cb(pageStrip, pageStripGestureEvent, LV_EVENT_GESTURE, nullptr);

  bindPageUi(0);

  auto createDiagnosticLabel = [](const char *text, int x, int y, int width,
                                  lv_color_t colour) {
    lv_obj_t *label = lv_label_create(uiRoot);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_color(label, colour, 0);
    lv_obj_set_style_text_opa(label, LV_OPA_COVER, 0);
    lv_obj_set_pos(label, x, y);
    lv_obj_set_width(label, width);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(label, LV_OBJ_FLAG_SCROLLABLE);
    return label;
  };

  cpuRamDiagnosticLabel = createDiagnosticLabel("CPU 0% RAM 0/0K", 3, 43, 184,
                                                lv_color_hex(0xFFD04A));
  fpsDiagnosticLabel = createDiagnosticLabel("FPS 0", 188, 43, 49,
                                             lv_color_hex(0xFF5BE1));
  lv_obj_set_style_text_align(fpsDiagnosticLabel, LV_TEXT_ALIGN_RIGHT, 0);
  accelerometerDiagnosticLabel = createDiagnosticLabel("ACC X0 Y0 Z0", 3, 55, 234,
                                                       lv_color_hex(0x42D9FF));
  splitDiagnosticLabel = createDiagnosticLabel("S 0", 3, LCD_H - 14, 92,
                                               lv_color_hex(0x36FF78));
  touchDiagnosticLabel = createDiagnosticLabel("T 0,0", 145, LCD_H - 14, 92,
                                               lv_color_hex(0xFF3C45));
  lv_obj_set_style_text_align(touchDiagnosticLabel, LV_TEXT_ALIGN_RIGHT, 0);

  for (TouchTrailPoint &point : touchTrail) {
    point.dot = lv_obj_create(uiRoot);
    lv_obj_remove_style_all(point.dot);
    lv_obj_set_size(point.dot, 6, 6);
    lv_obj_set_style_radius(point.dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(point.dot, lv_color_hex(0xFF9D2E), 0);
    lv_obj_set_style_bg_opa(point.dot, LV_OPA_COVER, 0);
    lv_obj_clear_flag(point.dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(point.dot, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(point.dot, LV_OBJ_FLAG_HIDDEN);
  }

  touchDot = lv_obj_create(uiRoot);
  lv_obj_remove_style_all(touchDot);
  lv_obj_set_size(touchDot, 44, 44);
  lv_obj_set_style_radius(touchDot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_opa(touchDot, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(touchDot, lv_color_hex(0xFF2028), 0);
  lv_obj_set_style_border_width(touchDot, 2, 0);
  lv_obj_clear_flag(touchDot, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(touchDot, LV_OBJ_FLAG_SCROLLABLE);

  const int16_t tickPositions[4][4] = {
    {19, 0, 6, 10}, {19, 34, 6, 10}, {0, 19, 10, 6}, {34, 19, 10, 6}
  };
  for (uint8_t i = 0; i < 4; i++) {
    touchReticleTicks[i] = lv_obj_create(touchDot);
    lv_obj_remove_style_all(touchReticleTicks[i]);
    lv_obj_set_pos(touchReticleTicks[i], tickPositions[i][0], tickPositions[i][1]);
    lv_obj_set_size(touchReticleTicks[i], tickPositions[i][2], tickPositions[i][3]);
    lv_obj_set_style_bg_color(touchReticleTicks[i], lv_color_hex(0xFF2028), 0);
    lv_obj_set_style_bg_opa(touchReticleTicks[i], LV_OPA_COVER, 0);
    lv_obj_clear_flag(touchReticleTicks[i], LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(touchReticleTicks[i], LV_OBJ_FLAG_SCROLLABLE);
  }
  refreshDebugOverlayVisibility();
}
