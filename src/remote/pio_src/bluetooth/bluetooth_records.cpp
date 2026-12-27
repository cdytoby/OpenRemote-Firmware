#include "bluetooth/bluetooth_records.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <nvs.h>
#include <esp_mac.h>

#include "bluetooth/bluetooth_pairing.h"
#include "network/network_stack.h"
#include "settings/config_file.h"
#include "settings/settings_scheduler.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"

bool cardPairingsLoaded = false;

/*
  Bluetooth pairings.

  NimBLE keeps them in internal flash, in the NVS namespace "nimble_bond", and
  has no other storage to offer. So the records are copied to the card after
  they change, and put back before Bluetooth starts if the card has others,
  such as after a complete installation of the firmware.

  A pairing belongs to the Bluetooth address of one board. The file therefore
  keeps them per board, and a card moved to another remote neither offers it
  pairings that cannot work nor loses the ones of the first.
*/
static const char *BLUETOOTH_BOND_NAMESPACE = "nimble_bond";

String remoteBoardId() {
  uint8_t mac[6] = {};
  esp_read_mac(mac, ESP_MAC_BT);
  return formatMacAddress(mac);
}

static bool readBluetoothRecords(JsonObject records) {
  nvs_handle_t handle;
  esp_err_t error = nvs_open(BLUETOOTH_BOND_NAMESPACE, NVS_READONLY, &handle);
  if (error == ESP_ERR_NVS_NOT_FOUND) return true;   // never paired
  if (error != ESP_OK) return false;
  bool ok = true;
  nvs_iterator_t iterator = nullptr;
  error = nvs_entry_find_in_handle(handle, NVS_TYPE_BLOB, &iterator);
  while (error == ESP_OK) {
    nvs_entry_info_t info;
    nvs_entry_info(iterator, &info);
    uint8_t blob[256];
    size_t length = sizeof(blob);
    if (nvs_get_blob(handle, info.key, blob, &length) == ESP_OK) {
      String hex;
      hex.reserve(length * 2);
      for (size_t i = 0; i < length; i++) {
        char digits[3];
        snprintf(digits, sizeof(digits), "%02x", blob[i]);
        hex += digits;
      }
      records[String(info.key)] = hex;
    } else {
      ok = false;
    }
    error = nvs_entry_next(&iterator);
  }
  nvs_release_iterator(iterator);
  nvs_close(handle);
  return ok && error == ESP_ERR_NVS_NOT_FOUND;
}

static bool sameBluetoothRecords(JsonObjectConst a, JsonObjectConst b) {
  if (a.size() != b.size()) return false;
  for (JsonPairConst entry : a) {
    if (strcmp(entry.value() | "", b[entry.key()] | "") != 0) return false;
  }
  return true;
}

bool writeBluetoothRecords(JsonObjectConst records) {
  nvs_handle_t handle;
  if (nvs_open(BLUETOOTH_BOND_NAMESPACE, NVS_READWRITE, &handle) != ESP_OK) return false;
  bool ok = nvs_erase_all(handle) == ESP_OK;
  for (JsonPairConst entry : records) {
    const char *hex = entry.value() | "";
    uint8_t blob[256];
    size_t length = strlen(hex) / 2;
    if (!length || length > sizeof(blob)) continue;
    for (size_t i = 0; i < length; i++) {
      char digits[3] = {hex[i * 2], hex[i * 2 + 1], '\0'};
      blob[i] = (uint8_t)strtoul(digits, nullptr, 16);
    }
    ok = nvs_set_blob(handle, entry.key().c_str(), blob, length) == ESP_OK && ok;
  }
  ok = nvs_commit(handle) == ESP_OK && ok;
  nvs_close(handle);
  return ok;
}

// At the start only, before Bluetooth is running.
void loadBluetoothPairingsFromCard() {
  if (!sdReady) return;
  cardPairingsLoaded = true;
  JsonDocument doc(&psramJsonAllocator);
  loadConfigFile(BLUETOOTH_PATH, doc);
  JsonObjectConst saved = doc["remotes"][remoteBoardId()].as<JsonObjectConst>();
  if (saved.isNull()) {
    scheduleBluetoothPairingsSave(5000);
    return;
  }
  JsonDocument current(&psramJsonAllocator);
  if (readBluetoothRecords(current.to<JsonObject>()) &&
      sameBluetoothRecords(saved, current.as<JsonObjectConst>())) return;
  bool ok = writeBluetoothRecords(saved);
  bleBonded = false;
  for (JsonPairConst entry : saved) {
    if (strncmp(entry.key().c_str(), "peer_sec", 8) == 0) bleBonded = true;
  }
  Serial.printf("BLE HID: pairings read from the SD card (%u records, %s)\n",
                (unsigned)saved.size(), ok ? "ok" : "failed");
}

bool saveBluetoothPairingsToCard() {
  if (settingsSaveBlocked) return true;
  if (!sdReady) return false;
  if (!cardPairingsLoaded) return true;   // card inserted later: it is read at the next start
  JsonDocument current(&psramJsonAllocator);
  if (!readBluetoothRecords(current.to<JsonObject>())) return false;
  JsonDocument doc(&psramJsonAllocator);
  loadConfigFile(BLUETOOTH_PATH, doc);
  String board = remoteBoardId();
  JsonObjectConst saved = doc["remotes"][board].as<JsonObjectConst>();
  if (!saved.isNull() && sameBluetoothRecords(saved, current.as<JsonObjectConst>())) return true;
  doc["remotes"][board].set(current);
  if (!saveConfigFile(BLUETOOTH_PATH, doc)) return false;
  // Look again: after pairing, a TV subscribes to the buttons one by one, and
  // those records arrive over many seconds.
  scheduleBluetoothPairingsSave(30000);
  return true;
}
