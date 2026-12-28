#include "backup/remote_records.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "backup/backup_job.h"
#include "bluetooth/bluetooth_records.h"
#include "power/battery_history.h"
#include "power/battery_statistics.h"
#include "settings/config_file.h"
#include "storage/psram_json_allocator.h"

/*
  Pairings and battery history in a full backup, for every remote the card
  knows, as they are in their files.

  Unlike the rest of a backup they are not put over what is there. A pairing
  is renewed with the TV each time, so an older one would break the connection
  that works now, and a longer battery history is worth more than a shorter
  one. They come back where they are missing: after flash and card were erased.
*/
void addRemoteRecordsToBackup(JsonDocument &backup) {
  saveBluetoothPairingsToCard();
  saveBatteryHistoryToCard();
  JsonDocument doc(&psramJsonAllocator);
  loadConfigFile(BLUETOOTH_PATH, doc);
  backup["bluetoothPairings"].set(doc["remotes"]);
  loadConfigFile(BATTERY_HISTORY_PATH, doc);
  backup["batteryHistory"].set(doc["remotes"]);
}

static bool hasBluetoothPairing(JsonObjectConst records) {
  for (JsonPairConst entry : records) {
    if (strncmp(entry.key().c_str(), "peer_sec", 8) == 0) return true;
  }
  return false;
}

bool restoreRemoteRecords(JsonDocument &backup, String &error) {
  String board = remoteBoardId();
  JsonDocument doc(&psramJsonAllocator);
  bool changed = false, own = false;

  saveBluetoothPairingsToCard();
  loadConfigFile(BLUETOOTH_PATH, doc);
  for (JsonPairConst entry : backup["bluetoothPairings"].as<JsonObjectConst>()) {
    if (!hasBluetoothPairing(entry.value().as<JsonObjectConst>()) ||
        hasBluetoothPairing(doc["remotes"][entry.key()].as<JsonObjectConst>())) continue;
    doc["remotes"][entry.key()].set(entry.value());
    changed = true;
    own = own || strcmp(entry.key().c_str(), board.c_str()) == 0;
  }
  if (changed && !saveConfigFile(BLUETOOTH_PATH, doc)) {
    error = "Could not save the Bluetooth pairings on the SD card";
    return false;
  }
  if (own) {
    // Read at the next start, before Bluetooth is running. Until then the ones
    // in flash must not be written over them.
    cardPairingsLoaded = false;
    restoreNeedsRestart = true;
  }

  changed = own = false;
  saveBatteryHistoryToCard();
  loadConfigFile(BATTERY_HISTORY_PATH, doc);
  for (JsonPairConst entry : backup["batteryHistory"].as<JsonObjectConst>()) {
    if (entry.value()["samples"].size() <= doc["remotes"][entry.key()]["samples"].size()) continue;
    doc["remotes"][entry.key()].set(entry.value());
    changed = true;
    own = own || strcmp(entry.key().c_str(), board.c_str()) == 0;
  }
  if (changed && !saveConfigFile(BATTERY_HISTORY_PATH, doc)) {
    error = "Could not save the battery history on the SD card";
    return false;
  }
  if (own) {
    batteryHistory.count = batteryHistory.next = 0;
    batteryDischargePercentTotal = batteryDischargeHoursTotal = 0.0f;
    loadBatteryHistoryFromCard();
  }
  return true;
}
