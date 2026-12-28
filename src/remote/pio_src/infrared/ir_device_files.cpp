#include "infrared/ir_device_files.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "infrared/ir_device_index.h"
#include "infrared/ir_signal_parser.h"
#include "model/device.h"
#include "model/runtime_storage.h"
#include "storage/sd_card.h"
#include "util/display_text.h"

static uint32_t stableIrFileHash(const String &text) {
  uint32_t hash = 2166136261UL;
  for (size_t i = 0; i < text.length(); i++) {
    hash ^= (uint8_t)text[i];
    hash *= 16777619UL;
  }
  return hash;
}

String stableIrFileId(const char *prefix, const String &text) {
  char buffer[24];
  snprintf(buffer, sizeof(buffer), "%s%08lx", prefix,
           (unsigned long)stableIrFileHash(text));
  return String(buffer);
}

String normaliseIrDevicePath(const String &name) {
  if (name.startsWith("/")) return name;
  if (name.startsWith("devices/")) return String("/") + name;
  return String("/devices/") + name;
}

IrDeviceNameOverride irNameOverrides[MAX_IR_NAME_OVERRIDES];
uint8_t irNameOverrideCount = 0;

static const char *irDeviceNameOverrideFor(const String &path) {
  for (uint8_t i = 0; i < irNameOverrideCount; i++) {
    if (path == irNameOverrides[i].path) return irNameOverrides[i].name;
  }
  return nullptr;
}

bool setIrDeviceNameOverride(const String &path, const String &name) {
  for (uint8_t i = 0; i < irNameOverrideCount; i++) {
    if (path != irNameOverrides[i].path) continue;
    if (!name.length()) {
      // Clearing it puts the device back to its filename.
      for (uint8_t j = i; j + 1 < irNameOverrideCount; j++) {
        irNameOverrides[j] = irNameOverrides[j + 1];
      }
      irNameOverrideCount--;
      return true;
    }
    copyDisplayTextAscii(name.c_str(), irNameOverrides[i].name, sizeof(irNameOverrides[i].name));
    return true;
  }
  if (!name.length()) return true;
  if (irNameOverrideCount >= MAX_IR_NAME_OVERRIDES) return false;
  IrDeviceNameOverride &entry = irNameOverrides[irNameOverrideCount++];
  strlcpy(entry.path, path.c_str(), sizeof(entry.path));
  copyDisplayTextAscii(name.c_str(), entry.name, sizeof(entry.name));
  return true;
}

void loadIrDeviceNameOverrides(JsonObjectConst map) {
  irNameOverrideCount = 0;
  if (map.isNull()) return;
  for (JsonPairConst entry : map) {
    if (irNameOverrideCount >= MAX_IR_NAME_OVERRIDES) break;
    const char *name = entry.value().as<const char *>();
    if (!name || !name[0]) continue;
    IrDeviceNameOverride &row = irNameOverrides[irNameOverrideCount++];
    strlcpy(row.path, entry.key().c_str(), sizeof(row.path));
    copyDisplayTextAscii(name, row.name, sizeof(row.name));
  }
}

String irDeviceDisplayName(const String &path) {
  String name = path.substring(path.lastIndexOf('/') + 1);
  if (name.endsWith(".ir") || name.endsWith(".IR")) name.remove(name.length() - 3);
  if (name.length() > 9 && name[name.length() - 9] == '_') {
    bool hashSuffix = true;
    for (size_t i = name.length() - 8; i < name.length(); i++) {
      char c = name[i];
      if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') ||
            (c >= 'A' && c <= 'F'))) {
        hashSuffix = false;
        break;
      }
    }
    if (hashSuffix) name.remove(name.length() - 9);
  }
  name.replace('_', ' ');
  name.trim();
  return name.length() ? name : "IR Device";
}

static String irSignalDisplayName(const String &signalName) {
  String label = signalName;
  label.replace('_', ' ');
  label.trim();
  return label.length() ? label : "Command";
}

static uint32_t parseIrFileNumber(const String &text) {
  if (text.indexOf(' ') >= 0) return parseFlipperHex(text.c_str());
  return strtoul(text.c_str(), nullptr, 0);
}

static bool loadIrDeviceFileIntoRuntime(const String &rawPath) {
  if (!sdReady || DEVICE_COUNT >= MAX_RUNTIME_DEVICES) return false;
  String path = normaliseIrDevicePath(rawPath);
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  String header = file.readStringUntil('\n');
  header.trim();
  if (header != "Filetype: IR signals file") {
    file.close();
    return false;
  }

  Device &device = devices[DEVICE_COUNT];
  String deviceId = stableIrFileId("irf_", path);
  // The user's name if they set one, otherwise the filename.
  const char *renamed = irDeviceNameOverrideFor(path);
  String deviceName = renamed ? String(renamed) : irDeviceDisplayName(path);
  strlcpy(device.id, deviceId.c_str(), sizeof(device.id));
  copyDisplayTextAscii(deviceName.c_str(), device.name, sizeof(device.name));
  strlcpy(device.transport, "IR", sizeof(device.transport));

  DeviceCommand *command = nullptr;
  String signalName;
  // Tracked separately from command->kind because, unlike "parsed", a
  // "pronto" type line has nothing to record until the data: line actually
  // arrives - this just remembers which decoder that data: line should use.
  // Reset on every new name: line so one malformed/missing type: line on a
  // later command can't leak the previous command's format.
  bool commandIsPronto = false;
  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.startsWith("name:")) {
      if (device.commandCount >= MAX_DEVICE_COMMANDS) break;
      signalName = line.substring(5);
      signalName.trim();
      command = &device.commands[device.commandCount++];
      command->slot = device.commandCount - 1;
      String label = irSignalDisplayName(signalName);
      String commandId = stableIrFileId("irc_", path + "#" + signalName +
        "#" + String(device.commandCount - 1));
      strlcpy(command->label, label.c_str(), sizeof(command->label));
      strlcpy(command->id, commandId.c_str(), sizeof(command->id));
      command->showText = true;
      commandIsPronto = false;
    } else if (command && line.startsWith("type:")) {
      String type = line.substring(5);
      type.trim();
      if (type == "parsed") command->kind = DeviceCommand::PARSED;
      else if (type == "pronto") commandIsPronto = true;
    } else if (command && line.startsWith("protocol:")) {
      String protocol = line.substring(9);
      protocol.trim();
      strlcpy(command->protocol, protocol.c_str(), sizeof(command->protocol));
      if (protocol == "SIRC20") command->sonyBits = 20;
      else if (protocol == "SIRC15") command->sonyBits = 15;
      else if (protocol == "SIRC") command->sonyBits = 12;
    } else if (command && line.startsWith("address:")) {
      String value = line.substring(8);
      value.trim();
      command->address = parseIrFileNumber(value);
    } else if (command && line.startsWith("command:")) {
      String value = line.substring(8);
      value.trim();
      command->command = parseIrFileNumber(value);
    } else if (command && line.startsWith("frequency:")) {
      uint32_t frequency = (uint32_t)line.substring(10).toInt();
      command->frequencyKhz = constrain((int)(frequency / 1000U), 20, 60);
    } else if (command && line.startsWith("data:")) {
      String timings = line.substring(5);
      timings.trim();
      // loadProntoTimings() sets frequencyKhz itself (decoded from the Pronto
      // header), overriding whatever an earlier frequency: line in this file
      // set - the Pronto code's own carrier is authoritative for a Pronto
      // command, same as it would be if the file had no frequency: line at
      // all.
      bool loaded = commandIsPronto
        ? loadProntoTimings(*command, timings.c_str())
        : loadRawTimings(*command, timings.c_str());
      if (loaded) command->kind = DeviceCommand::RAW;
    }
  }
  file.close();
  if (!device.commandCount) {
    memset(&device, 0, sizeof(device));
    return false;
  }
  DEVICE_COUNT++;
  return true;
}

/*
  How many of the remote's places the .ir files may take. They are loaded first,
  and used to take every place: the devices in runtime.json (Bluetooth, learned,
  Homebridge, MQTT) were then missing on the remote, although WebConfig listed
  them.
*/
uint8_t irFileDeviceLimit(JsonArrayConst configured) {
  uint8_t reserved = 0;
  for (JsonObjectConst device : configured) {
    if (!(device["fileBacked"] | false) && reserved < MAX_RUNTIME_DEVICES) reserved++;
  }
  return MAX_RUNTIME_DEVICES - reserved;
}

void loadIrDeviceFilesIntoRuntime(uint8_t limit) {
  uint8_t loaded = 0;
  if (SD.exists(DEVICE_INDEX_PATH)) {
    File index = SD.open(DEVICE_INDEX_PATH, FILE_READ);
    while (index && index.available()) {
      String path = index.readStringUntil('\n');
      path.trim();
      if (path.length() && DEVICE_COUNT >= limit) devicesNotLoaded++;
      else if (path.length() && loadIrDeviceFileIntoRuntime(path)) loaded++;
    }
    if (index) index.close();
  }
  if (loaded || devicesNotLoaded) return;

  File root = SD.open("/devices");
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return;
  }
  File entry = root.openNextFile();
  while (entry) {
    String name = entry.name();
    bool isFile = !entry.isDirectory();
    entry.close();
    String lower = name;
    lower.toLowerCase();
    if (isFile && lower.endsWith(".ir")) {
      if (DEVICE_COUNT >= limit) devicesNotLoaded++;
      else loadIrDeviceFileIntoRuntime(name);
    }
    entry = root.openNextFile();
  }
  root.close();
}

static bool jsonDeviceArrayHasId(JsonArray array, const String &id) {
  for (JsonObjectConst device : array) {
    if (String(device["id"] | "") == id) return true;
  }
  return false;
}

static bool appendIrDeviceFileSummary(JsonArray target, const String &rawPath) {
  String path = normaliseIrDevicePath(rawPath);
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  String header = file.readStringUntil('\n');
  header.trim();
  if (header != "Filetype: IR signals file") {
    file.close();
    return false;
  }

  String deviceId = stableIrFileId("irf_", path);
  if (jsonDeviceArrayHasId(target, deviceId)) {
    file.close();
    return false;
  }
  JsonObject device = target.add<JsonObject>();
  device["id"] = deviceId;
  const char *summaryName = irDeviceNameOverrideFor(path);
  device["name"] = summaryName ? summaryName : irDeviceDisplayName(path).c_str();
  device["source"] = "OpenRemote Studio";
  device["transport"] = "ir";
  device["type"] = "IRDB device";
  device["protocol"] = "IR";
  device["fileBacked"] = true;
  device["filePath"] = path;
  JsonArray commands = device["commands"].to<JsonArray>();
  JsonObject command;
  String signalName;
  uint8_t commandIndex = 0;
  while (file.available() && commandIndex < MAX_DEVICE_COMMANDS) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.startsWith("name:")) {
      signalName = line.substring(5);
      signalName.trim();
      command = commands.add<JsonObject>();
      command["id"] = stableIrFileId("irc_", path + "#" + signalName +
        "#" + String(commandIndex));
      command["name"] = irSignalDisplayName(signalName);
      commandIndex++;
    } else if (!command.isNull() && line.startsWith("protocol:")) {
      String protocol = line.substring(9);
      protocol.trim();
      command["protocol"] = protocol;
      if (String(device["protocol"] | "IR") == "IR") device["protocol"] = protocol;
    } else if (!command.isNull() && line.startsWith("type:")) {
      String type = line.substring(5);
      type.trim();
      if (type == "raw") {
        command["protocol"] = "Raw IR";
        if (String(device["protocol"] | "IR") == "IR") device["protocol"] = "Raw IR";
      } else if (type == "pronto") {
        command["protocol"] = "Pronto Hex";
        if (String(device["protocol"] | "IR") == "IR") device["protocol"] = "Pronto Hex";
      }
    }
  }
  file.close();
  return commandIndex > 0;
}

void appendIrDeviceFileSummaries(JsonArray target) {
  uint8_t appended = 0;
  if (SD.exists(DEVICE_INDEX_PATH)) {
    File index = SD.open(DEVICE_INDEX_PATH, FILE_READ);
    while (index && index.available()) {
      String path = index.readStringUntil('\n');
      path.trim();
      if (path.length() && appendIrDeviceFileSummary(target, path)) appended++;
    }
    if (index) index.close();
  }
  if (appended) return;

  File root = SD.open("/devices");
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return;
  }
  File entry = root.openNextFile();
  while (entry) {
    String name = entry.name();
    bool isFile = !entry.isDirectory();
    entry.close();
    String lower = name;
    lower.toLowerCase();
    if (isFile && lower.endsWith(".ir")) appendIrDeviceFileSummary(target, name);
    entry = root.openNextFile();
  }
  root.close();
}
