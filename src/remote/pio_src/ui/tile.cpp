#include "ui/tile.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_hid.h"
#include "control/activity_sequence.h"
#include "control/command_dispatch.h"
#include "control/held_commands.h"
#include "input/touch_input.h"
#include "model/device.h"
#include "model/macro.h"
#include "model/runtime_storage.h"
#include "model/runtime_theme.h"
#include "model/tile.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/debug_overlay.h"
#include "ui/device_button_tile.h"
#include "ui/icon_cache.h"
#include "ui/live_tiles.h"
#include "ui/navigation.h"
#include "ui/page_layout.h"
#include "ui/page_ui.h"

UiCommandBinding *uiCommandBindings = nullptr;
uint8_t uiCommandBindingCount = 0;

static void tileEvent(lv_event_t *e) {
  UiCommandBinding *binding = static_cast<UiCommandBinding *>(lv_event_get_user_data(e));
  lv_event_code_t code = lv_event_get_code(e);
  if (binding && isVoiceSearchCommand(binding->command)) {
    // Starts while the finger is down, so it waits for the minimum touch time
    // itself. LVGL also reports PRESSING while a page is swiped.
    static bool started = false;
    if (code == LV_EVENT_PRESSED) started = false;
    if ((code == LV_EVENT_PRESSED || code == LV_EVENT_PRESSING) && !started) {
      lv_indev_t *indev = lv_event_get_indev(e);
      if (indev == touchInputDevice &&
          (!touchHeldLongEnough() || lv_indev_get_scroll_obj(indev))) return;
      started = true;
      beginHeldIrCommand(binding->command, false, true);
    } else if (code == LV_EVENT_RELEASED || code == LV_EVENT_PRESS_LOST) {
      endHeldIrCommand(binding->command);
    }
    return;
  }
  if (code == LV_EVENT_SHORT_CLICKED) {
    if (binding && binding->deviceButton != NO_DEVICE_BUTTON) {
      toggleDeviceButton(binding->deviceButton);
      return;
    }
    if (binding && binding->leavesActivity) {
      // From loop(), once the finger is up: it rebuilds the page this tile is on.
      pendingLeaveActivity = true;
      lastWakeMs = millis();
      return;
    }
    if (binding && binding->macro) {
      activateMacro((uint8_t)(binding->macro - macros));
      return;
    }
    if (!binding || !binding->command) {
      Serial.println("Tile pressed without a command binding");
      return;
    }
    Serial.printf("IR command: %s\n", binding->command->label);
    if (transmitRuntimeCommand(binding->command) == RUNTIME_COMMAND_BUSY) {
      Serial.println("Ignored: another Wi-Fi command is being sent");
    }
    lastWakeMs = millis();
  }
}

void makeTile(uint8_t slot, const char *label, const char *iconPath, bool showText,
              uint8_t boxMode, bool repeat, DeviceCommand *command, Macro *macro,
              uint8_t deviceButton, bool leavesActivity) {
  uint8_t col = slot % 3;
  uint8_t row = slot / 3;
  bool showsLiveState = command &&
    ((command->kind == DeviceCommand::MQTT &&
      command->mqttStateTopic && command->mqttStateTopic[0]) ||
     (command->kind == DeviceCommand::HOMEASSISTANT &&
      command->haShowState && command->haEntityId && command->haEntityId[0]));
  notePopulatedRemoteRow(row);
  int x = 8 + col * 76;
  int iconPixels = constrain((int)map(buttonIconSize, 20, 64, 16, 40), 16, 40);
  int gridStart = themeGridStartY();
  int y = gridStart + row * 52;

  lv_color_t tileColour = activeRuntimeThemeStyle
    ? lv_color_hex(activeRuntimeThemeStyle->glassColour) : lvRgb(76, 48, 38);
  lv_obj_t *tile = makeButton(content, "", x, y, 68, 44, tileColour);
  registerSplitDiagnosticAnchor(tile);
  bool themeAllowsBoundary = !activeRuntimeThemeStyle || activeRuntimeThemeStyle->glassEnabled;
  bool showBox = boxMode == 1 ||
    (boxMode == 0 && buttonBoxesEnabled && themeAllowsBoundary);
  lv_opa_t tileOpacity = activeRuntimeThemeStyle
    ? (lv_opa_t)activeRuntimeThemeStyle->glassOpacity : LV_OPA_30;
  lv_obj_set_style_bg_opa(tile, showBox ? tileOpacity : LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(tile, lv_color_white(), 0);
  lv_obj_set_style_border_opa(tile, showBox ? LV_OPA_20 : LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_width(tile, showBox ? 1 : 0, 0);
  lv_obj_set_style_shadow_width(tile, 0, 0);
  lv_obj_set_style_bg_opa(tile, showBox ? tileOpacity : LV_OPA_TRANSP, LV_STATE_PRESSED);
  lv_obj_set_style_border_opa(tile, showBox ? LV_OPA_20 : LV_OPA_TRANSP, LV_STATE_PRESSED);
  UiCommandBinding *binding = nullptr;
  if (uiCommandBindingCount < MAX_DEVICE_COMMANDS) {
    binding = &uiCommandBindings[uiCommandBindingCount++];
    binding->command = command;
    binding->macro = macro;
    binding->deviceButton = deviceButton;
    binding->leavesActivity = leavesActivity;
    binding->repeat = repeat;
  }
  lv_obj_add_event_cb(tile, tileEvent, LV_EVENT_ALL, binding);

  if (!showText && iconPath && iconPath[0]) {
    lv_obj_t *icon = lv_img_create(tile);
    lv_img_set_src(icon, cachedPageIconSource(iconPath));
    lv_img_set_zoom(icon, (uint16_t)(256UL * iconPixels / 64UL));
    lv_obj_center(icon);
    lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
  } else {
    lv_obj_t *l = lv_label_create(tile);
    lv_label_set_text(l, label);
    lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(l, 56);
    lv_obj_set_style_text_font(l, fontForSize(buttonTextSize), 0);
    lv_obj_set_style_text_color(l, textPrimary(), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(l, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_center(l);
    if (showsLiveState) lv_obj_align(l, LV_ALIGN_CENTER, 0, -7);
  }

  if (deviceButton != NO_DEVICE_BUTTON) makeDeviceButtonToggle(tile, deviceButton);

  if (showsLiveState && liveTileBindingCount < MAX_LIVE_TILES) {
    lv_obj_t *value = lv_label_create(tile);
    lv_label_set_text(value, "--");
    lv_label_set_long_mode(value, LV_LABEL_LONG_DOT);
    lv_obj_set_width(value, 60);
    lv_obj_set_style_text_font(value, &lv_font_montserrat_10, 0);
    lv_obj_set_style_text_align(value, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(value, LV_ALIGN_BOTTOM_MID, 0, 1);
    lv_obj_clear_flag(value, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(value, LV_OBJ_FLAG_SCROLLABLE);

    LiveTileBinding &binding = liveTileBindings[liveTileBindingCount++];
    binding.valueLabel = value;
    binding.key = command->kind == DeviceCommand::HOMEASSISTANT
      ? command->haEntityId : command->mqttStateTopic;
    binding.onValue = command->kind == DeviceCommand::HOMEASSISTANT
      ? command->haStateOnValue : command->mqttStateOnValue;
    applyLiveTileState(binding);
  }
}
