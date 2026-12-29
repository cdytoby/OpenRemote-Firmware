#include "power/deep_sleep.h"

#include <Arduino.h>
#include <SD.h>
#include <Wire.h>
#include <driver/gpio.h>
#include <esp_sleep.h>

#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "control/power_memory.h"
#include "display/backlight.h"
#include "display/lcd_panel.h"
#include "hardware/i2c_bus.h"
#include "hardware/pins.h"
#include "infrared/ir_transceiver.h"
#include "input/keypad.h"
#include "integrations/network_commands.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "model/runtime_storage.h"
#include "network/network_stack.h"
#include "network/wifi_profiles.h"
#include "power/battery_history.h"
#include "power/battery_log.h"
#include "power/bluetooth_idle.h"
#include "sensors/accelerometer.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"
#include "ui/navigation.h"
#include "usb/usb_serial.h"
#include "web/web_transfer.h"

struct DeepSleepRuntimeState {
  uint32_t magic;
  char activityId[48];
  char deviceId[48];
  char deviceButtonId[48];
  uint8_t powerMemoryCount;
  PowerMemoryEntry powerMemory[MAX_RUNTIME_DEVICES];
};

static const uint32_t DEEP_SLEEP_RUNTIME_MAGIC = 0x4F525444UL;
static RTC_DATA_ATTR DeepSleepRuntimeState deepSleepRuntimeState;

uint8_t normaliseDeepSleepMinutes(int minutes) {
  if (minutes <= 1) return 1;
  minutes = constrain(minutes, 5, 30);
  return (uint8_t)(((minutes + 2) / 5) * 5);
}

uint8_t deepSleepSliderIndex(uint8_t minutes) {
  if (minutes <= 1) return 0;
  return (uint8_t)constrain((minutes / 5), 1, 6);
}

uint8_t deepSleepMinutesForIndex(int index) {
  return index <= 0 ? 1 : (uint8_t)(constrain(index, 1, 6) * 5);
}

static bool waitForDeepWakeInputsIdle(uint16_t timeoutMs = 500) {
  unsigned long started = millis();
  unsigned long idleSince = 0;
  while ((uint32_t)(millis() - started) < timeoutMs) {
    if (digitalRead(PIN_ACC_INT) == LOW) {
      uint8_t ignored = 0;
      readReg8(ADDR_LIS3DH, 0x31, ignored);
    }
    if (digitalRead(PIN_TCA_INT) == LOW) serviceKeypad(millis());

    bool idle = digitalRead(PIN_ACC_INT) == HIGH &&
                (!tca8418Ready || digitalRead(PIN_TCA_INT) == HIGH);
    if (!idle) idleSince = 0;
    else if (idleSince == 0) idleSince = millis();
    else if ((uint32_t)(millis() - idleSince) >= 80UL) return true;
    delay(10);
  }
  Serial.printf("Deep wake input busy: accelerometer=%d keypad=%d\n",
                digitalRead(PIN_ACC_INT), digitalRead(PIN_TCA_INT));
  return false;
}

bool waitForWakeInputsIdle(bool accelerometerWake, bool keypadWake,
                           uint16_t timeoutMs) {
  unsigned long started = millis();
  unsigned long idleSince = 0;
  while ((uint32_t)(millis() - started) < timeoutMs) {
    if (keypadWake && digitalRead(PIN_TCA_INT) == LOW) serviceKeypad(millis());
    if (accelerometerWake && digitalRead(PIN_ACC_INT) == HIGH) {
      uint8_t ignored = 0;
      readReg8(ADDR_LIS3DH, 0x31, ignored);
    }
    bool idle = (!accelerometerWake || digitalRead(PIN_ACC_INT) == LOW) &&
                (!keypadWake || digitalRead(PIN_TCA_INT) == HIGH);
    if (!idle) idleSince = 0;
    else if (idleSince == 0) idleSince = millis();
    else if ((uint32_t)(millis() - idleSince) >= 80UL) return true;
    delay(10);
  }
  return false;
}

static void neutraliseRev5DisplayBusForDeepSleep() {
  const int displayPins[] = {
    PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_WR, PIN_LCD_RD,
    PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3,
    PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7
  };
  for (int pin : displayPins) {
    pinMode(pin, INPUT_PULLDOWN);
  }
}

static void isolateRev5SdBusForDeepSleep() {
  pinMode(PIN_SD_CS, INPUT_PULLDOWN);
  pinMode(PIN_SD_MISO, INPUT_PULLDOWN);
  pinMode(PIN_SD_MOSI, INPUT_PULLDOWN);
  pinMode(PIN_SD_SCK, INPUT_PULLDOWN);
}

static void isolateRev5I2cBusForDeepSleep() {
  // Wake sources are already configured and latched before this runs. Driving
  // the bus low briefly, then parking both lines low, avoids feeding the
  // unpowered touch controller through its I2C protection diodes.
  Wire.end();
  pinMode(PIN_I2C_SCL, OUTPUT);
  digitalWrite(PIN_I2C_SCL, LOW);
  delay(2);
  pinMode(PIN_I2C_SDA, OUTPUT);
  digitalWrite(PIN_I2C_SDA, LOW);
  pinMode(PIN_I2C_SCL, INPUT_PULLDOWN);
  pinMode(PIN_I2C_SDA, INPUT_PULLDOWN);
}

void releaseDeepSleepPinHolds() {
  gpio_deep_sleep_hold_dis();
  gpio_hold_dis((gpio_num_t)PIN_LCD_EN);
  gpio_hold_dis((gpio_num_t)PIN_LCD_BL);
  gpio_hold_dis((gpio_num_t)PIN_BUTTON_BL);
  gpio_hold_dis((gpio_num_t)PIN_IR_VCC);
  gpio_hold_dis((gpio_num_t)PIN_IR_LED);
  gpio_hold_dis((gpio_num_t)PIN_SD_EN);
  gpio_hold_dis((gpio_num_t)PIN_MIC_POWER);
  gpio_hold_dis((gpio_num_t)PIN_ACC_INT);
  gpio_hold_dis((gpio_num_t)PIN_TCA_INT);
}

static void saveDeepSleepRuntimeState() {
  memset(&deepSleepRuntimeState, 0, sizeof(deepSleepRuntimeState));
  deepSleepRuntimeState.magic = DEEP_SLEEP_RUNTIME_MAGIC;
  if (activeActivity >= 0 && activeActivity < ACTIVITY_COUNT) {
    strlcpy(deepSleepRuntimeState.activityId, activities[activeActivity].id,
            sizeof(deepSleepRuntimeState.activityId));
  }
  if (activeDevice >= 0 && activeDevice < DEVICE_COUNT) {
    strlcpy(deepSleepRuntimeState.deviceId, devices[activeDevice].id,
            sizeof(deepSleepRuntimeState.deviceId));
  }
  if (activeDeviceButton >= 0 && activeDeviceButton < DEVICE_COUNT) {
    strlcpy(deepSleepRuntimeState.deviceButtonId, devices[activeDeviceButton].id,
            sizeof(deepSleepRuntimeState.deviceButtonId));
  }
  deepSleepRuntimeState.powerMemoryCount =
    min(powerMemoryCount, (uint8_t)MAX_RUNTIME_DEVICES);
  memcpy(deepSleepRuntimeState.powerMemory, powerMemory,
         deepSleepRuntimeState.powerMemoryCount * sizeof(PowerMemoryEntry));
}

void restoreDeepSleepRuntimeState(esp_sleep_wakeup_cause_t wakeCause) {
  if ((wakeCause != ESP_SLEEP_WAKEUP_EXT1 && wakeCause != ESP_SLEEP_WAKEUP_TIMER) ||
      deepSleepRuntimeState.magic != DEEP_SLEEP_RUNTIME_MAGIC) {
    deepSleepRuntimeState.magic = 0;
    return;
  }

  powerMemoryCount =
    min(deepSleepRuntimeState.powerMemoryCount, (uint8_t)MAX_RUNTIME_DEVICES);
  memcpy(powerMemory, deepSleepRuntimeState.powerMemory,
         powerMemoryCount * sizeof(PowerMemoryEntry));
  activeActivity = -1;
  activeDevice = -1;
  activeDeviceButton = -1;
  for (uint8_t i = 0; i < ACTIVITY_COUNT; i++) {
    if (strcmp(activities[i].id, deepSleepRuntimeState.activityId) == 0) {
      activeActivity = i;
      break;
    }
  }
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    if (strcmp(devices[i].id, deepSleepRuntimeState.deviceId) == 0) {
      activeDevice = i;
      break;
    }
  }
  if (activeActivity >= 0) {
    Device *buttonDevice = findRuntimeDevice(deepSleepRuntimeState.deviceButtonId);
    if (buttonDevice) activeDeviceButton = (int)(buttonDevice - devices);
  }
  Serial.printf("Deep sleep state: activity=%d device=%d deviceButton=%d power=%u\n",
                activeActivity, activeDevice, activeDeviceButton, powerMemoryCount);
}

bool enterDeepPowerSleep(bool allowQrPage) {
  if (networkTaskBusy()) return false;   // seconds at most
  if (!lis3dhReady || !raiseToWake ||
      (webConfigQrPageActive() && !allowQrPage) ||
      webConfigTransferBusy() ||
      usbSdTransferActive() || usbStudioLinkActive() || ntpSyncPending ||
      connectedIdleRequired() || bluetoothPairingWindowOpen() ||
      bluetoothSettingsPageActive()) {
    Serial.printf(
      "Deep sleep deferred: accelerometer=%s raise=%s qr=%s transfer=%s usb=%s ntp=%s ble=%s pairing=%s keepWifi=%s\n",
      lis3dhReady ? "ready" : "missing", raiseToWake ? "on" : "off",
      webConfigQrPageActive() ? "active" : "off",
      webConfigTransferBusy() ? "active" : "off",
      usbSdTransferActive() ? "active" : "off",
      ntpSyncPending ? "active" : "off",
      bluetoothActivitySessionRequired() ? "required" : "off",
      bluetoothPairingWindowOpen() ? "open" : "off",
      wifiKeepAliveWanted() ? "on" : "off");
    return false;
  }

  serviceKeypad(millis());
  if (!configureLis3dhDeepSleepWake() || !waitForDeepWakeInputsIdle()) {
    configureLis3dhAwake();
    Serial.println("Deep sleep deferred: Rev 5 wake input active");
    return false;
  }
  saveDeepSleepRuntimeState();
  serviceBatteryHistory(millis(), true);
  scheduleBatteryHistorySave();
  flushSettingsToCard();
  batteryLog("deep-sleep", clockUseInternetTime ? "wake=motion/button/charger/3am" : "wake=motion/button/charger");
  if (bleReady) stopBluetoothRadio("deep sleep");
  stopNetworkStack();
  stopIrReceiver();
  pinMode(PIN_IR_RX, INPUT);
  digitalWrite(PIN_IR_LED, HIGH);
  digitalWrite(PIN_IR_VCC, LOW);
  setLcdControllerSleeping(true);
  buttonBacklight(false);
  if (backlightPwmReady) ledcWrite(PIN_LCD_BL, BACKLIGHT_PWM_MAX);
  SD.end();
  digitalWrite(PIN_SD_EN, HIGH);
  isolateRev5SdBusForDeepSleep();

  // The unpowered ILI9341 can otherwise be back-fed through any parallel-bus
  // signal left high. Park every data and control signal low before removing
  // panel and touch power.
  neutraliseRev5DisplayBusForDeepSleep();
  digitalWrite(PIN_LCD_EN, HIGH);

  // External gate pulls keep the switched rails off. Input modes avoid output
  // pad leakage; deep-sleep holds preserve those states when GPIO power drops.
  if (backlightPwmReady) ledcDetach(PIN_LCD_BL);
  if (buttonBacklightPwmReady) ledcDetach(PIN_BUTTON_BL);
  pinMode(PIN_LCD_BL, INPUT_PULLUP);
  pinMode(PIN_LCD_EN, INPUT_PULLUP);
  pinMode(PIN_BUTTON_BL, INPUT_PULLDOWN);
  pinMode(PIN_IR_VCC, INPUT_PULLDOWN);
  pinMode(PIN_IR_LED, INPUT_PULLUP);
  pinMode(PIN_IR_RX, INPUT);
  pinMode(PIN_SD_EN, INPUT_PULLUP);
  pinMode(PIN_MIC_POWER, INPUT_PULLDOWN);
  pinMode(PIN_CHARGE_STATUS, INPUT_PULLDOWN);

  isolateRev5I2cBusForDeepSleep();

  gpio_hold_en((gpio_num_t)PIN_LCD_EN);
  gpio_hold_en((gpio_num_t)PIN_LCD_BL);
  gpio_hold_en((gpio_num_t)PIN_BUTTON_BL);
  gpio_hold_en((gpio_num_t)PIN_IR_VCC);
  gpio_hold_en((gpio_num_t)PIN_IR_LED);
  gpio_hold_en((gpio_num_t)PIN_SD_EN);
  gpio_hold_en((gpio_num_t)PIN_MIC_POWER);
  gpio_hold_en((gpio_num_t)PIN_ACC_INT);
  gpio_hold_en((gpio_num_t)PIN_TCA_INT);
  gpio_deep_sleep_hold_en();

  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_sleep_enable_ext1_wakeup(DEEP_SLEEP_WAKE_MASK, ESP_EXT1_WAKEUP_ANY_LOW);
  if (clockUseInternetTime) {
    time_t epoch = time(nullptr);
    if (epoch > 1700000000) {
      tm nextSync = {};
      localtime_r(&epoch, &nextSync);
      nextSync.tm_hour = 3;
      nextSync.tm_min = 0;
      nextSync.tm_sec = 0;
      time_t nextEpoch = mktime(&nextSync);
      if (nextEpoch <= epoch) nextEpoch += 86400;
      esp_sleep_enable_timer_wakeup((uint64_t)(nextEpoch - epoch) * 1000000ULL);
    }
  }
  Serial.printf("Deep sleep: Rev 5 EXT1 armed mask=0x%llX acc=%d keypad=%d\n",
                DEEP_SLEEP_WAKE_MASK, digitalRead(PIN_ACC_INT),
                digitalRead(PIN_TCA_INT));
  Serial.flush();
  delay(20);
  esp_deep_sleep_start();
  return true;
}
