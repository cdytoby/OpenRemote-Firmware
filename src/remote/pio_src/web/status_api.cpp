#include "web/status_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WiFi.h>

#include "backup/backup_job.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_hid.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "control/power_memory.h"
#include "core/version.h"
#include "infrared/ir_device_index.h"
#include "input/touch_input.h"
#include "irdb/irdb_metadata.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_scan.h"
#include "power/battery_gauge.h"
#include "power/battery_statistics.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "storage/sd_card.h"
#include "ui/settings/settings_navigation.h"
#include "weather/weather_service.h"
#include "web/web_control_requests.h"
#include "web/web_request.h"
#include "web/webconfig_page.h"
#include "widgets/widget_settings.h"

String buildStatusJson() {
  JsonDocument doc;
  doc["ok"] = true;
  doc["firmwareVersion"] = OPENREMOTE_VERSION_TEXT;
  doc["remoteName"] = remoteName;
  /*
    Answered from the last known values while a backup is running, because
    every one of these touches the SD card - SD.exists() four times over, a
    directory walk in countSavedIrDeviceFiles(), and an open of the 120 MB
    IRDB just to read its size.

    WebConfig polls /api/status continuously for the battery pill, so during a
    backup it was a second user of the card with no lock between it and the
    Arduino loop doing the writing. That is what made the write come out short,
    the size check reject it, and the whole thing start again - "100%, back to
    70%, again and again". 5.30 refused the other SD endpoints but missed this
    one, which is the one WebConfig calls most.

    Cached rather than refused: the pill keeps working, and none of these
    change while a backup is being written.
  */
  static bool cachedSdFacts = false;
  static bool cachedWebConfigInstalled = false;
  static bool cachedIrdbInstalled = false;
  static uint32_t cachedIrdbSize = 0;
  static uint16_t cachedDeviceFileCount = 0;
  if (!sdBusyWithBackupJob()) {
    cachedWebConfigInstalled = sdReady && SD.exists(WEB_CONFIG_PATH);
    cachedIrdbInstalled = sdReady && SD.exists(IRDB_PATH);
    cachedDeviceFileCount = countSavedIrDeviceFiles();
    if (cachedIrdbInstalled) {
      File irdb = SD.open(IRDB_PATH, FILE_READ);
      cachedIrdbSize = irdb ? (uint32_t)irdb.size() : 0;
      if (irdb) irdb.close();
    } else {
      cachedIrdbSize = 0;
    }
    cachedSdFacts = true;
  }
  doc["webConfigInstalled"] = cachedWebConfigInstalled;
  doc["webConfigVersion"] = installedWebConfigVersion();
  doc["irdbInstalled"] = cachedIrdbInstalled;
  // True for either form: the index embedded in OpenRemote.irdb, or the older
  // separate search.jsonl and details/ files.
  doc["irdbSearchIndexInstalled"] = irdbSearchAvailable();
  doc["irdbDetailIndexInstalled"] = irdbDetailAvailable();
  doc["irdbBuildDate"] = irdbBuildDate;
  doc["irdbDeviceCount"] = irdbDeviceCount;
  doc["deviceFileCount"] = cachedDeviceFileCount;
  doc["deviceCount"] = DEVICE_COUNT;
  JsonArray poweredOn = doc["poweredOn"].to<JsonArray>();
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    if (rememberedDeviceOn(devices[i])) poweredOn.add(devices[i].id);
  }
  doc["activityCount"] = ACTIVITY_COUNT;
  if (cachedSdFacts) doc["irdbSizeBytes"] = cachedIrdbSize;
  doc["backupBusy"] = sdBusyWithBackupJob();
  doc["sdReady"] = sdReady;
  doc["sdStatus"] = sdStatusText;
  doc["wifiEnabled"] = wifiOn;
  doc["wifiConnected"] = WiFi.status() == WL_CONNECTED;
  doc["ssid"] = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : "";
  doc["stationIp"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "";
  doc["setupSsid"] = setupApSsid;
  doc["setupIp"] = WiFi.softAPIP().toString();
  doc["setupApActive"] = setupApActive;
  doc["bluetoothEnabled"] = bluetoothOn;
  doc["bluetoothActive"] = bleReady;
  doc["bluetoothHidReady"] = bleReady;
  doc["bluetoothConnected"] = (bool)bleConnected;
  doc["bluetoothPaired"] = (bool)bleBonded;
  doc["bluetoothPairing"] = blePairingMode;
  doc["bluetoothName"] = BLE_HID_NAME;
  doc["clockEnabled"] = clockEnabled;
  doc["clockUseInternetTime"] = clockUseInternetTime;
  doc["clock24Hour"] = clock24Hour;
  doc["clockCity"] = clockCityName;
  doc["clockUtcOffsetMinutes"] = clockUtcOffsetMinutes;
  doc["manualClockEpoch"] = manualClockEpoch;
  time_t statusEpoch = time(nullptr);
  bool statusTimeValid = statusEpoch > 1700000000;
  doc["currentTimeValid"] = statusTimeValid;
  if (statusTimeValid) {
    tm statusLocal = {};
    localtime_r(&statusEpoch, &statusLocal);
    doc["currentEpoch"] = (uint32_t)statusEpoch;
    doc["localYear"] = statusLocal.tm_year + 1900;
    doc["localMonth"] = statusLocal.tm_mon + 1;
    doc["localDay"] = statusLocal.tm_mday;
    doc["localWeekday"] = statusLocal.tm_wday;
    doc["localHour"] = statusLocal.tm_hour;
    doc["localMinute"] = statusLocal.tm_min;
  }
  doc["weatherValid"] = weatherReading.valid;
  doc["weatherLocation"] = widgetSettings.weatherLocation;
  if (weatherReading.valid) {
    doc["weatherTemperatureC"] = roundf(weatherReading.temperatureC * 10.0f) / 10.0f;
    doc["weatherCode"] = weatherReading.code;
    doc["weatherCondition"] = weatherReading.condition;
    doc["weatherRangeValid"] = weatherReading.rangeValid;
    if (weatherReading.rangeValid) {
      doc["weatherHighC"] = roundf(weatherReading.highC * 10.0f) / 10.0f;
      doc["weatherLowC"] = roundf(weatherReading.lowC * 10.0f) / 10.0f;
    }
  }
  doc["wifiScanning"] = wifiScanPending || webWifiScanRequested;
  doc["wifiConnecting"] = wifiConnectPending;
  doc["wifiStatus"] = webWifiStatusText;
  doc["brightness"] = brightness;
  doc["sleepSeconds"] = timeoutSeconds;
  doc["deepSleepMinutes"] = deepSleepMinutes;
  doc["wakeSensitivity"] = wakeSensitivity;
  doc["displayGamma"] = displayGamma;
  doc["displaySaturation"] = displaySaturation;
  doc["displayRgb666"] = displayRgb666;
  doc["displayInverted"] = displayInverted;
  doc["physicalRepeatEnabled"] = irRepeatEnabled;
  doc["irRepeatEnabled"] = irRepeatEnabled;
  doc["chromecastRepeatEnabled"] = chromecastRepeatEnabled;
  doc["physicalRepeatDelayMs"] = physicalRepeatDelayMs;
  doc["physicalRepeatRateHz"] = physicalRepeatRateHz;
  doc["buttonBacklightBrightness"] = buttonBacklightBrightness;
  doc["faceDownSleepEnabled"] = faceDownSleepEnabled;
  doc["wakeMode"] = wakeMode;
  doc["displaySleeping"] = displaySleeping;
  doc["touchDown"] = lvTouchDown;
  doc["awakeForMs"] = (uint32_t)(millis() - lastWakeMs);
  doc["currentPage"] = currentPage;
  doc["settingsView"] = (int)settingsView;
  doc["setupApActive"] = setupApActive;
  float batteryPercent = readBatteryPercent();
  if (batteryPercent >= 0.0f) doc["batteryPercent"] = roundf(batteryPercent * 10.0f) / 10.0f;
  else doc["batteryPercent"] = nullptr;
  BatteryMetrics battery = currentBatteryMetrics();
  doc["chargerConnected"] = battery.chargerConnected;
  if (battery.voltage >= 0.0f) doc["batteryVoltage"] = roundf(battery.voltage * 100.0f) / 100.0f;
  else doc["batteryVoltage"] = nullptr;
  if (!isnan(battery.ratePerHour)) doc["batteryRatePerHour"] = roundf(battery.ratePerHour * 100.0f) / 100.0f;
  else doc["batteryRatePerHour"] = nullptr;
  if (!isnan(battery.change1h)) doc["batteryChange1h"] = roundf(battery.change1h * 10.0f) / 10.0f;
  else doc["batteryChange1h"] = nullptr;
  if (!isnan(battery.change24h)) doc["batteryChange24h"] = roundf(battery.change24h * 10.0f) / 10.0f;
  else doc["batteryChange24h"] = nullptr;
  if (!isnan(battery.estimatedHours)) doc["batteryEstimatedHours"] = roundf(battery.estimatedHours * 10.0f) / 10.0f;
  else doc["batteryEstimatedHours"] = nullptr;
  doc["batterySinceFullKnown"] = battery.sinceFullKnown;
  if (battery.sinceFullKnown && !isnan(battery.sinceFullHours)) {
    doc["batterySinceFullHours"] = roundf(battery.sinceFullHours * 10.0f) / 10.0f;
  } else {
    doc["batterySinceFullHours"] = nullptr;
  }
  doc["resetReason"] = (int)esp_reset_reason();
  String body;
  serializeJson(doc, body);
  return body;
}

void handleStatusApi() {
  sendJson(200, buildStatusJson());
}
