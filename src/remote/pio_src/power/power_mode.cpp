#include "power/power_mode.h"

#include <Arduino.h>
#include <esp_pm.h>

bool powerManagementReady = false;
static esp_pm_lock_handle_t awakeCpuFrequencyLock = nullptr;
esp_pm_lock_handle_t awakeNoLightSleepLock = nullptr;
static bool awakePowerLocksHeld = false;

/*
  Automatic light sleep, for BLE-connected idle only (5.87).

  Configured once, at boot, before Bluetooth or Wi-Fi starts - the previous
  note here recorded that reconfiguring DFS under a live UART/BLE stack was
  unsafe, and nothing reconfigures it afterwards. The two locks are taken
  before light sleep is enabled and held whenever the remote is awake, so
  outside BLE-connected idle the CPU runs at 240 MHz and never sleeps on its
  own: the screen, IR, Wi-Fi, USB and the explicit light/deep sleep
  paths all see exactly the conditions they were written for.

  connectedIdle=true releases both. The CPU then drops to 80 MHz and
  light-sleeps whenever every task is blocked - between Bluetooth connection
  events and between loop()'s polls - while the controller's modem sleep
  keeps the HID link up. Returns false when the framework was built without
  CONFIG_PM_ENABLE, and the caller falls back to a fixed 80 MHz clock.
*/
bool configureApplicationPowerMode(bool connectedIdle) {
  static bool attempted = false;
  if (!attempted) {
    attempted = true;
#if CONFIG_PM_ENABLE
    esp_err_t err = esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "awake-cpu",
                                       &awakeCpuFrequencyLock);
    if (err == ESP_OK) {
      err = esp_pm_lock_create(ESP_PM_NO_LIGHT_SLEEP, 0, "awake-sleep",
                               &awakeNoLightSleepLock);
    }
    if (err == ESP_OK) {
      esp_pm_lock_acquire(awakeCpuFrequencyLock);
      esp_pm_lock_acquire(awakeNoLightSleepLock);
      awakePowerLocksHeld = true;
      esp_pm_config_t config = {};
      config.max_freq_mhz = 240;
      // Not the 40 MHz crystal: the APB clock follows the CPU below 80 MHz,
      // and the UART, I2C and Bluetooth all want 80 when they run.
      config.min_freq_mhz = 80;
      config.light_sleep_enable = true;
      err = esp_pm_configure(&config);
    }
    powerManagementReady = err == ESP_OK;
    if (!powerManagementReady) {
      Serial.printf("Power manager: unavailable (%s)\n", esp_err_to_name(err));
    }
#endif
  }
  if (!powerManagementReady) return false;
  if (connectedIdle && awakePowerLocksHeld) {
    awakePowerLocksHeld = false;
    esp_pm_lock_release(awakeNoLightSleepLock);
    esp_pm_lock_release(awakeCpuFrequencyLock);
  } else if (!connectedIdle && !awakePowerLocksHeld) {
    esp_pm_lock_acquire(awakeCpuFrequencyLock);
    esp_pm_lock_acquire(awakeNoLightSleepLock);
    awakePowerLocksHeld = true;
  }
  return true;
}
