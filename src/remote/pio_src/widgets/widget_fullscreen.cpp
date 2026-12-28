#include "widgets/widget_fullscreen.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "ui/page_ui.h"
#include "widgets/widget_contents.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_motion.h"
#include "widgets/widget_refresh.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_text.h"
#include "widgets/widget_tile.h"

static const uint8_t WIDGET_EXPANDED_CAPACITY = CUSTOM_WIDGET_MAX_ELEMENTS + 1;
static WidgetInstance widgetExpandedInstances[WIDGET_EXPANDED_CAPACITY] = {};
static uint8_t widgetExpandedInstanceCount = 0;

lv_obj_t *widgetExpandedOverlay = nullptr;
bool widgetExpandedClosing = false;
static lv_area_t widgetExpandFrom = {0, 0, 0, 0};
static lv_area_t widgetExpandTo = {0, 0, 0, 0};

void refreshExpandedWidgetInstances() {
  if (!widgetExpandedOverlay || widgetExpandedClosing) return;
  for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
    refreshWidgetInstance(widgetExpandedInstances[i]);
  }
}

/* ------------------------------------------------------- expand/collapse */
static void widgetExpandAnimExec(void *target, int32_t value) {
  lv_obj_t *overlay = static_cast<lv_obj_t *>(target);
  if (!overlay || !lv_obj_is_valid(overlay)) return;
  int32_t fromX = widgetExpandFrom.x1;
  int32_t fromY = widgetExpandFrom.y1;
  int32_t fromW = lv_area_get_width(&widgetExpandFrom);
  int32_t fromH = lv_area_get_height(&widgetExpandFrom);
  int32_t toX = widgetExpandTo.x1;
  int32_t toY = widgetExpandTo.y1;
  int32_t toW = lv_area_get_width(&widgetExpandTo);
  int32_t toH = lv_area_get_height(&widgetExpandTo);
  lv_obj_set_pos(overlay,
                 fromX + ((toX - fromX) * value) / 256,
                 fromY + ((toY - fromY) * value) / 256);
  lv_obj_set_size(overlay,
                  fromW + ((toW - fromW) * value) / 256,
                  fromH + ((toH - fromH) * value) / 256);
}

static void widgetCollapseReady(lv_anim_t *animation) {
  (void)animation;
  if (widgetExpandedOverlay && lv_obj_is_valid(widgetExpandedOverlay)) {
    lv_obj_del(widgetExpandedOverlay);
  }
  widgetExpandedOverlay = nullptr;
  widgetExpandedClosing = false;
  memset(widgetExpandedInstances, 0, sizeof(widgetExpandedInstances));
  widgetExpandedInstanceCount = 0;
  clearWidgetMotion(widgetExpandedMotion);
}

static void closeWidgetFullScreen() {
  if (!widgetExpandedOverlay || widgetExpandedClosing) return;
  widgetExpandedClosing = true;
  // Nothing inside is worth touching once it starts shrinking, and the
  // pointers go stale the moment the ready callback deletes the overlay.
  clearWidgetMotion(widgetExpandedMotion);
  memset(widgetExpandedInstances, 0, sizeof(widgetExpandedInstances));
  widgetExpandedInstanceCount = 0;

  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, widgetExpandedOverlay);
  lv_anim_set_exec_cb(&animation, widgetExpandAnimExec);
  lv_anim_set_values(&animation, 256, 0);
  lv_anim_set_time(&animation, 200);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_in);
  lv_anim_set_ready_cb(&animation, widgetCollapseReady);
  lv_anim_start(&animation);
}

void dismissWidgetFullScreen() {
  if (!widgetExpandedOverlay) return;
  lv_anim_del(widgetExpandedOverlay, widgetExpandAnimExec);
  if (lv_obj_is_valid(widgetExpandedOverlay)) lv_obj_del(widgetExpandedOverlay);
  widgetExpandedOverlay = nullptr;
  widgetExpandedClosing = false;
  memset(widgetExpandedInstances, 0, sizeof(widgetExpandedInstances));
  widgetExpandedInstanceCount = 0;
  clearWidgetMotion(widgetExpandedMotion);
}

static void widgetOverlayEvent(lv_event_t *event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
  closeWidgetFullScreen();
}

/*
  Grows a widget from where it sits on the page to the whole screen.

  The expanded contents are built once, at their final size, and only the
  container's geometry is animated - LVGL clips children to their parent, so
  the page is revealed as the box grows without a single relayout per frame.
*/
void openWidgetFullScreen(lv_obj_t *sourceTile, uint8_t kind, uint8_t custom) {
  if (widgetExpandedOverlay) {
    closeWidgetFullScreen();
    return;
  }
  if (!uiRoot || !sourceTile || !lv_obj_is_valid(sourceTile)) return;

  lv_area_t source;
  lv_obj_get_coords(sourceTile, &source);
  widgetExpandFrom = source;

  const int top = 42;
  const int bottom = 10;
  widgetExpandTo.x1 = 6;
  widgetExpandTo.y1 = top;
  widgetExpandTo.x2 = LCD_W - 6 - 1;
  widgetExpandTo.y2 = LCD_H - bottom - 1;

  int finalWidth = lv_area_get_width(&widgetExpandTo);
  int finalHeight = lv_area_get_height(&widgetExpandTo);

  widgetExpandedOverlay = lv_obj_create(uiRoot);
  lv_obj_remove_style_all(widgetExpandedOverlay);
  lv_obj_set_pos(widgetExpandedOverlay, source.x1, source.y1);
  lv_obj_set_size(widgetExpandedOverlay, lv_area_get_width(&source),
                  lv_area_get_height(&source));
  styleWidgetContainer(widgetExpandedOverlay, kind, custom, true, finalHeight);
  lv_obj_clear_flag(widgetExpandedOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(widgetExpandedOverlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(widgetExpandedOverlay, widgetOverlayEvent, LV_EVENT_CLICKED, nullptr);

  widgetExpandedInstanceCount = buildWidgetContents(widgetExpandedOverlay, kind, custom,
    finalWidth, finalHeight, true, false, widgetExpandedInstances,
    WIDGET_EXPANDED_CAPACITY);
  for (uint8_t i = 0; i < widgetExpandedInstanceCount; i++) {
    refreshWidgetInstance(widgetExpandedInstances[i]);
  }

  makeWidgetLabel(widgetExpandedOverlay, "Tap to close", 0, finalHeight - 24,
                  &lv_font_montserrat_10, widgetMutedColour(), finalWidth,
                  LV_TEXT_ALIGN_CENTER);

  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, widgetExpandedOverlay);
  lv_anim_set_exec_cb(&animation, widgetExpandAnimExec);
  lv_anim_set_values(&animation, 0, 256);
  lv_anim_set_time(&animation, 240);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_out);
  lv_anim_start(&animation);
}

// The index counts widget tiles, not live instances - a custom widget is one
// tile holding up to three.
bool openLiveWidgetForUsb(uint8_t index) {
  lv_obj_t *lastTile = nullptr;
  int16_t tileIndex = -1;
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    WidgetInstance &instance = widgetInstances[i];
    if (!instance.tile || instance.tile == lastTile) continue;
    lastTile = instance.tile;
    if (++tileIndex != index) continue;
    if (!lv_obj_is_valid(instance.tile)) return false;
    if (widgetExpandedOverlay) dismissWidgetFullScreen();
    openWidgetFullScreen(instance.tile, instance.ownerKind, instance.custom);
    return true;
  }
  return false;
}
