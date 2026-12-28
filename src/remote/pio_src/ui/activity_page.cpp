#include "ui/activity_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "model/activity_lookup.h"
#include "model/device.h"
#include "model/macro.h"
#include "model/runtime_storage.h"
#include "model/runtime_theme.h"
#include "model/tile.h"
#include "settings/user_settings.h"
#include "ui/activities_page.h"
#include "ui/basic_controls.h"
#include "ui/debug_overlay.h"
#include "ui/device_button_tile.h"
#include "ui/icon_cache.h"
#include "ui/navigation.h"
#include "ui/page_layout.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/tile.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"
#include "widgets/widget_auto_hide.h"
#include "widgets/widget_tile.h"

static void makeNestedActivityCard(const Tile &tile, uint8_t targetActivityIndex) {
  uint8_t row = tile.slot / 3;
  notePopulatedRemoteRow(row);
  int gridStart = themeGridStartY();
  int y = gridStart + row * 52;
  uint8_t iconSize = activityCardIconPixels();
  int cardHeight = activityCardPixels(iconSize);

  lv_obj_t *card = lv_obj_create(content);
  lv_obj_set_pos(card, 8, y);
  registerSplitDiagnosticAnchor(card);
  lv_obj_set_size(card, 224, cardHeight);
  lv_color_t cardColour = activeRuntimeThemeStyle
    ? lv_color_hex(activeRuntimeThemeStyle->glassColour) : lvRgb(92, 46, 28);
  lv_opa_t cardOpacity = activeRuntimeThemeStyle
    ? (lv_opa_t)activeRuntimeThemeStyle->glassOpacity : (lv_opa_t)58;
  bool themeAllowsBoundary = !activeRuntimeThemeStyle || activeRuntimeThemeStyle->glassEnabled;
  bool showCard = tile.boxMode == 1 ||
    (tile.boxMode == 0 && activityBoxesEnabled && themeAllowsBoundary);
  stylePanel(card, cardColour, lv_color_white(), cardOpacity);
  lv_obj_set_style_bg_opa(card, showCard ? cardOpacity : LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_opa(card, showCard ? LV_OPA_50 : LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(card, showCard ? 1 : 0, 0);
  lv_obj_set_style_radius(card, 9, 0);
  lv_obj_set_style_pad_all(card, 0, 0);
  lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

  lv_obj_t *iconBox = lv_obj_create(card);
  lv_obj_remove_style_all(iconBox);
  lv_obj_set_pos(iconBox, 4, 3);
  lv_obj_set_size(iconBox, iconSize, iconSize);
  lv_obj_set_style_radius(iconBox, 8, 0);
  lv_obj_set_style_bg_opa(iconBox, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_opa(iconBox, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(iconBox, 0, 0);
  lv_obj_clear_flag(iconBox, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(iconBox, LV_OBJ_FLAG_SCROLLABLE);

  const char *iconPath = tile.iconPath && tile.iconPath[0]
    ? tile.iconPath : activities[targetActivityIndex].iconPath;
  if (iconPath && iconPath[0]) {
    lv_obj_t *icon = lv_img_create(iconBox);
    lv_img_set_src(icon, cachedPageIconSource(iconPath));
    lv_img_set_zoom(icon, (uint16_t)(256UL * max(14, (int)iconSize - 6) / 64UL));
    lv_obj_center(icon);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
  } else {
    lv_obj_t *icon = lv_label_create(iconBox);
    lv_label_set_text(icon, LV_SYMBOL_PLAY);
    lv_obj_set_style_text_font(icon, &lv_font_montserrat_16, 0);
    lv_obj_set_style_text_color(icon, textPrimary(), 0);
    lv_obj_center(icon);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
  }

  lv_obj_add_event_cb(card, activityCardEvent, LV_EVENT_SHORT_CLICKED,
                      (void *)(intptr_t)targetActivityIndex);

  if (tile.showText) {
    int textX = iconSize + 14;
    int nameY = max(3, (cardHeight - 36) / 2);
    lv_obj_t *name = makeLabel(card, tile.label, textX, nameY,
                               fontForSize(activityTextSize), textPrimary());
    lv_obj_set_width(name, max(72, 185 - textX));
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_clear_flag(name, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *instruction = makeLabel(card, "Tap to activate", textX, nameY + 22,
                                      &lv_font_montserrat_10, textPrimary());
    lv_obj_set_style_text_opa(instruction, (lv_opa_t)166, 0);
    lv_obj_clear_flag(instruction, LV_OBJ_FLAG_CLICKABLE);
  }

  lv_obj_t *chevron = makeLabel(card, LV_SYMBOL_RIGHT,
                                 205, (cardHeight - 16) / 2,
                                 &lv_font_montserrat_12, textPrimary());
  lv_obj_set_style_text_opa(chevron, LV_OPA_40, 0);
  lv_obj_clear_flag(chevron, LV_OBJ_FLAG_CLICKABLE);
}

void renderActivityPage() {
  applyRuntimeTheme(activeActivity >= 0 ? activities[activeActivity].themePath : "");
  remotePageRowCount = 0;
  configureContent(42, LCD_H - 62, true);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_set_style_pad_bottom(content, 12, 0);
  uiCommandBindingCount = 0;
  const char *name = (activeActivity >= 0) ? activities[activeActivity].name : "Activity";
  renderTopBar(name, true);

  deviceButtonTileCount = 0;
  uint8_t count = 0;
  const Tile *tiles = currentActivityTiles(count);
  for (uint8_t i = 0; i < count && i < MAX_ACTIVITY_TILES; i++) {
    if (tiles[i].kind == Tile::WIDGET) {
      makeWidgetTile(tiles[i].slot, tiles[i].widgetKind, tiles[i].widgetCustom,
                     tiles[i].widgetSlim, -1, tiles[i].widgetAutoHide);
      continue;
    }
    if (tiles[i].kind == Tile::ACTIVITY) {
      int8_t targetActivityIndex = findRuntimeActivityIndex(tiles[i].targetActivityId);
      if (targetActivityIndex >= 0) {
        makeNestedActivityCard(tiles[i], (uint8_t)targetActivityIndex);
        continue;
      }
    }
    DeviceCommand *command = nullptr;
    Macro *macro = nullptr;
    if (tiles[i].kind == Tile::MACRO) {
      int8_t macroIndex = findRuntimeMacroIndex(tiles[i].targetMacroId);
      if (macroIndex >= 0) macro = &macros[macroIndex];
    }
    if (tiles[i].deviceIndex < DEVICE_COUNT &&
        tiles[i].commandIndex < devices[tiles[i].deviceIndex].commandCount) {
      command = &devices[tiles[i].deviceIndex].commands[tiles[i].commandIndex];
    }
    makeTile(tiles[i].slot, tiles[i].label, tiles[i].iconPath ? tiles[i].iconPath : "", tiles[i].showText,
             tiles[i].boxMode, tiles[i].repeat, command, macro,
             tiles[i].kind == Tile::DEVICE ? tiles[i].deviceIndex : NO_DEVICE_BUTTON);
  }
  captureAutoHideLayout();   // before scrolling is measured, so it sees the collapsed page
  finaliseRemotePageScrolling();
}
