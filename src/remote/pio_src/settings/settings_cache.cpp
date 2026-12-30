#include "settings/settings_cache.h"

#include <Arduino.h>
#include <Preferences.h>

#include "bluetooth/atvv_protocol.h"
#include "bluetooth/bluetooth_pairing.h"
#include "display/backlight.h"
#include "display/lcd_panel.h"
#include "display/panel_presets.h"
#include "integrations/home_assistant.h"
#include "integrations/homebridge.h"
#include "integrations/mqtt.h"
#include "network/wifi_profiles.h"
#include "power/deep_sleep.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"

Preferences preferences;

void loadSettings() {
  preferences.begin(PREFERENCES_NAMESPACE, true);
  wifiOn = preferences.getBool("wifi", true);
  keepWifiConnected = preferences.getBool("wifiKeep", false);
  bluetoothOn = preferences.getBool("ble", true);
  bleBonded = preferences.getBool("bleBonded", false);
  atvvRememberedInteractionModel =
    preferences.getUChar("atvvModel", ATVV_INTERACTION_ON_REQUEST);
  atvv16kConsecutiveFailures = preferences.getUChar("atvv16kBad", 0);
  mqttEnabled = preferences.getBool("mqEn", false);
  haEnabled = preferences.getBool("haEn", false);
  clockEnabled = preferences.getBool("clock", true);
  clockUseInternetTime = preferences.getBool("ntp", true);
  clock24Hour = preferences.getBool("clock24", false);
  wakeMode = constrain((int)preferences.getUChar("wakeMode", WAKE_MODE_MOTION),
                       (int)WAKE_MODE_MOTION, (int)WAKE_MODE_BUTTON);
  brightness = preferences.getUChar("bright", 72);
  timeoutSeconds = preferences.getUChar("sleep", 25);
  deepSleepMinutes = normaliseDeepSleepMinutes(
    preferences.getUChar("deepMin", 10));
  wakeSensitivity = constrain((int)preferences.getUChar("wake", 58), 1, 100);
  displayGamma = constrain((int)preferences.getUShort("gamma", 100), 50, 250);
  displaySaturation = constrain((int)preferences.getUShort("saturation", 100), 0, 200);
  displayRgb666 = preferences.getBool("rgb666", false);
  displayInverted = preferences.getBool("invert", DISPLAY_FACTORY_DEFAULT.invert);
  // Every one of these defaults is DISPLAY_FACTORY_DEFAULT's, spelled out here
  // because Preferences wants a literal per key. A freshly programmed ESP32 has
  // none of them stored and therefore comes up on exactly that configuration:
  // Adafruit, invert off, LovyanGFX, 20MHz, double buffered, default pressure.
  displayDriverChoice = preferences.getUChar("dispDrv", DISPLAY_FACTORY_DEFAULT.driver);
  displayModuleChoice = preferences.getUChar("dispMod", DISPLAY_FACTORY_DEFAULT.module);
  // Defaults to 20MHz. A fresh flash or a factory reset therefore comes up at
  // the speed every supported panel is known to tolerate; anyone running an
  // ILI9341 can raise it to 40 in LCD Clock and that choice is then kept.
  lcdFreqHz = preferences.getULong("lcdFreqHz", DISPLAY_FACTORY_DEFAULT.busHz);
  lcdBufferMode = preferences.getUChar("lcdBufMode", DISPLAY_FACTORY_DEFAULT.bufferMode);
  lcdDriveStrength = constrain(
    (int)preferences.getUChar("lcdDriveStr", DISPLAY_FACTORY_DEFAULT.driveStrength), 0, 3);
  backlightPwmHz = preferences.getULong("blPwmHz", BACKLIGHT_PWM_HZ);
  if (!backlightPwmFrequencyValid(backlightPwmHz)) backlightPwmHz = BACKLIGHT_PWM_HZ;
  menuStyle = preferences.getUChar("menuStyle", 0);
  // 0 OpenRemote, 1 OMOTE. 2 was the Stormy preview, which became OpenRemote.
  if (menuStyle > 1) menuStyle = 0;
  pageSwipeStyle = preferences.getUChar("swipeStyle", PAGE_SWIPE_GLIDE);
  if (pageSwipeStyle >= PAGE_SWIPE_STYLE_COUNT) pageSwipeStyle = PAGE_SWIPE_GLIDE;
  pageSwipeMs = constrain((int)preferences.getUShort("swipeMs", PAGE_SWIPE_MS_DEFAULT),
                          (int)PAGE_SWIPE_MS_MIN, (int)PAGE_SWIPE_MS_MAX);
  setPressTimes(touchMinHoldMs, touchMaxHoldMs, preferences.getUShort("touchHold", 0),
                preferences.getUShort("touchMax", TOUCH_MAX_HOLD_MS_DEFAULT));
  setPressTimes(buttonMinPressMs, buttonMaxPressMs, preferences.getUShort("btnMin", 0),
                preferences.getUShort("btnMax", 0));
  bool legacyRepeatEnabled = preferences.getBool("btnRpt", true);
  irRepeatEnabled = preferences.getBool("irRpt", legacyRepeatEnabled);
  chromecastRepeatEnabled = preferences.getBool("castRpt", legacyRepeatEnabled);
  physicalRepeatDelayMs = constrain(
    (int)preferences.getUShort("btnDelay", 400),
    (int)BUTTON_REPEAT_DELAY_MIN_MS, (int)BUTTON_REPEAT_DELAY_MAX_MS);
  physicalRepeatDelayMs = ((physicalRepeatDelayMs + 25U) / 50U) * 50U;
  physicalRepeatRateHz = constrain(
    (int)preferences.getUChar("btnRate", 9),
    (int)BUTTON_REPEAT_RATE_MIN_HZ, (int)BUTTON_REPEAT_RATE_MAX_HZ);
  networkTimeoutSeconds = constrain((int)preferences.getUChar("netLimit", 10),
    (int)NETWORK_TIMEOUT_MIN_SECONDS, (int)NETWORK_TIMEOUT_MAX_SECONDS);
  buttonBacklightBrightness = (uint8_t)constrain(
    (int)preferences.getUChar("btnLight", 100), 0, 100);
  faceDownSleepEnabled = preferences.getBool("faceSleep", true);
  debugMenuVisible = preferences.getBool("dbgMenu", false);
  debugSplitEnabled = preferences.getBool("dbgSplit", false);
  bluetoothSleepEnabled = preferences.getBool("bleSleep", false);
  debugTouchEnabled = preferences.getBool("dbgTouch", false);
  debugCpuRamEnabled = preferences.getBool("dbgCpu", false);
  debugAccelerometerEnabled = preferences.getBool("dbgAccel", false);
  debugFpsEnabled = preferences.getBool("dbgFps", false);
  microphoneTestAudioEnabled = preferences.getBool("micTest", false);
  static const uint16_t defaultRows[5] = {246, 195, 144, 93, 42};
  for (uint8_t i = 0; i < 5; i++) {
    char key[8];
    snprintf(key, sizeof(key), "dbgRow%u", i + 1);
    debugRowPixels[i] = constrain(
      (int)preferences.getUShort(key, defaultRows[i]), 0, LCD_H - 1);
  }
  manualClockEpoch = preferences.getULong64("manualTs", 0);
  clockCityName = preferences.getString("city", "Canberra");
  clockUtcOffsetMinutes = constrain(
    (int)preferences.getShort("utcOffset", 600), -12 * 60, 14 * 60);
  selectedWifiSsid = preferences.getString("ssid", "");
  String legacyWifiPassword = preferences.getString("pass", "");
  wifiProfileCount = min((uint8_t)preferences.getUChar("wifiCnt", 0),
                         MAX_WIFI_PROFILES);
  for (uint8_t i = 0; i < wifiProfileCount; i++) {
    String ssidKey = wifiProfileKey('S', i);
    String passKey = wifiProfileKey('P', i);
    wifiProfiles[i].ssid = preferences.getString(ssidKey.c_str(), "");
    wifiProfiles[i].password = preferences.getString(passKey.c_str(), "");
  }
  homebridgeAddress = preferences.getString("hbAddr", "");
  homebridgeUsername = preferences.getString("hbUser", "");
  homebridgePassword = preferences.getString("hbPass", "");
  mqttHost = preferences.getString("mqHost", "");
  mqttUsername = preferences.getString("mqUser", "");
  mqttPassword = preferences.getString("mqPass", "");
  mqttClientId = preferences.getString("mqCid", "");
  mqttPort = (uint16_t)preferences.getUShort("mqPort", 1883);
  haBaseUrl = preferences.getString("haUrl", "");
  haToken = preferences.getString("haToken", "");
  remoteName = preferences.getString("remoteName", "OpenRemote");
  preferences.end();

  // One-time preference migration.
  //
  // Changing a getUChar()/getBool() default only affects a remote that has
  // never stored that key. Flashing new firmware does not erase NVS, so a
  // remote that had already saved dispDrv=0 (LovyanGFX) or dbgSplit=true kept
  // them regardless of the new defaults - which is why a freshly flashed
  // remote still came up on the wrong driver with the split-line overlay on.
  // This forces both to their intended values exactly once, then records that
  // it has run so a later deliberate change in Settings > Debug sticks.
  //
  // The driver is deliberately no longer forced here. This block runs exactly
  // once per remote, and on a freshly programmed ESP32 it runs on the FIRST
  // boot - so forcing Arduino_GFX would have overwritten the new LovyanGFX
  // factory default before anyone saw it, on precisely the boards that default
  // exists for. Every remote that needed the original correction has already
  // had it and carries prefMig1, so dropping it now changes nothing for them;
  // their stored dispDrv is read normally above and left alone.
  preferences.begin(PREFERENCES_NAMESPACE, false);
  if (!preferences.getBool("prefMig1", false)) {
    debugSplitEnabled = false;
    debugTouchEnabled = false;
    debugCpuRamEnabled = false;
    debugAccelerometerEnabled = false;
    debugFpsEnabled = false;
    preferences.putBool("dbgSplit", false);
    preferences.putBool("dbgTouch", false);
    preferences.putBool("dbgCpu", false);
    preferences.putBool("dbgAccel", false);
    preferences.putBool("dbgFps", false);
    preferences.putBool("prefMig1", true);
    Serial.println("Preferences migrated: all debug overlays off");
  }
  preferences.end();
  bool migratedWifiProfile = false;
  if (!wifiProfileCount && selectedWifiSsid.length()) {
    wifiProfiles[0].ssid = selectedWifiSsid;
    wifiProfiles[0].password = legacyWifiPassword;
    wifiProfileCount = 1;
    migratedWifiProfile = true;
  }
  for (int i = wifiProfileCount - 1; i >= 0; i--) {
    if (wifiProfiles[i].ssid.length()) continue;
    for (uint8_t j = i + 1; j < wifiProfileCount; j++) {
      wifiProfiles[j - 1] = wifiProfiles[j];
    }
    wifiProfileCount--;
    migratedWifiProfile = true;
  }
  if (!selectedWifiSsid.length() && wifiProfileCount) {
    selectedWifiSsid = wifiProfiles[0].ssid;
    migratedWifiProfile = true;
  }
  if (migratedWifiProfile) saveWifiProfiles();
  raiseToWake = true;
}

void saveHomeAssistantCredentials(const String &baseUrl, const String &token) {
  haBaseUrl = baseUrl;
  haToken = token;
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putString("haUrl", haBaseUrl);
  preferences.putString("haToken", haToken);
  preferences.end();
  scheduleSettingsSave();
}

void saveMqttCredentials(const String &host, uint16_t port, const String &username,
                         const String &password, const String &clientId) {
  mqttHost = host;
  mqttPort = port ? port : 1883;
  mqttUsername = username;
  mqttPassword = password;
  mqttClientId = clientId;
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putString("mqHost", mqttHost);
  preferences.putUShort("mqPort", mqttPort);
  preferences.putString("mqUser", mqttUsername);
  preferences.putString("mqPass", mqttPassword);
  preferences.putString("mqCid", mqttClientId);
  preferences.end();
  scheduleSettingsSave();
}

void saveHomebridgeCredentials(const String &address, const String &username,
                               const String &password) {
  homebridgeAddress = address;
  homebridgeUsername = username;
  homebridgePassword = password;
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putString("hbAddr", homebridgeAddress);
  preferences.putString("hbUser", homebridgeUsername);
  preferences.putString("hbPass", homebridgePassword);
  preferences.end();
  scheduleSettingsSave();
}

// Saves a changed setting. The SD card holds the settings; internal flash gets
// the copy the remote starts with before it can read the card.
void saveSettings() {
  cacheSettings();
  scheduleSettingsSave();
}

void cacheSettings() {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putBool("wifi", wifiOn);
  preferences.putBool("wifiKeep", keepWifiConnected);
  preferences.putBool("ble", bluetoothOn);
  preferences.putBool("bleBonded", (bool)bleBonded);
  preferences.putUChar("atvvModel", atvvRememberedInteractionModel);
  preferences.putUChar("atvv16kBad", atvv16kConsecutiveFailures);
  preferences.putBool("mqEn", mqttEnabled);
  preferences.putBool("haEn", haEnabled);
  preferences.putBool("clock", clockEnabled);
  preferences.putBool("ntp", clockUseInternetTime);
  preferences.putBool("clock24", clock24Hour);
  preferences.putUChar("wakeMode", wakeMode);
  preferences.putUChar("bright", brightness);
  preferences.putUChar("sleep", timeoutSeconds);
  preferences.putUChar("deepMin", deepSleepMinutes);
  preferences.putUChar("wake", wakeSensitivity);
  preferences.putUShort("gamma", displayGamma);
  preferences.putUShort("saturation", displaySaturation);
  preferences.putBool("rgb666", displayRgb666);
  preferences.putBool("invert", displayInverted);
  // Keep btnRpt as the legacy IR value so an older firmware still receives a
  // sensible setting if the user temporarily rolls back.
  preferences.putBool("btnRpt", irRepeatEnabled);
  preferences.putBool("irRpt", irRepeatEnabled);
  preferences.putBool("castRpt", chromecastRepeatEnabled);
  preferences.putUShort("btnDelay", physicalRepeatDelayMs);
  preferences.putUChar("btnRate", physicalRepeatRateHz);
  preferences.putUChar("netLimit", networkTimeoutSeconds);
  preferences.putUChar("btnLight", buttonBacklightBrightness);
  preferences.putBool("faceSleep", faceDownSleepEnabled);
  preferences.putBool("dbgMenu", debugMenuVisible);
  preferences.putBool("dbgSplit", debugSplitEnabled);
  preferences.putBool("bleSleep", bluetoothSleepEnabled);
  preferences.putBool("dbgTouch", debugTouchEnabled);
  preferences.putBool("dbgCpu", debugCpuRamEnabled);
  preferences.putBool("dbgAccel", debugAccelerometerEnabled);
  preferences.putBool("dbgFps", debugFpsEnabled);
  preferences.putBool("micTest", microphoneTestAudioEnabled);
  for (uint8_t i = 0; i < 5; i++) {
    char key[8];
    snprintf(key, sizeof(key), "dbgRow%u", i + 1);
    preferences.putUShort(key, debugRowPixels[i]);
  }
  preferences.putULong64("manualTs", manualClockEpoch);
  preferences.putString("city", clockCityName);
  preferences.putShort("utcOffset", clockUtcOffsetMinutes);
  preferences.putString("remoteName", remoteName);
  // The display starts before the SD card can be read, so it always starts from
  // this copy.
  preferences.putUChar("menuStyle", menuStyle);
  preferences.putUChar("swipeStyle", pageSwipeStyle);
  preferences.putUShort("swipeMs", pageSwipeMs);
  preferences.putUShort("touchHold", touchMinHoldMs);
  preferences.putUShort("touchMax", touchMaxHoldMs);
  preferences.putUShort("btnMin", buttonMinPressMs);
  preferences.putUShort("btnMax", buttonMaxPressMs);
  preferences.putUChar("dispMod", displayModuleChoice);
  preferences.putUChar("dispDrv", displayDriverChoice);
  preferences.putULong("lcdFreqHz", lcdFreqHz);
  preferences.putUChar("lcdBufMode", lcdBufferMode);
  preferences.putUChar("lcdDriveStr", lcdDriveStrength);
  preferences.putULong("blPwmHz", backlightPwmHz);
  preferences.end();
}
