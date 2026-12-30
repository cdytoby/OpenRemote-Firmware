#include "settings/settings_json.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "display/backlight.h"
#include "display/display_flush.h"
#include "display/lcd_panel.h"
#include "integrations/home_assistant.h"
#include "integrations/homebridge.h"
#include "integrations/mqtt.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "power/deep_sleep.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"

void applySettingsJson(JsonVariantConst settings) {
  if (settings.isNull()) return;
  bool previousWifiOn = wifiOn;

  // Everything here comes from the SD card, which decides: an empty value is a
  // value too, such as a network that was forgotten. What arrives from WebConfig
  // or a backup has already been filtered by mergeIncomingSettings().
  JsonObjectConst credentials = settings["credentials"].as<JsonObjectConst>();
  if (!credentials.isNull()) {
    auto takeString = [&](const char *key, String &target) {
      const char *value = credentials[key].as<const char *>();
      if (value) target = value;
    };
    takeString("homebridgeAddress", homebridgeAddress);
    takeString("homebridgeUsername", homebridgeUsername);
    takeString("homebridgePassword", homebridgePassword);
    takeString("mqttHost", mqttHost);
    takeString("mqttUsername", mqttUsername);
    takeString("mqttPassword", mqttPassword);
    takeString("mqttClientId", mqttClientId);
    takeString("homeAssistantUrl", haBaseUrl);
    takeString("homeAssistantToken", haToken);
    mqttPort = (uint16_t)constrain((int)(credentials["mqttPort"] | (int)mqttPort), 1, 65535);
    takeString("wifiSsid", selectedWifiSsid);
    JsonArrayConst wifiIn = credentials["wifiProfiles"].as<JsonArrayConst>();
    if (!wifiIn.isNull()) {
      wifiProfileCount = 0;
      for (JsonObjectConst profile : wifiIn) {
        if (wifiProfileCount >= MAX_WIFI_PROFILES) break;
        const char *ssid = profile["ssid"].as<const char *>();
        if (!ssid || !ssid[0]) continue;
        wifiProfiles[wifiProfileCount].ssid = ssid;
        wifiProfiles[wifiProfileCount].password = profile["password"] | "";
        wifiProfileCount++;
      }
    }
    // The copy in internal flash, for a start without a card.
    saveWifiProfiles();
    saveHomebridgeCredentials(homebridgeAddress, homebridgeUsername, homebridgePassword);
    saveMqttCredentials(mqttHost, mqttPort, mqttUsername, mqttPassword, mqttClientId);
    saveHomeAssistantCredentials(haBaseUrl, haToken);
  }
  const char *configuredName = settings["remoteName"].as<const char *>();
  if (configuredName && configuredName[0]) remoteName = configuredName;
  wifiOn = settings["wifiEnabled"] | wifiOn;
  keepWifiConnected = settings["keepWifiConnected"] | keepWifiConnected;
  if (!wifiOn) keepWifiConnected = false;
  bluetoothOn = settings["bluetoothEnabled"] | bluetoothOn;
  clockEnabled = settings["clockEnabled"] | clockEnabled;
  clockUseInternetTime = settings["clockUseInternetTime"] | clockUseInternetTime;
  clock24Hour = settings["clock24Hour"] | clock24Hour;
  const char *city = settings["clockCity"].as<const char *>();
  if (city && city[0]) clockCityName = city;
  clockUtcOffsetMinutes = constrain(
    (int)(settings["clockUtcOffsetMinutes"] | clockUtcOffsetMinutes),
    -12 * 60, 14 * 60);
  uint64_t configuredManualEpoch = settings["manualClockEpoch"] | (uint64_t)0;
  if (configuredManualEpoch > 0) manualClockEpoch = configuredManualEpoch;
  wakeMode = constrain((int)(settings["wakeMode"] | wakeMode),
                       (int)WAKE_MODE_MOTION, (int)WAKE_MODE_BUTTON);
  brightness = constrain((int)(settings["brightness"] | brightness), 5, 100);
  timeoutSeconds = constrain((int)(settings["sleepSeconds"] | timeoutSeconds), 5, 120);
  deepSleepMinutes = normaliseDeepSleepMinutes(
    settings["deepSleepMinutes"] | deepSleepMinutes);
  wakeSensitivity = constrain((int)(settings["wakeSensitivity"] | wakeSensitivity), 1, 100);
  displayGamma = constrain((int)(settings["displayGamma"] | displayGamma), 50, 250);
  displaySaturation = constrain((int)(settings["displaySaturation"] | displaySaturation), 0, 200);
  displayRgb666 = settings["displayRgb666"] | displayRgb666;
  displayInverted = settings["displayInverted"] | displayInverted;
  bool legacyRepeatEnabled = settings["physicalRepeatEnabled"] | irRepeatEnabled;
  irRepeatEnabled = settings["irRepeatEnabled"] | legacyRepeatEnabled;
  chromecastRepeatEnabled = settings["chromecastRepeatEnabled"] |
                             legacyRepeatEnabled;
  physicalRepeatDelayMs = constrain(
    (int)(settings["physicalRepeatDelayMs"] | physicalRepeatDelayMs),
    (int)BUTTON_REPEAT_DELAY_MIN_MS, (int)BUTTON_REPEAT_DELAY_MAX_MS);
  physicalRepeatDelayMs = ((physicalRepeatDelayMs + 25U) / 50U) * 50U;
  physicalRepeatRateHz = constrain(
    (int)(settings["physicalRepeatRateHz"] | physicalRepeatRateHz),
    (int)BUTTON_REPEAT_RATE_MIN_HZ, (int)BUTTON_REPEAT_RATE_MAX_HZ);
  buttonBacklightBrightness = (uint8_t)constrain(
    (int)(settings["buttonBacklightBrightness"] | (int)buttonBacklightBrightness), 0, 100);
  faceDownSleepEnabled = settings["faceDownSleepEnabled"] | faceDownSleepEnabled;
  debugSplitEnabled = settings["debugSplit"] | debugSplitEnabled;
  bluetoothSleepEnabled = settings["bluetoothSleepEnabled"] | bluetoothSleepEnabled;
  mqttEnabled = settings["mqttEnabled"] | mqttEnabled;
  haEnabled = settings["homeAssistantEnabled"] | haEnabled;
  networkTimeoutSeconds = constrain(
    (int)(settings["networkTimeoutSeconds"] | (int)networkTimeoutSeconds),
    (int)NETWORK_TIMEOUT_MIN_SECONDS, (int)NETWORK_TIMEOUT_MAX_SECONDS);
  debugTouchEnabled = settings["debugTouch"] | debugTouchEnabled;
  debugCpuRamEnabled = settings["debugCpuRam"] | debugCpuRamEnabled;
  debugAccelerometerEnabled =
    settings["debugAccelerometer"] | debugAccelerometerEnabled;
  debugFpsEnabled = settings["debugFps"] | debugFpsEnabled;
  microphoneTestAudioEnabled =
    settings["microphoneTestAudio"] | microphoneTestAudioEnabled;
  JsonArrayConst debugRows = settings["debugRowPixels"].as<JsonArrayConst>();
  if (!debugRows.isNull()) {
    for (uint8_t i = 0; i < 5 && i < debugRows.size(); i++) {
      debugRowPixels[i] = constrain(
        (int)(debugRows[i] | debugRowPixels[i]), 0, LCD_H - 1);
    }
  }
  buttonIconSize = constrain((int)(settings["buttonIconSize"] | buttonIconSize), 20, 64);
  buttonTextSize = constrain((int)(settings["buttonTextSize"] | buttonTextSize), 10, 24);
  activityIconSize = constrain((int)(settings["activityIconSize"] | activityIconSize), 20, 64);
  activityTextSize = constrain((int)(settings["activityTextSize"] | activityTextSize), 10, 24);
  buttonBoxesEnabled = settings["buttonBoxesEnabled"] | buttonBoxesEnabled;
  activityBoxesEnabled = settings["activityBoxesEnabled"] | activityBoxesEnabled;
  // Range checked rather than trusted: this JSON can come from a hand-edited
  // file or an older firmware, and a bad display value costs a readable screen.
  // 2 was the Stormy preview, which is now the OpenRemote style (0).
  menuStyle = ((int)(settings["menuStyle"] | menuStyle)) == 1 ? 1 : 0;
  {
    int style = settings["pageSwipeStyle"] | (int)pageSwipeStyle;
    pageSwipeStyle = (style >= 0 && style < PAGE_SWIPE_STYLE_COUNT)
      ? (uint8_t)style : (uint8_t)PAGE_SWIPE_GLIDE;
    pageSwipeMs = constrain((int)(settings["pageSwipeMs"] | (int)pageSwipeMs),
                            (int)PAGE_SWIPE_MS_MIN, (int)PAGE_SWIPE_MS_MAX);
  }
  setPressTimes(touchMinHoldMs, touchMaxHoldMs,
                settings["touchMinHoldMs"] | (int)touchMinHoldMs,
                settings["touchMaxHoldMs"] | (int)touchMaxHoldMs);
  setPressTimes(buttonMinPressMs, buttonMaxPressMs,
                settings["buttonMinPressMs"] | (int)buttonMinPressMs,
                settings["buttonMaxPressMs"] | (int)buttonMaxPressMs);
  displayModuleChoice = constrain(
    (int)(settings["displayModule"] | displayModuleChoice),
    (int)DISPLAY_MODULE_ADAFRUIT, (int)DISPLAY_MODULE_ST7789);
  displayDriverChoice = constrain(
    (int)(settings["displayDriver"] | displayDriverChoice),
    (int)DISPLAY_DRIVER_LOVYAN, (int)DISPLAY_DRIVER_ARDUINO_DMA);
  uint32_t restoredBusHz = settings["lcdBusHz"] | lcdFreqHz;
  if (lcdBusFrequencyValid(restoredBusHz)) lcdFreqHz = restoredBusHz;
  lcdBufferMode = constrain((int)(settings["lcdBufferMode"] | lcdBufferMode), 0, 1);
  lcdDriveStrength = constrain(
    (int)(settings["lcdDriveStrength"] | lcdDriveStrength), 0, 3);
  uint32_t restoredPwmHz = settings["backlightPwmHz"] | backlightPwmHz;
  if (backlightPwmFrequencyValid(restoredPwmHz) && restoredPwmHz != backlightPwmHz) {
    backlightPwmHz = restoredPwmHz;
    applyBacklightPwmFrequency();
  }
  debugMenuVisible = settings["debugMenuVisible"] | debugMenuVisible;
  raiseToWake = true;
  cacheSettings();
  applyBrightness();
  rebuildDisplayColourLut();
  applyDisplayControllerSettings();
  applyBluetoothState();
  applyClockMode();
  // The QR page owns the AP lifecycle. Settings may be saved while clients are
  // connected, but radio changes are deferred until the user leaves that page.
  if (!setupApActive && previousWifiOn != wifiOn) pendingNetworkApply = true;
}
