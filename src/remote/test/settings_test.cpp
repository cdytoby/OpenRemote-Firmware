// Tests for the settings files on the SD card. Run with run.py, which explains
// how the firmware's own code gets in here.
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 0
#define ARDUINOJSON_ENABLE_ARDUINO_PRINT 0
#define ARDUINOJSON_ENABLE_PROGMEM 0
#include "Arduino.h"
#include <ArduinoJson.h>

// ---- A pretend SD card: path -> content. Like the real one, rename() does not
// overwrite.
std::map<std::string, std::string> card;
int cardWrites = 0;
std::string powerCutAt;   // renaming to this path throws, as if power was lost
struct PowerCut {};
enum { FILE_READ, FILE_WRITE };
struct File {
  std::string path;
  bool open = false;
  size_t size() { return card[path].size(); }
  explicit operator bool() const { return open; }
  size_t write(const uint8_t *data, size_t size) {
    card[path].assign((const char *)data, size);
    cardWrites++;
    return size;
  }
  void close() {}
};
struct {
  bool exists(const String &path) {
    return path == "/tmp" || path == "/config" || card.count(path.text);
  }
  bool mkdir(const char *) { return true; }
  bool remove(const String &path) { return card.erase(path.text) > 0; }
  bool rename(const String &from, const String &to) {
    if (to.text == powerCutAt) throw PowerCut();
    if (!card.count(from.text) || card.count(to.text)) return false;
    card[to.text] = card[from.text];
    card.erase(from.text);
    return true;
  }
  File open(const String &path, int mode) {
    File file;
    file.path = path.text;
    file.open = mode == FILE_WRITE || card.count(path.text);
    return file;
  }
} SD;
uint8_t *readSdFileToPsramBuffer(File &file, size_t &size) {
  size = file.size();
  uint8_t *data = (uint8_t *)malloc(size + 1);
  memcpy(data, card[file.path].data(), size);
  return data;
}

// ---- Pretend flash memory for the Bluetooth records.
typedef int nvs_handle_t, esp_err_t, nvs_open_mode_t;
typedef size_t *nvs_iterator_t;
enum { ESP_OK, ESP_ERR_NVS_NOT_FOUND, NVS_READONLY, NVS_READWRITE, NVS_TYPE_BLOB, ESP_MAC_BT };
struct nvs_entry_info_t { char key[16]; };
std::map<std::string, std::vector<uint8_t>> flash;
int nvs_open(const char *, int mode, nvs_handle_t *) {
  return mode == NVS_READONLY && flash.empty() ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
void nvs_close(nvs_handle_t) {}
int nvs_commit(nvs_handle_t) { return ESP_OK; }
int nvs_erase_all(nvs_handle_t) { flash.clear(); return ESP_OK; }
int nvs_set_blob(nvs_handle_t, const char *key, const void *data, size_t size) {
  flash[key].assign((const uint8_t *)data, (const uint8_t *)data + size);
  return ESP_OK;
}
int nvs_get_blob(nvs_handle_t, const char *key, void *data, size_t *size) {
  *size = flash[key].size();
  memcpy(data, flash[key].data(), *size);
  return ESP_OK;
}
int nvs_entry_find_in_handle(nvs_handle_t, int, nvs_iterator_t *it) {
  if (flash.empty()) return ESP_ERR_NVS_NOT_FOUND;
  *it = new size_t(0);
  return ESP_OK;
}
int nvs_entry_next(nvs_iterator_t *it) {
  return ++**it < flash.size() ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}
void nvs_entry_info(nvs_iterator_t it, nvs_entry_info_t *info) {
  strcpy(info->key, std::next(flash.begin(), *it)->first.c_str());
}
void nvs_release_iterator(nvs_iterator_t it) { delete it; }
String board = "AA";
void esp_read_mac(uint8_t *, int) {}
String formatMacAddress(const uint8_t *) { return board; }

// ---- The rest of the remote, as far as the settings code touches it.
struct {
  template <class... Values> void printf(const char *, Values...) {}
  void println(const char *) {}
} Serial;
struct : ArduinoJson::Allocator {
  void *allocate(size_t size) override { return malloc(size); }
  void deallocate(void *data) override { free(data); }
  void *reallocate(void *data, size_t size) override { return realloc(data, size); }
} psramJsonAllocator;
bool psramFound() { return false; }
void *ps_malloc(size_t size) { return malloc(size); }
unsigned long millis() { return 0; }
template <class Value> Value constrain(Value value, int low, int high) {
  return value < low ? low : value > high ? high : value;
}
typedef int SemaphoreHandle_t;
const int portMAX_DELAY = 0;
bool locked = false;
int xSemaphoreCreateMutex() { return 1; }
void xSemaphoreTake(int, int) {
  if (locked) { puts("FAIL the settings files are locked twice"); exit(1); }
  locked = true;
}
void xSemaphoreGive(int) { locked = false; }

#define OPENREMOTE_VERSION_TEXT "7.1.0"
const char *RUNTIME_CONFIG_PATH = "/config/runtime.json";
const char *SETTINGS_PATH = "/config/settings.json";
const char *CREDENTIALS_PATH = "/config/credentials.json";
const char *BLUETOOTH_PATH = "/config/bluetooth.json";
const char *BATTERY_HISTORY_PATH = "/logs/battery-history.json";

bool sdReady, cardSettingsLoaded, cardPairingsLoaded, pendingRuntimeReload, settingsSaveBlocked;
bool settingsSavePending, widgetRangesSavePending, pairingsSavePending, batteryHistorySavePending;
unsigned long settingsSaveAtMs, pairingsSaveAtMs, batteryHistorySaveAtMs, runtimeReloadAfterMs;
uint32_t batteryHistorySavedEpoch;

const int MAX_WIFI_PROFILES = 8;
struct { String ssid, password; } wifiProfiles[MAX_WIFI_PROFILES];
uint8_t wifiProfileCount;
String selectedWifiSsid, homebridgeAddress, homebridgeUsername, homebridgePassword;
String mqttHost, mqttUsername, mqttPassword, mqttClientId, haBaseUrl, haToken;
uint16_t mqttPort = 1883;
int brightness;   // stands for every setting that is not a login
bool bleBonded;

#include "battery.inc"
BatteryHistoryStore batteryHistory;
float batteryDischargePercentTotal, batteryDischargeHoursTotal;
int batteryFlashWrites = 0;
void saveBatteryHistory() { batteryFlashWrites++; }
void saveBatteryDischargeModel() {}
uint32_t batteryClockEpoch() { return 1800000000; }

void scheduleSettingsSave();
void scheduleBluetoothPairingsSave(uint32_t delayMs);
void scheduleBatteryHistorySave();
void savePendingSettings();
bool saveSettingsToCard(JsonObjectConst incoming = JsonObjectConst());
bool saveWidgetRanges() { return true; }
void saveWifiProfiles() { scheduleSettingsSave(); }
void saveHomebridgeCredentials(String, String, String) { scheduleSettingsSave(); }
void saveMqttCredentials(String, int, String, String, String) { scheduleSettingsSave(); }
void saveHomeAssistantCredentials(String, String) { scheduleSettingsSave(); }
bool saveRuntimeConfigDocument(JsonDocument &doc, String &) {
  std::string text;
  serializeJson(doc, text);
  card[RUNTIME_CONFIG_PATH] = text;
  return true;
}
void describeSettings(JsonDocument &settings) { settings["brightness"] = brightness; }
void applySettingsJson(JsonVariantConst settings);
void loadRuntimeModel(JsonDocument &, JsonVariantConst settings) { applySettingsJson(settings); }

#include "firmware.inc"

void applySettingsJson(JsonVariantConst settings) {
  applyCredentials(settings);
  brightness = settings["brightness"] | brightness;
}

// ---- The tests.
int failures = 0;
void check(bool passed, const char *name) {
  printf("%s %s\n", passed ? "PASS" : "FAIL", name);
  if (!passed) failures++;
}
bool contains(const char *path, const char *text) {
  return card.count(path) && card[path].find(text) != std::string::npos;
}
// What internal flash holds when the remote starts.
void flashHolds(int level, const char *ssid, const char *host) {
  brightness = level;
  mqttHost = host;
  haToken = "";
  homebridgePassword = "";
  selectedWifiSsid = ssid;
  wifiProfileCount = ssid[0] ? 1 : 0;
  wifiProfiles[0].ssid = ssid;
}
void start() {
  sdReady = true;
  cardSettingsLoaded = cardPairingsLoaded = pendingRuntimeReload = settingsSaveBlocked = false;
  settingsSavePending = pairingsSavePending = batteryHistorySavePending = false;
  loadBluetoothPairingsFromCard();
  loadBatteryHistoryFromCard();
  loadRuntimeConfig();
  flushSettingsToCard();
}
void change(int level) {
  brightness = level;
  scheduleSettingsSave();
}

void testSettings() {
  flashHolds(10, "flash", "flash");
  card[RUNTIME_CONFIG_PATH] = R"({"devices":[1],"settings":{"brightness":55,"timeZone":"X",
    "mqttHost":"","credentials":{"mqttHost":"broker","homeAssistantToken":"token","wifiSsid":"home",
    "wifiProfiles":[{"ssid":"home","password":"secret"}]}}})";
  start();
  check(brightness == 55 && mqttHost == "broker" && haToken == "token" &&
        wifiProfiles[0].ssid == "home", "a card from 7.0 is taken over");
  check(!contains(RUNTIME_CONFIG_PATH, "settings") && contains(RUNTIME_CONFIG_PATH, "devices") &&
        contains(SETTINGS_PATH, "timeZone"), "its settings leave runtime.json, unknown ones included");
  check(contains(CREDENTIALS_PATH, "token") && !contains(SETTINGS_PATH, "token") &&
        !contains(SETTINGS_PATH, "broker"), "logins are only in credentials.json");
  int writes = cardWrites;
  start();
  check(cardWrites == writes, "the next start writes nothing");
  flashHolds(1, "", "");
  start();
  check(brightness == 55 && mqttHost == "broker" && wifiProfileCount == 1, "the card wins over erased flash");

  wifiProfileCount = 0;
  selectedWifiSsid = "";
  change(55);
  flushSettingsToCard();
  flashHolds(1, "old", "old");
  start();
  check(wifiProfileCount == 0, "a forgotten network stays forgotten");

  mqttHost = "new";
  scheduleSettingsSave();
  card[RUNTIME_CONFIG_PATH] = R"({"settings":{"brightness":60,"mqttHost":"","homeAssistantUrl":"",
    "credentials":{"homeAssistantToken":""}}})";
  loadRuntimeConfig();
  check(mqttHost == "new" && haToken == "token" && brightness == 60 && contains(CREDENTIALS_PATH, "new"),
        "a sync with empty logins erases neither saved nor waiting ones");
  card[RUNTIME_CONFIG_PATH] = R"({"settings":{"mqttHost":"synced","mqttPort":1999}})";
  loadRuntimeConfig();
  check(mqttHost == "synced" && mqttPort == 1999 && contains(CREDENTIALS_PATH, "synced"),
        "a sync changes an address");
}

void testDamage() {
  card.clear();
  flashHolds(1, "", "host");
  start();
  change(2);
  flushSettingsToCard();
  card[SETTINGS_PATH] = "{broken";
  flashHolds(9, "", "");
  start();
  check(brightness == 1, "a damaged file is replaced by the version before");
  change(3);
  powerCutAt = SETTINGS_PATH;
  try { flushSettingsToCard(); } catch (PowerCut &) {}
  powerCutAt = "";
  flashHolds(9, "", "");
  start();
  check(brightness == 1 && mqttHost == "host", "losing power while saving loses only that change");
  card.erase(RUNTIME_CONFIG_PATH);
  flashHolds(9, "", "");
  start();
  check(brightness == 1, "settings do not need runtime.json");
  card.clear();
  card[SETTINGS_PATH] = card[CREDENTIALS_PATH] = "x";
  flashHolds(9, "", "flash");
  start();
  check(brightness == 9 && card[SETTINGS_PATH] == "x" && card[CREDENTIALS_PATH] == "x",
        "unreadable files are left alone until a setting changes");
}

void testCard() {
  card.clear();
  flashHolds(44, "", "host");
  start();
  check(contains(SETTINGS_PATH, "44") && contains(CREDENTIALS_PATH, "host"),
        "an empty card gets the remote's settings");
  flashHolds(5, "", "flash");
  cardSettingsLoaded = false;
  change(5);
  flushSettingsToCard();
  check(pendingRuntimeReload && contains(SETTINGS_PATH, "44"), "a card inserted later is not overwritten");
  loadRuntimeConfig();
  check(brightness == 44, "it is read instead");
  sdReady = false;
  change(45);
  flushSettingsToCard();
  check(settingsSavePending, "a change waits while the card is busy");
  sdReady = true;
  flushSettingsToCard();
  check(contains(SETTINGS_PATH, "45"), "and is saved afterwards");

  JsonDocument seen;
  composeSettings(seen, false);
  check(seen["settings"]["brightness"] == 45 && seen["settings"]["credentials"].isNull(),
        "WebConfig sees the settings, without passwords");
  composeSettings(seen, true);
  check(seen["settings"]["credentials"]["mqttHost"] == "host", "a backup has the logins");
}

void testPairings() {
  card.clear();
  flash.clear();
  board = "AA";
  start();
  flash = {{"our_sec_1", {1, 2, 255}}, {"peer_sec_1", {0, 16}}};
  scheduleBluetoothPairingsSave(0);
  flushSettingsToCard();
  check(contains(BLUETOOTH_PATH, "0102ff"), "a pairing is copied to the card");
  auto paired = flash;
  flash.clear();
  bleBonded = false;
  start();
  check(flash == paired && bleBonded, "it comes back after flash was erased");
  board = "BB";
  flash.clear();
  bleBonded = false;
  start();
  check(flash.empty() && !bleBonded, "another remote does not get it");
  flash = {{"peer_sec_1", {7}}};
  scheduleBluetoothPairingsSave(0);
  flushSettingsToCard();
  board = "AA";
  start();
  check(flash == paired, "and does not remove it from the card");
  flash.clear();
  scheduleBluetoothPairingsSave(0);
  flushSettingsToCard();
  flash = paired;
  start();
  check(flash.empty(), "a forgotten pairing stays forgotten");
}

void testBattery() {
  auto erase = [] {
    batteryHistory = {};
    batteryDischargePercentTotal = batteryDischargeHoursTotal = 0;
  };
  card.clear();
  erase();
  start();
  scheduleBatteryHistorySave();
  flushSettingsToCard();
  check(!card.count(BATTERY_HISTORY_PATH), "an empty battery history is not saved");
  for (int i = 0; i < 60; i++) {   // more than the 49 that fit
    batteryHistory.samples[batteryHistory.next] = {1700000000u + i, 99.0f - i};
    batteryHistory.next = (batteryHistory.next + 1) % 49;
    if (batteryHistory.count < 49) batteryHistory.count++;
  }
  batteryDischargePercentTotal = 40.5f;
  batteryDischargeHoursTotal = 80.0f;
  scheduleBatteryHistorySave();
  flushSettingsToCard();
  int writes = batteryFlashWrites;
  start();
  check(batteryFlashWrites == writes, "the card's copy is not read while flash has a history");
  erase();
  board = "BB";
  start();
  check(batteryHistory.count == 0, "another remote does not get this battery's history");
  board = "AA";
  start();
  check(batteryHistory.count == 49 && batteryHistory.next == 0 &&
        batteryHistory.samples[0].epoch == 1700000011u && batteryHistory.samples[48].epoch == 1700000059u &&
        batteryHistory.samples[48].percent == 40.0f && batteryDischargePercentTotal == 40.5f &&
        batteryDischargeHoursTotal == 80.0f, "it comes back after flash was erased, oldest sample first");
  erase();
  card[BATTERY_HISTORY_PATH] = R"({"remotes":{"AA":{"dischargePercent":-5,"dischargeHours":"x",
    "samples":[[1700000000,50],[0,50],[1700000001,500],"x",[1700000002]]}}})";
  start();
  check(batteryHistory.count == 1 && batteryDischargePercentTotal == 0, "impossible values are ignored");
}

void testFactoryReset() {
  card.clear();
  settingsSaveBlocked = true;
  scheduleSettingsSave();
  scheduleBluetoothPairingsSave(0);
  scheduleBatteryHistorySave();
  flushSettingsToCard();
  check(card.empty(), "nothing is written back after a factory reset");
}

int main() {
  testSettings();
  testDamage();
  testCard();
  testPairings();
  testBattery();
  testFactoryReset();
  printf("%d failed\n", failures);
  return failures ? 1 : 0;
}
