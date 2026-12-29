#include "bluetooth/chromecast.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "model/device.h"
#include "model/device_lookup.h"
#include "model/runtime_config.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"
#include "storage/sd_files.h"

static const BluetoothPresetCommand CHROMECAST_COMMANDS[] = {
  {"ble_home", "Home", "consumer", 0x0223, "/icons/Default/home.png", true},
  {"ble_back", "Back", "consumer", 0x0224, "/icons/Default/back.png", true},
  {"ble_up", "Up", "consumer", 0x0042, "/icons/Default/up.png", true},
  {"ble_down", "Down", "consumer", 0x0043, "/icons/Default/down.png", true},
  {"ble_left", "Left", "consumer", 0x0044, "/icons/Default/left.png", true},
  {"ble_right", "Right", "consumer", 0x0045, "/icons/Default/right.png", true},
  {"ble_ok", "OK", "consumer", 0x0041, "/icons/Default/ok_select.png", true},
  {"ble_play_pause", "Play / Pause", "consumer", 0x00CD, "/icons/Default/play.png", true},
  {"ble_stop", "Stop", "consumer", 0x00B7, "/icons/Default/stop.png", true},
  {"ble_rewind", "Rewind", "consumer", 0x00B4, "/icons/Default/rewind.png", true},
  {"ble_fast_forward", "Fast Forward", "consumer", 0x00B3, "/icons/Default/fast_forward.png", true},
  {"ble_previous", "Previous", "consumer", 0x00B6, "/icons/Default/skip_previous.png", true},
  {"ble_next", "Next", "consumer", 0x00B5, "/icons/Default/skip_next.png", true},
  {"ble_volume_up", "Volume Up", "consumer", 0x00E9, "/icons/Default/volume_up.png", true},
  {"ble_volume_down", "Volume Down", "consumer", 0x00EA, "/icons/Default/volume_down.png", true},
  {"ble_mute", "Mute", "consumer", 0x00E2, "/icons/Default/mute.png", true},
  {"ble_power", "Power", "consumer", 0x0030, "/icons/Default/power.png", true},
  {"ble_key_0", "Keyboard 0", "keyboard", 0x0027, "/icons/Default/number_0.png", true},
  {"ble_key_1", "Keyboard 1", "keyboard", 0x001E, "/icons/Default/number_1.png", true},
  {"ble_key_2", "Keyboard 2", "keyboard", 0x001F, "/icons/Default/number_2.png", true},
  {"ble_key_3", "Keyboard 3", "keyboard", 0x0020, "/icons/Default/number_3.png", true},
  {"ble_key_4", "Keyboard 4", "keyboard", 0x0021, "/icons/Default/number_4.png", true},
  {"ble_key_5", "Keyboard 5", "keyboard", 0x0022, "/icons/Default/number_5.png", true},
  {"ble_key_6", "Keyboard 6", "keyboard", 0x0023, "/icons/Default/number_6.png", true},
  {"ble_key_7", "Keyboard 7", "keyboard", 0x0024, "/icons/Default/number_7.png", true},
  {"ble_key_8", "Keyboard 8", "keyboard", 0x0025, "/icons/Default/number_8.png", true},
  {"ble_key_9", "Keyboard 9", "keyboard", 0x0026, "/icons/Default/number_9.png", true},
  {"ble_voice_search", "Voice Search", "consumer", 0x0221,
   "/icons/Default/microphone_voice.png", true},
  // Keyboard letters, HID usage 0x04-0x1D, sent with no modifier - the same
  // plain key a keyboard sends unshifted, so Android types a lowercase
  // letter. Assignable to a tile or a physical button; never auto-placed.
  {"ble_key_a", "Keyboard a", "keyboard", 0x0004, "", false},
  {"ble_key_b", "Keyboard b", "keyboard", 0x0005, "", false},
  {"ble_key_c", "Keyboard c", "keyboard", 0x0006, "", false},
  {"ble_key_d", "Keyboard d", "keyboard", 0x0007, "", false},
  {"ble_key_e", "Keyboard e", "keyboard", 0x0008, "", false},
  {"ble_key_f", "Keyboard f", "keyboard", 0x0009, "", false},
  {"ble_key_g", "Keyboard g", "keyboard", 0x000A, "", false},
  {"ble_key_h", "Keyboard h", "keyboard", 0x000B, "", false},
  {"ble_key_i", "Keyboard i", "keyboard", 0x000C, "", false},
  {"ble_key_j", "Keyboard j", "keyboard", 0x000D, "", false},
  {"ble_key_k", "Keyboard k", "keyboard", 0x000E, "", false},
  {"ble_key_l", "Keyboard l", "keyboard", 0x000F, "", false},
  {"ble_key_m", "Keyboard m", "keyboard", 0x0010, "", false},
  {"ble_key_n", "Keyboard n", "keyboard", 0x0011, "", false},
  {"ble_key_o", "Keyboard o", "keyboard", 0x0012, "", false},
  {"ble_key_p", "Keyboard p", "keyboard", 0x0013, "", false},
  {"ble_key_q", "Keyboard q", "keyboard", 0x0014, "", false},
  {"ble_key_r", "Keyboard r", "keyboard", 0x0015, "", false},
  {"ble_key_s", "Keyboard s", "keyboard", 0x0016, "", false},
  {"ble_key_t", "Keyboard t", "keyboard", 0x0017, "", false},
  {"ble_key_u", "Keyboard u", "keyboard", 0x0018, "", false},
  {"ble_key_v", "Keyboard v", "keyboard", 0x0019, "", false},
  {"ble_key_w", "Keyboard w", "keyboard", 0x001A, "", false},
  {"ble_key_x", "Keyboard x", "keyboard", 0x001B, "", false},
  {"ble_key_y", "Keyboard y", "keyboard", 0x001C, "", false},
  {"ble_key_z", "Keyboard z", "keyboard", 0x001D, "", false}
};
static const uint8_t CHROMECAST_COMMAND_COUNT =
  sizeof(CHROMECAST_COMMANDS) / sizeof(CHROMECAST_COMMANDS[0]);

bool configureBluetoothCommand(DeviceCommand &command, const char *label,
                               const char *reportName, uint16_t usage) {
  if (reportName && usage) {
    command.hidReport = strcmp(reportName, "keyboard") == 0 ? 1 : 2;
    command.hidUsage = usage;
    command.kind = DeviceCommand::BLE_HID;
    return true;
  }

  String key = label ? label : "";
  key.toLowerCase();
  key.replace("_", " ");
  key.trim();
  command.hidReport = 1;
  if (key == "home") command.hidUsage = 0x4A;
  else if (key == "back" || key == "menu / back" || key == "menu back") command.hidUsage = 0x29;
  else if (key == "up") command.hidUsage = 0x52;
  else if (key == "down") command.hidUsage = 0x51;
  else if (key == "left") command.hidUsage = 0x50;
  else if (key == "right") command.hidUsage = 0x4F;
  else if (key == "ok" || key == "select" || key == "enter") command.hidUsage = 0x28;
  else {
    command.hidReport = 2;
    if (key == "play / pause" || key == "play pause") command.hidUsage = 0x00CD;
    else if (key == "stop") command.hidUsage = 0x00B7;
    else if (key == "rewind") command.hidUsage = 0x00B4;
    else if (key == "fast forward") command.hidUsage = 0x00B3;
    else if (key == "previous" || key == "skip back") command.hidUsage = 0x00B6;
    else if (key == "next" || key == "skip forward") command.hidUsage = 0x00B5;
    else if (key == "volume up" || key == "vol up" || key == "vol_up") command.hidUsage = 0x00E9;
    else if (key == "volume down" || key == "vol down" || key == "vol_dn") command.hidUsage = 0x00EA;
    else if (key == "mute") command.hidUsage = 0x00E2;
    else if (key == "power") command.hidUsage = 0x0030;
    else if (key == "voice search" || key == "assistant" || key == "microphone") command.hidUsage = 0x0221;
  }
  if (!command.hidUsage) return false;
  command.kind = DeviceCommand::BLE_HID;
  return true;
}

const BluetoothPresetCommand *findChromecastPresetCommand(const char *id,
                                                           const char *label) {
  for (uint8_t i = 0; i < CHROMECAST_COMMAND_COUNT; i++) {
    const BluetoothPresetCommand &preset = CHROMECAST_COMMANDS[i];
    if ((id && id[0] && strcmp(id, preset.id) == 0) ||
        (label && label[0] && String(label).equalsIgnoreCase(preset.name))) {
      return &preset;
    }
  }
  return nullptr;
}

// The device's page, with the tiles and button assignments it does not have yet.
static bool addDefaultPage(JsonDocument &doc, JsonObject bluetoothDevice,
                           const char *deviceId, const String *commandIds) {
  bool changed = false;
  JsonArray pageList = doc["devicePages"].as<JsonArray>();
  if (pageList.isNull()) pageList = doc["devicePages"].to<JsonArray>();
  JsonObject devicePage;
  for (JsonObject candidate : pageList) {
    if (strcmp(candidate["deviceId"] | "", deviceId) == 0) {
      devicePage = candidate;
      break;
    }
  }
  if (devicePage.isNull()) {
    devicePage = pageList.add<JsonObject>();
    devicePage["deviceId"] = deviceId;
    devicePage["name"] = bluetoothDevice["name"] | "Chromecast";
    devicePage["pageTheme"] = "simple";
    devicePage["themePath"] = "";
    changed = true;
  }
  if (!(devicePage["smartBindingsApplied"] | false)) {
    devicePage["smartBindingsApplied"] = true;
    changed = true;
  }

  JsonArray itemList = devicePage["items"].as<JsonArray>();
  if (itemList.isNull()) itemList = devicePage["items"].to<JsonArray>();
  for (uint8_t i = 0; i < CHROMECAST_COMMAND_COUNT; i++) {
    if (!CHROMECAST_COMMANDS[i].defaultTile) continue;
    bool found = false;
    for (JsonObjectConst item : itemList) {
      if (strcmp(item["commandId"] | "", commandIds[i].c_str()) == 0) {
        found = true;
        break;
      }
    }
    if (found) continue;
    const BluetoothPresetCommand &definition = CHROMECAST_COMMANDS[i];
    JsonObject item = itemList.add<JsonObject>();
    item["id"] = String("device_item_") + deviceId + "_" + commandIds[i];
    item["type"] = "button";
    item["name"] = definition.name;
    item["deviceId"] = deviceId;
    item["commandId"] = commandIds[i];
    item["refId"] = String(deviceId) + "::" + commandIds[i];
    item["iconSrc"] = definition.iconPath;
    item["iconName"] = definition.name;
    item["showText"] = true;
    item["repeat"] = false;
    item["boxMode"] = "global";
    item["slot"] = i;
    changed = true;
  }

  struct BluetoothBindingDefault {
    const char *button;
    uint8_t commandIndex;
    bool repeat;
  };
  static const BluetoothBindingDefault bindingDefaults[] = {
    {"Menu", 0, false}, {"Back", 1, false},
    {"D-pad Up", 2, true}, {"D-pad Down", 3, true},
    {"D-pad Left", 4, true}, {"D-pad Right", 5, true},
    {"OK", 6, false}, {"Play", 7, false}, {"Stop", 8, false},
    {"Rewind", 9, true}, {"Forward", 10, true},
    {"Volume Up", 13, true}, {"Volume Down", 14, true}, {"Mute", 15, false}
  };
  JsonObject bindings = devicePage["physicalBindings"].as<JsonObject>();
  if (bindings.isNull()) bindings = devicePage["physicalBindings"].to<JsonObject>();
  for (const BluetoothBindingDefault &mapping : bindingDefaults) {
    if (bindings.containsKey(mapping.button)) continue;
    const BluetoothPresetCommand &definition = CHROMECAST_COMMANDS[mapping.commandIndex];
    JsonObject binding = bindings[mapping.button].to<JsonObject>();
    binding["type"] = "command";
    binding["deviceId"] = deviceId;
    binding["commandId"] = commandIds[mapping.commandIndex];
    binding["label"] = String((const char *)(bluetoothDevice["name"] | "Chromecast")) +
      " - " + definition.name;
    binding["repeat"] = mapping.repeat;
    changed = true;
  }
  return changed;
}

bool ensureBluetoothRuntimeDevice(bool addMissing) {
  if (!sdReady || !SD.exists(RUNTIME_CONFIG_PATH)) return false;
  File file = SD.open(RUNTIME_CONFIG_PATH, FILE_READ);
  if (!file) return false;
  size_t rawSize = 0;
  uint8_t *raw = readSdFileToPsramBuffer(file, rawSize);
  file.close();
  if (!raw) return false;
  JsonDocument doc(&psramJsonAllocator);
  DeserializationError parseError = deserializeJson(doc, raw, rawSize);
  free(raw);
  if (parseError) return false;

  bool changed = false;
  // A new device, command, tile or button assignment, which needs a reload.
  bool added = false;
  JsonArray deviceList = doc["devices"].as<JsonArray>();
  if (deviceList.isNull()) deviceList = doc["devices"].to<JsonArray>();
  JsonObject bluetoothDevice;
  for (JsonObject candidate : deviceList) {
    String transport = candidate["transport"] | "";
    String protocol = candidate["protocol"] | "";
    transport.toLowerCase();
    protocol.toLowerCase();
    if (strcmp(candidate["id"] | "", "ble_chromecast") == 0 ||
        transport == "bluetooth" || protocol.indexOf("ble hid") >= 0) {
      bluetoothDevice = candidate;
      break;
    }
  }
  if (bluetoothDevice.isNull()) {
    bluetoothDevice = deviceList.add<JsonObject>();
    bluetoothDevice["id"] = "ble_chromecast";
    bluetoothDevice["name"] = "Chromecast";
    bluetoothDevice["source"] = "Bluetooth";
    bluetoothDevice["transport"] = "bluetooth";
    bluetoothDevice["type"] = "Streamer";
    bluetoothDevice["protocol"] = "BLE HID";
    bluetoothDevice["bluetoothProfile"] = "google-tv";
    JsonObject powerTracking = bluetoothDevice["powerTracking"].to<JsonObject>();
    powerTracking["enabled"] = false;
    powerTracking["onCommandId"] = "";
    powerTracking["offCommandId"] = "";
    addMissing = true;
    added = true;
  }
  if (strcmp(bluetoothDevice["bluetoothProfile"] | "", "google-tv") != 0) {
    bluetoothDevice["bluetoothProfile"] = "google-tv";
    changed = true;
  }

  const char *deviceId = bluetoothDevice["id"] | "ble_chromecast";
  JsonArray commandList = bluetoothDevice["commands"].as<JsonArray>();
  if (commandList.isNull()) commandList = bluetoothDevice["commands"].to<JsonArray>();
  String commandIds[CHROMECAST_COMMAND_COUNT];
  for (uint8_t i = 0; i < CHROMECAST_COMMAND_COUNT; i++) {
    const BluetoothPresetCommand &definition = CHROMECAST_COMMANDS[i];
    JsonObject command;
    for (JsonObject candidate : commandList) {
      if (strcmp(candidate["id"] | "", definition.id) == 0 ||
          String((const char *)(candidate["name"] | "")).equalsIgnoreCase(definition.name)) {
        command = candidate;
        break;
      }
    }
    if (command.isNull()) {
      if (!addMissing) continue;
      command = commandList.add<JsonObject>();
      command["id"] = definition.id;
      command["name"] = definition.name;
      command["repeat"] = false;
      added = true;
    }
    JsonObject hid = command["hid"].as<JsonObject>();
    if (hid.isNull()) hid = command["hid"].to<JsonObject>();
    const char *savedReport = hid["report"] | "";
    uint16_t savedUsage = (uint16_t)(hid["usage"] | 0);
    if (strcmp(savedReport, definition.report) != 0 ||
        savedUsage != definition.usage) {
      hid["report"] = definition.report;
      hid["usage"] = definition.usage;
      changed = true;
    }
    commandIds[i] = command["id"] | definition.id;
  }

  if (addMissing && addDefaultPage(doc, bluetoothDevice, deviceId, commandIds)) added = true;

  if (!changed && !added) return true;
  String error;
  if (!saveRuntimeConfigDocument(doc, error)) {
    Serial.printf("BLE HID runtime save failed: %s\n", error.c_str());
    return false;
  }

  // BLE and the visible LVGL page can hold pointers into the runtime arrays.
  // Rebuilding the complete model here invalidates those pointers and caused
  // an immediate watchdog/reset after pairing. Patch matching commands in
  // place; the saved JSON receives the same mappings for future boots.
  Device *runtimeDevice = findRuntimeDevice(deviceId);
  if (runtimeDevice) {
    for (uint8_t i = 0; i < CHROMECAST_COMMAND_COUNT; i++) {
      if (!commandIds[i].length()) continue;
      DeviceCommand *runtimeCommand =
        findRuntimeCommand(runtimeDevice, commandIds[i].c_str());
      if (!runtimeCommand) continue;
      const BluetoothPresetCommand &definition = CHROMECAST_COMMANDS[i];
      configureBluetoothCommand(*runtimeCommand, definition.name,
                                definition.report, definition.usage);
    }
  }
  if (runtimeDevice && !added) {
    Serial.println("BLE HID: Chromecast commands migrated without runtime reload");
    return true;
  }
  // What was added cannot be patched in, and without it the TV was paired but
  // had no buttons until the next restart. loop()
  // reloads where that is safe, as after a WebConfig sync, once the pairing
  // messages are over.
  pendingRuntimeReload = true;
  runtimeReloadAfterMs = millis() + 2500UL;
  Serial.println("BLE HID: TV added to the configuration, reloading it");
  return true;
}
