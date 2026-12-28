#include "ui/device_button_tile.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_stack.h"
#include "control/held_commands.h"
#include "model/runtime_storage.h"
#include "model/tile.h"
#include "power/display_sleep.h"
#include "ui/basic_controls.h"
#include "ui/navigation.h"
#include "ui/page_snapshots.h"

/*
  Device buttons on the activity page. Their look follows activeDeviceButton
  and is changed in place, so a tap neither rebuilds the page nor loses its
  scroll position.
*/
struct DeviceButtonTile {
  lv_obj_t *tile;
  lv_obj_t *dot;
  uint8_t deviceIndex;
};

static DeviceButtonTile deviceButtonTiles[MAX_ACTIVITY_TILES];
uint8_t deviceButtonTileCount = 0;

static void applyDeviceButtonTileState(const DeviceButtonTile &button) {
  if (!button.tile || !lv_obj_is_valid(button.tile)) return;
  bool active = (int)button.deviceIndex == activeDeviceButton;
  if (active) lv_obj_add_state(button.tile, LV_STATE_CHECKED);
  else lv_obj_clear_state(button.tile, LV_STATE_CHECKED);
  lv_obj_set_style_bg_opa(button.dot, active ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_opa(button.dot, active ? LV_OPA_COVER : LV_OPA_60, 0);
}

// The dot marks the tile as a toggle even while inactive; active, the whole
// tile turns blue whatever the theme or the boundary-box setting.
void makeDeviceButtonToggle(lv_obj_t *tile, uint8_t deviceIndex) {
  if (deviceButtonTileCount >= MAX_ACTIVITY_TILES) return;
  const lv_style_selector_t activeStates[] = {
    LV_STATE_CHECKED, LV_STATE_CHECKED | LV_STATE_PRESSED
  };
  for (lv_style_selector_t state : activeStates) {
    lv_obj_set_style_bg_color(tile, lvRgb(10, 132, 255), state);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, state);
    lv_obj_set_style_border_color(tile, lv_color_white(), state);
    lv_obj_set_style_border_opa(tile, LV_OPA_80, state);
    lv_obj_set_style_border_width(tile, 1, state);
  }

  lv_obj_t *dot = lv_obj_create(tile);
  lv_obj_remove_style_all(dot);
  lv_obj_add_flag(dot, LV_OBJ_FLAG_IGNORE_LAYOUT);
  lv_obj_set_size(dot, 6, 6);
  // Into the tile's 8px padding, clear of the label.
  lv_obj_align(dot, LV_ALIGN_TOP_RIGHT, 5, -5);
  lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(dot, lv_color_white(), 0);
  lv_obj_set_style_border_color(dot, lv_color_white(), 0);
  lv_obj_set_style_border_width(dot, 1, 0);
  lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(dot, LV_OBJ_FLAG_SCROLLABLE);

  DeviceButtonTile &button = deviceButtonTiles[deviceButtonTileCount++];
  button = {tile, dot, deviceIndex};
  applyDeviceButtonTileState(button);
}

void toggleDeviceButton(uint8_t deviceIndex) {
  if (deviceIndex >= DEVICE_COUNT) return;
  // A physical button held across the switch is released under the new
  // owner's binding, which would leave the old command repeating.
  endHeldIrCommand();
  activeDeviceButton = activeDeviceButton == (int)deviceIndex ? -1 : (int)deviceIndex;
  Serial.printf("Physical buttons: %s\n",
                activeDeviceButton >= 0 ? devices[activeDeviceButton].name : "activity");
  for (uint8_t i = 0; i < deviceButtonTileCount; i++) {
    applyDeviceButtonTileState(deviceButtonTiles[i]);
  }
  pageSnapshotsMarkStale();
  lastWakeMs = millis();
  if (activeDeviceButton >= 0 && bluetoothActivitySessionRequired() && !bleConnected) {
    applyBluetoothState();
  }
}
