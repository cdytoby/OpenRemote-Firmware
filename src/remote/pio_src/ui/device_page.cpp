#include "ui/device_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "model/device.h"
#include "model/runtime_storage.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/navigation.h"
#include "ui/page_layout.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/tile.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"
#include "widgets/widget_auto_hide.h"
#include "widgets/widget_tile.h"

/*
  The background of a device page with no theme of its own: a fade in the
  selected menu style instead of plain black. OpenRemote runs from near-black
  into storm blue, OMOTE from near-black into a soft grey. The dark tone holds
  through the upper part of the screen (bg_main_stop) and only then fades, so
  the title and the upper buttons sit on near-black and the colour gathers
  towards the bottom. Painted on the page slot's root, behind the transparent
  button grid; renderCurrentPage() resets it before every page renders.
*/
static void applyDevicePageBackground() {
  if (!screenRoot) return;
  const bool openRemoteStyle = menuStyle == 0;
  lv_obj_set_style_bg_color(screenRoot, openRemoteStyle ? lvRgb(5, 9, 18) : lvRgb(6, 6, 8), 0);
  lv_obj_set_style_bg_grad_color(screenRoot,
                                 openRemoteStyle ? lvRgb(20, 60, 142) : lvRgb(66, 66, 72), 0);
  lv_obj_set_style_bg_grad_dir(screenRoot, LV_GRAD_DIR_VER, 0);
  lv_obj_set_style_bg_main_stop(screenRoot, 70, 0);
  lv_obj_set_style_bg_grad_stop(screenRoot, 255, 0);
  lv_obj_set_style_bg_opa(screenRoot, LV_OPA_COVER, 0);
}

void renderDevicePage() {
  // A device with its own theme keeps it; otherwise the page takes the menu
  // style's background rather than plain black.
  if (!applyRuntimeTheme(devices[activeDevice].themePath)) applyDevicePageBackground();
  remotePageRowCount = 0;
  configureContent(42, LCD_H - 62, true);
  uiCommandBindingCount = 0;
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
  lv_obj_set_style_pad_bottom(content, 12, 0);
  if (activeDevice < 0) activeDevice = 0;
  renderTopBar(devices[activeDevice].name, true);

  for (uint8_t i = 0; i < devices[activeDevice].widgetCount; i++) {
    makeWidgetTile(devices[activeDevice].widgets[i].slot,
                   devices[activeDevice].widgets[i].kind,
                   devices[activeDevice].widgets[i].custom,
                   devices[activeDevice].widgets[i].slim, -1,
                   devices[activeDevice].widgets[i].autoHide);
  }

  uint8_t count = devices[activeDevice].commandCount;
  for (uint8_t i = 0; i < count; i++) {
    // Still a command - activities and the physical buttons can use it -
    // just not a button on this page.
    if (devices[activeDevice].commands[i].slot == DEVICE_COMMAND_NOT_ON_PAGE) continue;
    makeTile(devices[activeDevice].commands[i].slot, devices[activeDevice].commands[i].label,
             devices[activeDevice].commands[i].iconPath ? devices[activeDevice].commands[i].iconPath : "",
             devices[activeDevice].commands[i].showText,
             devices[activeDevice].commands[i].boxMode,
             devices[activeDevice].commands[i].repeatDefault,
             &devices[activeDevice].commands[i], nullptr, NO_DEVICE_BUTTON,
             devices[activeDevice].commands[i].kind == DeviceCommand::LEAVE_ACTIVITY);
  }
  captureAutoHideLayout();   // before scrolling is measured, so it sees the collapsed page
  finaliseRemotePageScrolling();
}
