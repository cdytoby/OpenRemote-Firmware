#include "power/display_asleep.h"

#include <Arduino.h>
#include <driver/uart.h>
#include <esp_pm.h>

#include "bluetooth/atvv_stream.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_pairing.h"
#include "clock/wall_clock.h"
#include "input/keypad.h"
#include "network/network_stack.h"
#include "network/wifi_profiles.h"
#include "power/bluetooth_idle.h"
#include "power/deep_sleep.h"
#include "power/display_sleep.h"
#include "power/power_mode.h"
#include "sensors/accelerometer.h"
#include "settings/user_settings.h"
#include "ui/settings/settings_navigation.h"
#include "usb/usb_serial.h"
#include "web/web_transfer.h"

void serviceDisplayAsleep(unsigned long now) {
  // Settings > Debug "Bluetooth Sleep": once the screen has been off for
  // the Deep Sleep interval, stop letting a selected BLE activity hold the
  // remote out of sleep. Off by default - see bluetoothSleepEnabled's own
  // comment. Pairing and an in-flight voice capture are real work and are
  // left alone.
  if (bluetoothSleepEnabled && !bleActivitySessionReleased &&
      displaySleepStartedMs && !blePairingMode && !atvvAudioStarted &&
      !webConfigQrPageActive() && !webConfigTransferBusy() &&
      !usbSdTransferActive() && !usbStudioLinkActive() && !ntpSyncPending &&
      !wifiConnectPending && bluetoothActivitySessionRequired() &&
      (uint32_t)(now - displaySleepStartedMs) >=
        (uint32_t)deepSleepMinutes * 60UL * 1000UL) {
    releaseBleActivitySessionForSleep();
    now = millis();
  }
  bool connectedActivityIdle = !webConfigQrPageActive() &&
    !webConfigTransferBusy() &&
    !usbSdTransferActive() && !usbStudioLinkActive() &&
    !ntpSyncPending && !wifiConnectPending &&
    connectedIdleRequired();
  if (connectedActivityIdle) {
    enterBleConnectedIdle();
  }
  if (!connectedActivityIdle && !webConfigQrPageActive() &&
      !webConfigTransferBusy() && !usbSdTransferActive() && !usbStudioLinkActive() &&
      !ntpSyncPending && !wifiConnectPending) {
    if (awaitingButtonWake) {
      // A motion-only wake already got the MCU out of light sleep while
      // Wake = Button; hold off going straight back into
      // esp_light_sleep_start() for a short window so a follow-up button
      // press is serviced immediately instead of paying the full sleep/
      // wake round trip again. serviceKeypad() itself calls wakeDisplay()
      // (which clears awaitingButtonWake) the moment a real press lands.
      if ((int32_t)(now - buttonWakeWindowEndMs) >= 0) {
        awaitingButtonWake = false;
      } else {
        serviceKeypad(now);
        delay(5);
        return;
      }
    }
    enterLowPowerWait();
    return;
  }
  if (!connectedActivityIdle ||
      (int32_t)(now - nextBleConnectedIdleMotionMs) >= 0) {
    nextBleConnectedIdleMotionMs = now + BLE_CONNECTED_IDLE_POLL_MS;
    float angle = bleIdleAccelerometerWake ? movementAngleDegrees() : 0.0f;
    if (raiseToWake && angle >= motionWakeAngleDegrees()) {
      if (bleIdleMotionAboveSinceMs == 0) bleIdleMotionAboveSinceMs = now;
      else if ((uint32_t)(now - bleIdleMotionAboveSinceMs) >=
               BLE_CONNECTED_IDLE_MOTION_CONFIRM_MS) {
        // BLE-connected idle already keeps the HID link up continuously
        // regardless of wake mode, so there's no "not ready" gap to close
        // here - only actually light the LCD for motion when Wake = Motion.
        if (wakeMode == WAKE_MODE_BUTTON) {
          bleIdleMotionAboveSinceMs = 0;
        } else {
          Serial.printf("BLE idle motion wake: angle=%.1f threshold=%u deg\n",
                        angle, motionWakeAngleDegrees());
          wakeDisplay();
          return;
        }
      }
    } else {
      bleIdleMotionAboveSinceMs = 0;
    }
  }
  if (webConfigQrPageActive() && nextDeepSleepAttemptMs &&
      (int32_t)(now - nextDeepSleepAttemptMs) >= 0) {
    nextDeepSleepAttemptMs = now + 5000UL;
    // No deep sleep with "Stay connected" on, so end the forgotten WebConfig
    // session instead; the remote then idles with Wi-Fi up.
    if (wifiKeepAliveWanted()) openSettingsView(SETTINGS_HOME);
    else enterDeepPowerSleep(true);
  }
#if CONFIG_PM_PROFILING
  // Test builds: once a minute in BLE-connected idle, print how the time
  // since the last report divided between active, 80 MHz and light sleep.
  // On USB the battery is charging, so this is the only evidence the CPU
  // is really sleeping.
  static uint32_t nextPmReportMs = 0;
  if (bleConnectedIdleActive && powerManagementReady &&
      (int32_t)(now - nextPmReportMs) >= 0) {
    if (nextPmReportMs) {
      // Stay awake until the UART has sent it: otherwise the CPU light-
      // sleeps again mid-line and the report is lost.
      esp_pm_lock_acquire(awakeNoLightSleepLock);
      Serial.println("Power manager: time per mode since the last report");
      Serial.flush();
      esp_pm_dump_locks(stdout);
      fflush(stdout);
      uart_wait_tx_idle_polling(UART_NUM_0);
      esp_pm_lock_release(awakeNoLightSleepLock);
    }
    nextPmReportMs = now + 60000UL;
  }
#endif
  delay(connectedActivityIdle ? BLE_CONNECTED_IDLE_POLL_MS : 30);
}
