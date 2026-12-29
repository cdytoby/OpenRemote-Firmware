// Tests for the settings files on the SD card, and for backups. Run with run.py, which explains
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
struct File : Print {
  std::string path;
  bool open = false;
  size_t size() { return card[path].size(); }
  explicit operator bool() const { return open; }
  size_t write(const uint8_t *data, size_t size) override {
    card[path].append((const char *)data, size);
    cardWrites++;
    return size;
  }
  size_t write(uint8_t data) override { return write(&data, 1); }
  void flush() {}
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
    if (mode == FILE_WRITE) card[file.path].clear();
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

// ---- What the paired TV's device needs. Nothing is loaded into the remote here.
struct Device {};
struct DeviceCommand {};
Device *findRuntimeDevice(const char *) { return nullptr; }
DeviceCommand *findRuntimeCommand(Device *, const char *) { return nullptr; }
bool configureBluetoothCommand(DeviceCommand &, const char *, const char *, uint16_t) { return true; }

// ---- What backups need besides the settings code. Files in them are plain
// text here instead of base64.
int DEVICE_COUNT, ACTIVITY_COUNT;
bool restoreNeedsRestart;
bool unreadableFile = false;
struct { uint32_t getFreePsram() { return 0; } } ESP;
enum { MALLOC_CAP_SPIRAM };
size_t heap_caps_get_largest_free_block(int) { return 0; }
int pdMS_TO_TICKS(int ms) { return ms; }
void vTaskDelay(int) {}
void setLcdBackupPhaseFraction(const char *, float, float, float) {}
void beginLcdBackupPhase(const char *, uint16_t, float, float) {}
const char *installedWebConfigVersion() { return "4"; }
String sanitizeBackupFileName(String name) { return name; }
void backupDateStrings(char *stamp, size_t, char *exported, size_t) {
  strcpy(stamp, "now");
  strcpy(exported, "now");
}
uint32_t countSdFiles(const char *) { return 0; }
void appendIrDeviceFileSummaries(JsonArray devices) {
  for (auto &file : card) {
    if (file.first.rfind("/devices/", 0)) continue;
    JsonObject device = devices.add<JsonObject>();
    device["id"] = "irf_1";
    device["fileBacked"] = true;
  }
}
bool embedSdFilesAsBase64(JsonArray target, const String &folder) {
  for (auto &file : card) {
    if (file.first.rfind(folder.text + "/", 0)) continue;
    JsonObject entry = target.add<JsonObject>();
    entry["path"] = file.first;
    entry["data"] = file.second;
  }
  return !unreadableFile;
}
size_t embeddedFilesBytes(JsonArrayConst) { return 1; }
bool restoreEmbeddedFiles(JsonArrayConst files, String &, float, float) {
  for (JsonObjectConst file : files) card[file["path"].as<std::string>()] = file["data"].as<std::string>();
  return true;
}
bool restoreNativeBackupAssets(const String &, String &) { return false; }
struct BufferedSdJsonStream {
  std::string &text;
  size_t at = 0;
  BufferedSdJsonStream(File &file) : text(card[file.path]) {}
  void reportProgress(size_t, float, float) {}
  size_t consumed() { return at; }
  int read() { return at < text.size() ? (uint8_t)text[at++] : -1; }
  size_t readBytes(char *to, size_t size) {
    size = std::min(size, text.size() - at);
    memcpy(to, text.data() + at, size);
    at += size;
    return size;
  }
};
void saveSettings() { scheduleSettingsSave(); }
using std::min;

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
  restoreNeedsRestart = false;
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

const char *SETUP = R"({"schemaVersion":1,"savedAt":"then",
  "devices":[{"id":"tv","name":"TV","commands":[{"id":"on"}]},{"id":"amp","name":"Amp"}],
  "devicePages":[
    {"deviceId":"tv","name":"TV","pageTheme":"blue","items":[{"type":"button","commandId":"on","slot":7}],
     "physicalBindings":{"red":{"type":"command","deviceId":"tv","commandId":"on"}},
     "powerTracking":{"enabled":true,"onCommandId":"on"},"smartBindingsApplied":true},
    {"deviceId":"amp","name":"Amp","items":[{"type":"widget","slot":3}]},
    {"deviceId":"irf_1","name":"Fan","items":[{"type":"button","commandId":"x","slot":2}]}],
  "activities":[{"id":"film","name":"Film"},{"id":"music","name":"Music"}],
  "macros":[{"id":"m"}],"themes":[{"id":"blue","runtimePath":"/themes/Default/blue.rgb565"}],
  "widgets":{"weather":{"a":1},"power":{"range":"week"}},"customWidgets":[{"id":"c"}],"widgetWallpapers":[{"id":"w"}],
  "pages":[{"pageType":"settings","theme":"blue"},
    {"pageType":"activities","theme":"blue","items":[{"type":"widget","widget":"weather","slot":0},
      {"type":"activity","refId":"music","slot":6},{"type":"activity","refId":"film","slot":9}]}]})";

bool sameJson(const std::string &a, const std::string &b) {
  JsonDocument first, second;
  return !deserializeJson(first, a) && !deserializeJson(second, b) &&
         first.as<JsonVariantConst>() == second.as<JsonVariantConst>();
}
void emptyRemote() {
  card.clear();
  flash.clear();
  flashHolds(1, "", "");
  batteryHistory = {};
  batteryDischargePercentTotal = batteryDischargeHoursTotal = 0;
  bleBonded = restoreNeedsRestart = false;
}
void testFullBackup() {
  emptyRemote();
  board = "AA";
  card[RUNTIME_CONFIG_PATH] = SETUP;
  card["/devices/Fan.ir"] = "fan";
  card["/icons/Custom/a.png"] = "icon";
  card["/themes/Custom/b.rgb565"] = "theme";
  card["/widgets/Wallpapers/c.png"] = "wallpaper";
  flashHolds(70, "home", "broker");
  wifiProfiles[0].password = "secret";
  haToken = "token";
  flash = {{"our_sec_1", {1}}, {"peer_sec_1", {2}}};
  batteryHistory.count = batteryHistory.next = 2;
  batteryHistory.samples[0] = {1700000000, 90};
  batteryHistory.samples[1] = {1700003600, 80};
  batteryDischargePercentTotal = 10;
  batteryDischargeHoursTotal = 20;
  start();
  // The latest pairing is only in flash yet.
  flash["peer_sec_2"] = {3};
  auto paired = flash;
  auto before = card;
  String name, error;
  check(createLcdFullBackup(name, error), "a full backup is written");
  std::string path = "/backups/" + name.text, backup = card[path];

  emptyRemote();
  start();
  card[path] = backup;
  check(restoreLcdFullBackup(name.c_str(), error, true), "and restored on an erased remote with an empty card");
  flushSettingsToCard();
  check(sameJson(card[RUNTIME_CONFIG_PATH], before[RUNTIME_CONFIG_PATH]),
        "devices, page layouts, button assignments, widgets and themes are the same");
  check(sameJson(card[SETTINGS_PATH], before[SETTINGS_PATH]) &&
        sameJson(card[CREDENTIALS_PATH], before[CREDENTIALS_PATH]) &&
        brightness == 70 && haToken == "token" && wifiProfiles[0].password == "secret",
        "so are the settings and logins");
  check(card["/devices/Fan.ir"] == "fan" && card["/icons/Custom/a.png"] == "icon" &&
        card["/themes/Custom/b.rgb565"] == "theme" && card["/widgets/Wallpapers/c.png"] == "wallpaper",
        "so are the files");
  check(batteryHistory.count == 2 && batteryHistory.samples[1].percent == 80 &&
        batteryDischargeHoursTotal == 20, "so is the battery history");
  check(restoreNeedsRestart, "the remote restarts for the pairings");
  start();
  check(flash == paired && bleBonded, "after which they are back");

  // An older backup on a remote in use.
  auto newer = flash;
  newer["peer_sec_1"] = {9};
  flash = newer;
  batteryHistory.samples[batteryHistory.next++] = {1700007200, 70};
  batteryHistory.count++;
  restoreLcdFullBackup(name.c_str(), error, true);
  flushSettingsToCard();
  check(!restoreNeedsRestart && flash == newer && batteryHistory.count == 3,
        "a pairing and battery history that exist are kept");
  start();
  check(flash == newer, "after a restart as well");

  emptyRemote();
  board = "BB";
  start();
  card[path] = backup;
  restoreLcdFullBackup(name.c_str(), error, true);
  check(!restoreNeedsRestart && batteryHistory.count == 0 && brightness == 70 && contains(BLUETOOTH_PATH, "AA"),
        "another remote gets the settings, and keeps the pairings for the first");

  unreadableFile = true;
  check(!createLcdFullBackup(name, error), "a backup that would miss a file fails");
  unreadableFile = false;
}

void testPartialBackup() {
  auto restore = [](const char *backup) {
    String error;
    emptyRemote();
    card[RUNTIME_CONFIG_PATH] = SETUP;
    start();
    card["/backups/part.json"] = backup;
    bool ok = restoreLcdFullBackup("part.json", error, true);
    JsonDocument doc;
    deserializeJson(doc, card[RUNTIME_CONFIG_PATH]);
    doc["ok"] = ok;
    return doc;
  };
  JsonDocument setup;
  deserializeJson(setup, SETUP);
  JsonDocument after = restore(R"({"category":"device","device":{"id":"fan2","name":"New",
    "pageItems":[{"type":"button","slot":4}],"physicalBindings":{"red":{}}}})");
  check(after["ok"] && after["devices"].size() == 3 && after["devicePages"].size() == 4,
        "restoring one device adds it");
  bool kept = true;
  for (JsonObjectConst page : setup["devicePages"].as<JsonArrayConst>()) {
    bool found = false;
    for (JsonObjectConst now : after["devicePages"].as<JsonArrayConst>()) found = found || now == page;
    kept = kept && found;
  }
  check(kept, "and leaves the pages of the others alone");
  check(after["pages"][1]["items"].size() == 3 && after["pages"][1]["items"][0]["type"] == "widget" &&
        after["pages"][1]["items"][1]["refId"] == "music", "and the Activities page");
  after = restore(R"({"category":"activities","items":[{"id":"game","name":"Game"},{"id":"film","name":"Movie"}]})");
  check(after["pages"][1]["items"].size() == 4 && after["pages"][1]["items"][2]["name"] == "Movie" &&
        after["pages"][1]["items"][2]["slot"] == 9 && after["pages"][1]["items"][3]["refId"] == "game",
        "restored activities are renamed in place or added");
  after = restore(R"({"category":"widgets","items":[{"kind":"power","range":"day"}]})");
  check(after["widgets"]["power"]["range"] == "day" && after["widgets"]["weather"]["a"] == 1,
        "restoring widgets keeps the ones the backup does not have");
  after = restore(R"({"category":"full-backup","runtimeConfig":{"settings":{"brightness":33}},"data":{
    "devices":[{"id":"tv","name":"TV","pageItems":[{"slot":1}]}],"activities":[{"id":"film","name":"Film"}],
    "macros":[],"themes":[]}})");
  bool restored = false;
  for (JsonObjectConst page : after["devicePages"].as<JsonArrayConst>()) {
    restored = restored || (page["deviceId"] == "tv" && page["items"][0]["slot"] == 1);
  }
  check(after["ok"] && brightness == 33 && after["devices"].size() == 1 && restored && after["pages"][1]["items"].size() == 2,
        "a full backup from an old WebConfig still works");
}

void testBluetoothDevice() {
  card.clear();
  pendingRuntimeReload = false;
  card[RUNTIME_CONFIG_PATH] = R"({"devices":[],"devicePages":[]})";
  ensureBluetoothRuntimeDevice(false);
  check(contains(RUNTIME_CONFIG_PATH, "ble_volume_up") && contains(RUNTIME_CONFIG_PATH, "Volume Down") &&
        pendingRuntimeReload, "a paired TV without a device gets one, with commands and buttons");

  // As WebConfig leaves it after removing all commands but one.
  std::string trimmed = R"({"devices":[{"id":"bt_1","name":"TV","transport":"bluetooth",
    "bluetoothProfile":"google-tv","commands":[{"id":"c1","name":"Home","hid":{"report":"consumer","usage":547}}]}],
    "devicePages":[{"deviceId":"bt_1","items":[],"physicalBindings":{},"smartBindingsApplied":true}]})";
  card[RUNTIME_CONFIG_PATH] = trimmed;
  pendingRuntimeReload = false;
  ensureBluetoothRuntimeDevice(false);
  check(card[RUNTIME_CONFIG_PATH] == trimmed && !pendingRuntimeReload,
        "removed commands, tiles and button assignments stay removed at a start or reconnect");
  ensureBluetoothRuntimeDevice(true);
  JsonDocument after;
  deserializeJson(after, card[RUNTIME_CONFIG_PATH]);
  check(after["devices"].size() == 1 && after["devices"][0]["commands"].size() == CHROMECAST_COMMAND_COUNT &&
        after["devicePages"][0]["physicalBindings"]["Menu"]["commandId"] == "c1" && pendingRuntimeReload,
        "pairing completes them");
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
  testFullBackup();
  testPartialBackup();
  testBluetoothDevice();
  testFactoryReset();
  printf("%d failed\n", failures);
  return failures ? 1 : 0;
}
