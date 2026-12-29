#include "control/leave_activity.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_stack.h"
#include "control/activity_sequence.h"
#include "control/held_commands.h"
#include "model/runtime_pages.h"
#include "power/display_sleep.h"
#include "ui/device_picker.h"
#include "ui/navigation.h"
#include "ui/pages.h"

void leaveActivity() {
  if (activeActivity < 0 && activeDevice < 0) {
    Serial.println("Leave activity ignored: none is open");
    return;
  }
  if (displaySleeping) wakeDisplay();
  endHeldIrCommand();
  queueActivitySequences((int8_t)activeActivity, -1);
  serviceActivitySequence(millis());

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
