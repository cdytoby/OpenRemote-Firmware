#include "ui/navigation.h"

#include <Arduino.h>

#include "bluetooth/bluetooth_stack.h"
#include "control/activity_sequence.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "ui/pages.h"

int activeActivity = -1;
int activeDevice = -1;

// The device whose device button is active on the current activity: it has the
// physical buttons instead of the activity. -1 while none is. Unlike
// activeDevice this opens no page.
int activeDeviceButton = -1;
int8_t pendingDeviceOpen = -1;
int8_t pendingActivityOpen = -1;

void activateActivity(uint8_t index) {
  if (index >= ACTIVITY_COUNT) return;
  Serial.printf("Activate activity: %s\n", activities[index].name);
  activeActivity = index;
  activeDevice = -1;
  activeDeviceButton = -1;
  rebuildPages();
  currentPage = 2;
  renderAllPageSlots();
  applyBluetoothState();
  activitySequenceMacro = -1;
  activitySequenceActivity = index;
  activitySequenceStep = 0;
  activitySequenceNextMs = millis();
  activitySequencePoweredOnMask = 0;
  activitySequenceActive = activities[index].stepCount > 0;
  serviceActivitySequence(millis());
}

void openDevice(uint8_t index) {
  if (index >= DEVICE_COUNT) return;
  Serial.printf("Open device page: %s\n", devices[index].name);
  if (pages[currentPage].kind != PAGE_DEVICE) deviceReturnPage = currentPage;
  activeDevice = index;
  rebuildPages();
  currentPage = pageCount - 1;
  renderAllPageSlots();
  applyBluetoothState();
}
