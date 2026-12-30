#include "settings/settings_store.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "core/version.h"
#include "display/backlight.h"
#include "display/lcd_panel.h"
#include "infrared/ir_device_files.h"
#include "integrations/home_assistant.h"
#include "integrations/homebridge.h"
#include "integrations/mqtt.h"
#include "model/runtime_config.h"
#include "network/wifi_profiles.h"
#include "settings/config_file.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"
#include "widgets/power_widget.h"
#include "widgets/widget_settings.h"

bool cardSettingsLoaded = false;             // the card's settings are in memory

void loadCardSettings(JsonDocument &settings) {
  loadConfigFile(SETTINGS_PATH, settings);
  JsonDocument credentials(&psramJsonAllocator);
  if (loadConfigFile(CREDENTIALS_PATH, credentials)) settings["credentials"].set(credentials);
}

/*
  Puts settings from WebConfig, a backup or an old card over the current ones.

  Key by key, so whatever the sender does not know keeps its value. An empty
  login or an empty list of networks is not a value but the absence of one:
  WebConfig sends empty fields for what it has not loaded, and a backup made
  after a factory reset is full of them. Clearing one is done on its own page.
*/
void mergeIncomingSettings(JsonDocument &settings, JsonObjectConst incoming) {
  auto mergeCredential = [&](const char *key, JsonVariantConst value) {
    if (value.is<const char *>() ? !value.as<const char *>()[0]
        : value.is<JsonArrayConst>() ? value.as<JsonArrayConst>().size() == 0
        : value.isNull()) return;
    settings["credentials"][key] = value;
  };
  // Service addresses came outside the credentials block as well. The block is
  // the newer of the two, so it goes last.
  static const char *addressKeys[] = {
    "mqttHost", "mqttPort", "mqttClientId", "homeAssistantUrl"
  };
  for (JsonPairConst entry : incoming) {
    if (entry.key() == "credentials" || entry.key() == "savedBy") continue;
    bool isAddress = false;
    for (const char *key : addressKeys) isAddress = isAddress || entry.key() == key;
    if (!isAddress) settings[entry.key()] = entry.value();
  }
  for (const char *key : addressKeys) mergeCredential(key, incoming[key]);
  for (JsonPairConst entry : incoming["credentials"].as<JsonObjectConst>()) {
    mergeCredential(entry.key().c_str(), entry.value());
  }
}

// What the remote is using now, as it is stored on the card.
static void describeSettings(JsonDocument &settings) {
  settings["wifiEnabled"] = wifiOn;
  settings["keepWifiConnected"] = keepWifiConnected;
  settings["bluetoothEnabled"] = bluetoothOn;
  settings["clockEnabled"] = clockEnabled;
  settings["clockUseInternetTime"] = clockUseInternetTime;
  settings["clock24Hour"] = clock24Hour;
  settings["clockCity"] = clockCityName;
  settings["city"] = clockCityName;
  settings["clockUtcOffsetMinutes"] = clockUtcOffsetMinutes;
  settings["manualClockEpoch"] = manualClockEpoch;
  settings["brightness"] = brightness;
  settings["sleepSeconds"] = timeoutSeconds;
  settings["deepSleepMinutes"] = deepSleepMinutes;
  settings["wakeSensitivity"] = wakeSensitivity;
  settings["wakeMode"] = wakeMode;
  settings["displayGamma"] = displayGamma;
  settings["displaySaturation"] = displaySaturation;
  settings["displayRgb666"] = displayRgb666;
  settings["displayInverted"] = displayInverted;
  settings["physicalRepeatEnabled"] = irRepeatEnabled;
  settings["irRepeatEnabled"] = irRepeatEnabled;
  settings["chromecastRepeatEnabled"] = chromecastRepeatEnabled;
  settings["physicalRepeatDelayMs"] = physicalRepeatDelayMs;
  settings["physicalRepeatRateHz"] = physicalRepeatRateHz;
  settings["buttonBacklightBrightness"] = buttonBacklightBrightness;
  settings["faceDownSleepEnabled"] = faceDownSleepEnabled;
  settings["debugSplit"] = debugSplitEnabled;
  settings["bluetoothSleepEnabled"] = bluetoothSleepEnabled;
  settings["mqttEnabled"] = mqttEnabled;
  settings["homeAssistantEnabled"] = haEnabled;
  settings["networkTimeoutSeconds"] = networkTimeoutSeconds;
  if (irNameOverrideCount) {
    JsonObject irNamesOut = settings["irDeviceNames"].to<JsonObject>();
    for (uint8_t i = 0; i < irNameOverrideCount; i++) {
      irNamesOut[irNameOverrides[i].path] = irNameOverrides[i].name;
    }
  } else {
    settings.remove("irDeviceNames");
  }
  settings["debugTouch"] = debugTouchEnabled;
  settings["debugCpuRam"] = debugCpuRamEnabled;
  settings["debugAccelerometer"] = debugAccelerometerEnabled;
  settings["debugFps"] = debugFpsEnabled;
  settings["microphoneTestAudio"] = microphoneTestAudioEnabled;
  JsonArray debugRows = settings["debugRowPixels"].to<JsonArray>();
  for (uint8_t i = 0; i < 5; i++) debugRows.add(debugRowPixels[i]);
  settings["buttonIconSize"] = buttonIconSize;
  settings["buttonTextSize"] = buttonTextSize;
  settings["activityIconSize"] = activityIconSize;
  settings["activityTextSize"] = activityTextSize;
  settings["buttonBoxesEnabled"] = buttonBoxesEnabled;
  settings["activityBoxesEnabled"] = activityBoxesEnabled;
  settings["remoteName"] = remoteName;
  // The display values take effect at the next start. A card or backup from a
  // remote with a different panel can therefore leave this one with an
  // unreadable screen, which the Red+Blue rescue combo undoes.
  settings["menuStyle"] = menuStyle;
  settings["pageSwipeStyle"] = pageSwipeStyle;
  settings["pageSwipeMs"] = pageSwipeMs;
  settings["touchMinHoldMs"] = touchMinHoldMs;
  settings["touchMaxHoldMs"] = touchMaxHoldMs;
  settings["buttonMinPressMs"] = buttonMinPressMs;
  settings["buttonMaxPressMs"] = buttonMaxPressMs;
  settings["displayModule"] = displayModuleChoice;
  settings["displayDriver"] = displayDriverChoice;
  settings["lcdBusHz"] = lcdFreqHz;
  settings["lcdBufferMode"] = lcdBufferMode;
  settings["lcdDriveStrength"] = lcdDriveStrength;
  settings["backlightPwmHz"] = backlightPwmHz;
  settings["debugMenuVisible"] = debugMenuVisible;
}

static void describeCredentials(JsonDocument &credentials) {
  credentials["wifiSsid"] = selectedWifiSsid;
  JsonArray wifiOut = credentials["wifiProfiles"].to<JsonArray>();
  for (uint8_t i = 0; i < wifiProfileCount; i++) {
    JsonObject profile = wifiOut.add<JsonObject>();
    profile["ssid"] = wifiProfiles[i].ssid;
    profile["password"] = wifiProfiles[i].password;
  }
  credentials["homebridgeAddress"] = homebridgeAddress;
  credentials["homebridgeUsername"] = homebridgeUsername;
  credentials["homebridgePassword"] = homebridgePassword;
  credentials["mqttHost"] = mqttHost;
  credentials["mqttUsername"] = mqttUsername;
  credentials["mqttPassword"] = mqttPassword;
  credentials["mqttClientId"] = mqttClientId;
  credentials["mqttPort"] = mqttPort;
  credentials["homeAssistantUrl"] = haBaseUrl;
  credentials["homeAssistantToken"] = haToken;
}

// incoming: settings that just arrived, for the keys this firmware does not know.
bool saveSettingsToCard(JsonObjectConst incoming) {
  if (settingsSaveBlocked) return true;
  if (!sdReady) return false;
  if (!cardSettingsLoaded) {
    // The card was inserted after the start. It decides, so read it first.
    pendingRuntimeReload = true;
    runtimeReloadAfterMs = millis();
    return true;
  }
  JsonDocument settings(&psramJsonAllocator);
  loadConfigFile(SETTINGS_PATH, settings);
  if (!incoming.isNull()) {
    mergeIncomingSettings(settings, incoming);
    settings.remove("credentials");
  }
  describeSettings(settings);
  settings["savedBy"] = OPENREMOTE_VERSION_TEXT;
  JsonDocument credentials(&psramJsonAllocator);
  loadConfigFile(CREDENTIALS_PATH, credentials);
  describeCredentials(credentials);
  bool settingsSaved = saveConfigFile(SETTINGS_PATH, settings);
  return saveConfigFile(CREDENTIALS_PATH, credentials) && settingsSaved;
}

// Adds the settings to a copy of runtime.json, for WebConfig, Studio and backups.
void composeSettings(JsonDocument &runtime, bool withCredentials) {
  JsonDocument settings(&psramJsonAllocator);
  loadConfigFile(SETTINGS_PATH, settings);
  describeSettings(settings);
  JsonDocument credentials(&psramJsonAllocator);
  describeCredentials(credentials);
  settings["credentials"].set(credentials);
  JsonObjectConst incoming = runtime["settings"].as<JsonObjectConst>();
  if (!incoming.isNull()) mergeIncomingSettings(settings, incoming);
  settings.remove("savedBy");
  if (!withCredentials) settings.remove("credentials");
  runtime["settings"].set(settings);
}

// runtime.json as Studio expects it over USB: with the settings in it.
bool exportRuntimeConfig() {
  JsonDocument runtime(&psramJsonAllocator);
  if (!readConfigFile(RUNTIME_CONFIG_PATH, runtime)) return false;
  composeSettings(runtime, false);
  File file = SD.open(RUNTIME_EXPORT_PATH, FILE_WRITE);
  if (!file) return false;
  size_t written = serializeJson(runtime, file);
  file.close();
  return written == measureJson(runtime);
}

// The Power widgets' history length, which the LCD can change. It belongs to
// the widgets, so it stays in runtime.json.
bool saveWidgetRanges() {
  if (!sdReady) return false;
  JsonDocument doc(&psramJsonAllocator);
  if (!readConfigFile(RUNTIME_CONFIG_PATH, doc)) return false;
  doc["widgets"]["power"]["range"] =
    POWER_RANGE_KEYS[widgetSettings.powerRange % POWER_RANGE_COUNT];
  for (JsonObject row : doc["customWidgets"].as<JsonArray>()) {
    uint8_t index = findCustomWidgetIndex(row["id"] | "");
    if (index >= customWidgetCount) continue;
    uint8_t range = customWidgets[index].powerRange;
    row["powerRange"] = range < POWER_RANGE_COUNT ? POWER_RANGE_KEYS[range] : "inherit";
  }
  String error;
  return saveRuntimeConfigDocument(doc, error);
}
