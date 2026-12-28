#include "control/all_off.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_stack.h"
#include "control/activity_sequence.h"
#include "control/command_dispatch.h"
#include "control/held_commands.h"
#include "control/power_memory.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "power/display_sleep.h"
#include "ui/device_picker.h"
#include "ui/navigation.h"
#include "ui/pages.h"

void handleHardwareAllOff() {
  if (activeActivity < 0 && activeDevice < 0 && !anyRememberedDeviceOn()) {
    Serial.println("All Off ignored: all devices are already off");
    return;
  }
  if (displaySleeping) wakeDisplay();
  endHeldIrCommand();
  activitySequenceActive = false;

  uint32_t deviceMask = 0;
  if (activeActivity >= 0 && activeActivity < ACTIVITY_COUNT) {
    deviceMask = activities[activeActivity].deviceMask;
  }
  if (activeDevice >= 0 && activeDevice < DEVICE_COUNT) {
    deviceMask |= (1UL << activeDevice);
  }
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    if (rememberedDeviceOn(devices[i])) deviceMask |= (1UL << i);
  }

  uint8_t sentCount = 0;
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    if (!(deviceMask & (1UL << i))) continue;
    if (devices[i].powerTrackingEnabled && !rememberedDeviceOn(devices[i])) continue;
    int8_t commandIndex = devices[i].powerOffCommandIndex;
    if (commandIndex < 0 || commandIndex >= devices[i].commandCount) continue;
    if (sentCount) delay(100);
    RuntimeCommandResult result = transmitRuntimeCommand(
      &devices[i].commands[commandIndex], 0);
    if (result == RUNTIME_COMMAND_SENT) sentCount++;
  }
  Serial.printf("All Off: %u device command(s) sent\n", sentCount);

  activeActivity = -1;
  activeDevice = -1;
  activeDeviceButton = -1;
  pendingDeviceOpen = -1;
  deviceReturnPage = 1;
  if (deviceModal) {
    lv_obj_del(deviceModal);
    deviceModal = nullptr;
  }
  rebuildPages();
  currentPage = pageCount > 1 ? 1 : 0;
  renderAllPageSlots();
  applyBluetoothState();
  lastWakeMs = millis();
}
