#include "power/display_sleep.h"

#include <Arduino.h>
#include <lvgl.h>

#include "backup/backup_job.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "control/activity_sequence.h"
#include "display/backlight.h"
#include "display/display_drivers.h"
#include "display/lcd_panel.h"
#include "hardware/pins.h"
#include "infrared/ir_transceiver.h"
#include "input/touch_controller.h"
#include "model/runtime_pages.h"
#include "network/network_stack.h"
#include "power/battery_log.h"
#include "power/bluetooth_idle.h"
#include "sensors/accelerometer.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"
#include "ui/charge_overlay.h"
#include "ui/page_snapshots.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/battery_card.h"
#include "ui/status_bar.h"
#include "usb/usb_serial.h"
#include "web/web_transfer.h"

bool displaySleeping = false;
unsigned long lastWakeMs = 0;
unsigned long displaySleepStartedMs = 0;
unsigned long nextDeepSleepAttemptMs = 0;
int16_t sleepBaseX = 0;
int16_t sleepBaseY = 0;
int16_t sleepBaseZ = 0;

// Face-down auto-sleep (serviceFaceDownSleep()): Z reads roughly +900 lying
// screen-down and roughly -900 screen-up on this hardware - confirmed on
// real hardware via the Debug > Accelerometer live overlay, not assumed.
// +700 gives a safe margin either side of vertical/on-edge orientations.
static const int16_t FACE_DOWN_Z_THRESHOLD = 700;
static const uint32_t FACE_DOWN_SLEEP_MS = 800UL;
unsigned long faceDownSinceMs = 0;
static unsigned long nextFaceDownCheckMs = 0;

// Called from loop() while awake. Puts the display straight into light
// sleep (which also arms the existing deep-sleep countdown -
// enterDisplaySleep() already sets nextDeepSleepAttemptMs from
// deepSleepMinutes, so nothing extra is needed for that half of the
// request) once the remote has read screen-down for FACE_DOWN_SLEEP_MS
// continuously. Sampled every 50ms rather than every loop() tick - fast
// enough to keep the 800ms window tight, without adding an extra I2C
// transaction to every single ~5ms loop iteration.
void serviceFaceDownSleep(unsigned long now) {
  if (!faceDownSleepEnabled || displaySleeping || !lis3dhReady) {
    faceDownSinceMs = 0;
    return;
  }
  if ((int32_t)(now - nextFaceDownCheckMs) < 0) return;
  nextFaceDownCheckMs = now + 50UL;

  int16_t x, y, z;
  if (!readLIS3DH(x, y, z) || z < FACE_DOWN_Z_THRESHOLD) {
    faceDownSinceMs = 0;
    return;
  }
  if (faceDownSinceMs == 0) {
    faceDownSinceMs = now;
    return;
  }
  if (activitySequenceActive || usbSdTransferActive() || usbStudioLinkActive() ||
      chargeOverlay || sdBusyWithBackupJob()) return;
  if ((uint32_t)(now - faceDownSinceMs) >= FACE_DOWN_SLEEP_MS) {
    Serial.println("Face-down sleep: screen-down orientation held, sleeping now");
    enterDisplaySleep();
    faceDownSinceMs = 0;
  }
}

void captureSleepBaseline() {
  if (!lis3dhReady || !readLIS3DH(sleepBaseX, sleepBaseY, sleepBaseZ)) {
    sleepBaseX = sleepBaseY = sleepBaseZ = 0;
  }
}

void enterDisplaySleep() {
  if (displaySleeping) return;
  batteryLog("screen-off");
  Serial.println("Display sleep: controller and backlights off");
  // NimBLE adds records on its own, such as when a TV changes its address.
  if (bleReady) scheduleBluetoothPairingsSave(0);
  flushSettingsToCard();

  captureSleepBaseline();
  fadeBacklightsToOff();
  sleepTouchController();
  lv_obj_add_flag(uiRoot, LV_OBJ_FLAG_HIDDEN);
  lv_refr_now(nullptr);
  if (activeDisplayDriver != DISPLAY_DRIVER_LOVYAN) agfx->fillScreen(0x0000); else tft.fillScreen(TFT_BLACK);
  setLcdControllerSleeping(true);
  stopIrReceiver();
  digitalWrite(PIN_IR_VCC, LOW);
  suspendBacklightPwmForSleep();
  displaySleeping = true;
  displaySleepStartedMs = millis();
  nextDeepSleepAttemptMs = displaySleepStartedMs +
    (uint32_t)deepSleepMinutes * 60UL * 1000UL;
  if (!webConfigQrPageActive() && !ntpSyncPending &&
      !webConfigTransferBusy() && !usbSdTransferActive() && !usbStudioLinkActive()) {
    if (connectedIdleRequired()) enterBleConnectedIdle();
    else enterLowPowerWait();
  }
}

void wakeDisplay() {
  pageSnapshotsMarkStale();
  if (displaySleeping) batteryLog("screen-on");
  Serial.println("Movement wake");
  // Clear this before applyBluetoothState() runs later in this function -
  // with it still set, bluetoothActivitySessionRequired() would keep
  // reporting false and the link the user is about to need would not come
  // back. No-op unless Bluetooth Sleep is on and a session was released.
  bleActivitySessionReleased = false;
  // Restore full application speed before touching the LCD bus or beginning
  // an IR command from the physical key that caused this wake.
  leaveBleConnectedIdle();
  restoreBacklightPwmAfterSleep();
  setLcdControllerSleeping(false);
  digitalWrite(PIN_IR_VCC, HIGH);
  // Only if asked for, and only when there is something to send to.
  //
  // Nothing is warmed on wake any more. With the on-demand hold down to two
  // seconds the link comes up fast enough that readying it early bought almost
  // nothing, and it powered the radio on every wake for a command that might
  // never come.
  wakeTouchController(100);
  lv_obj_clear_flag(uiRoot, LV_OBJ_FLAG_HIDDEN);
  displaySleeping = false;
  displaySleepStartedMs = 0;
  nextDeepSleepAttemptMs = 0;
  awaitingButtonWake = false;
  lastWakeMs = millis();
  bindPageUi(currentPage);
  refreshStatusPill();
  serviceSettingsBatteryCard(millis(), true);
  lv_obj_invalidate(pageUi[currentPage].tile);
  lv_refr_now(nullptr);
  lcdBacklight(true);
  applyBluetoothState();
}
