#include "widgets/widget_tile.h"

#include <Arduino.h>
#include <lvgl.h>

#include "model/runtime_theme.h"
#include "power/display_sleep.h"
#include "ui/basic_controls.h"
#include "ui/debug_overlay.h"
#include "ui/page_layout.h"
#include "ui/page_ui.h"
#include "widgets/widget_auto_hide.h"
#include "widgets/widget_contents.h"
#include "widgets/widget_fullscreen.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_media.h"
#include "widgets/widget_refresh.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_wallpaper.h"

// A slim widget covers a single grid row, the height of a button.
static const int WIDGET_SLIM_HEIGHT = 44;

/*
  cardHeight is the tile's own height. A slim tile is shorter than its
  wallpaper and shows the wallpaper's middle band; the expanded view and a
  large tile show all of it.
*/
void styleWidgetContainer(lv_obj_t *card, uint8_t kind, uint8_t custom, bool expanded,
                          int cardHeight) {
  if (!card) return;
  const char *wallpaperPath = nullptr;
  WidgetContentPanelStyle panelStyle = {false, 0x303844, 128};
  if (kind == WIDGET_CUSTOM) {
    if (custom < customWidgetCount) {
      wallpaperPath = expanded ? customWidgets[custom].expandedWallpaper
                               : customWidgets[custom].wallpaper;
      panelStyle = customWidgets[custom].panel;
    }
  } else if (kind < WIDGET_KIND_COUNT) {
    wallpaperPath = widgetWallpaperPath(kind, expanded);
    panelStyle = widgetContentPanels[kind];
  }
  uint16_t wallpaperWidth = expanded ? 228 : WIDGET_TILE_WIDTH;
  uint16_t wallpaperHeight = expanded ? 268 : WIDGET_TILE_HEIGHT;
  const void *wallpaperSource = widgetWallpaperSource(
    wallpaperPath, wallpaperWidth, wallpaperHeight);
  bool opaqueExpandedTheme = expanded && !wallpaperSource;
  lv_color_t colour = opaqueExpandedTheme ? lvRgb(24, 43, 62) : activeRuntimeThemeStyle
    ? lv_color_hex(activeRuntimeThemeStyle->glassColour)
    : lvRgb(30, 42, 58);
  lv_opa_t opacity = opaqueExpandedTheme ? LV_OPA_COVER : activeRuntimeThemeStyle
    ? (lv_opa_t)activeRuntimeThemeStyle->glassOpacity
    : (lv_opa_t)58;
  lv_obj_set_style_radius(card, expanded ? 14 : 12, 0);
  lv_obj_set_style_bg_color(card, wallpaperSource ? lv_color_black() : colour, 0);
  lv_obj_set_style_bg_opa(card, wallpaperSource ? LV_OPA_COVER : opacity, 0);
  lv_obj_set_style_bg_grad_color(card, lvRgb(8, 18, 31), 0);
  lv_obj_set_style_bg_grad_dir(card,
    opaqueExpandedTheme ? LV_GRAD_DIR_VER : LV_GRAD_DIR_NONE, 0);
  lv_obj_set_style_border_color(card, lv_color_white(), 0);
  lv_obj_set_style_border_opa(card, wallpaperSource ? LV_OPA_TRANSP : LV_OPA_20, 0);
  lv_obj_set_style_border_width(card, wallpaperSource ? 0 : 1, 0);
  lv_obj_set_style_pad_all(card, 0, 0);
  lv_obj_set_style_clip_corner(card, true, 0);
  if (wallpaperSource) {
    lv_obj_t *background = lv_img_create(card);
    lv_img_set_src(background, wallpaperSource);
    lv_obj_set_pos(background, 0, (cardHeight - (int)wallpaperHeight) / 2);
    lv_obj_set_size(background, wallpaperWidth, wallpaperHeight);
    lv_obj_clear_flag(background, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(background, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_move_background(background);
  }
  if (wallpaperPath && wallpaperPath[0] && panelStyle.enabled) {
    bool slim = !expanded && cardHeight < WIDGET_TILE_HEIGHT;
    int inset = expanded ? 8 : (slim ? 4 : 5);
    lv_obj_t *panel = lv_obj_create(card);
    lv_obj_remove_style_all(panel);
    lv_obj_set_pos(panel, inset, inset);
    lv_obj_set_size(panel, wallpaperWidth - inset * 2,
                    cardHeight - inset * 2);
    lv_obj_set_style_radius(panel, expanded ? 18 : (slim ? 9 : 11), 0);
    lv_obj_set_style_bg_color(panel, lv_color_hex(panelStyle.colour), 0);
    lv_obj_set_style_bg_opa(panel, (lv_opa_t)panelStyle.opacity, 0);
    lv_obj_set_style_border_opa(panel, LV_OPA_TRANSP, 0);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(panel, LV_OBJ_FLAG_SCROLLABLE);
  }
}

static void widgetTileEvent(lv_event_t *event) {
  if (lv_event_get_code(event) != LV_EVENT_CLICKED) return;
  lv_obj_t *tile = lv_event_get_target(event);
  // The kind in the low byte, the custom widget index above it.
  uintptr_t data = (uintptr_t)lv_event_get_user_data(event);
  lastWakeMs = millis();
  openWidgetFullScreen(tile, (uint8_t)(data & 0xFF), (uint8_t)((data >> 8) & 0xFF));
}

/*
  Places one widget on the current page. slot is the widget's top-left grid
  slot; it always starts a row, so only slot/3 matters for the y position.
*/
/*
  originY of -1 means "the usual grid origin". The Activities page passes its
  own, because its rows start from the theme's split line rather than from
  themeGridStartY() - the two differ, and a widget placed at the wrong origin
  lands on top of the first activity.
*/
void makeWidgetTile(uint8_t slot, uint8_t kind, uint8_t custom, bool slim, int originY,
                    bool autoHide) {
  uint8_t needed = widgetInstancesNeeded(kind, custom);
  if (!needed || widgetInstanceCount + needed > MAX_LIVE_WIDGETS) return;
  uint8_t row = slot / 3;
  notePopulatedRemoteRow(row);
  if (!slim) notePopulatedRemoteRow(row + 1);
  int height = slim ? WIDGET_SLIM_HEIGHT : WIDGET_TILE_HEIGHT;

  lv_obj_t *card = lv_obj_create(content);
  lv_obj_remove_style_all(card);
  lv_obj_set_pos(card, 8, (originY >= 0 ? originY : themeGridStartY()) + row * 52);
  lv_obj_set_size(card, WIDGET_TILE_WIDTH, height);
  registerSplitDiagnosticAnchor(card);
  styleWidgetContainer(card, kind, custom, false, height);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(card, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(card, LV_OBJ_FLAG_GESTURE_BUBBLE);
  lv_obj_add_event_cb(card, widgetTileEvent, LV_EVENT_CLICKED,
                      (void *)(((uintptr_t)custom << 8) | kind));

  uint8_t built = buildWidgetContents(card, kind, custom, WIDGET_TILE_WIDTH, height,
    false, slim, &widgetInstances[widgetInstanceCount],
    (uint8_t)(MAX_LIVE_WIDGETS - widgetInstanceCount));
  for (uint8_t i = 0; i < built; i++) {
    refreshWidgetInstance(widgetInstances[widgetInstanceCount + i]);
  }
  widgetInstanceCount += built;
  // One row, or two plus the gap between them, freed while nothing plays.
  if (autoHide && widgetIsMediaOnly(kind, custom)) {
    registerAutoHideWidget(card, height, slim ? 52 : 104);
  }
}
