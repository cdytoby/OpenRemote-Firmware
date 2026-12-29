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
             tiles[i].kind == Tile::DEVICE ? tiles[i].deviceIndex : NO_DEVICE_BUTTON,
             tiles[i].kind == Tile::LEAVE);
  }
  captureAutoHideLayout();   // before scrolling is measured, so it sees the collapsed page
  finaliseRemotePageScrolling();
}
