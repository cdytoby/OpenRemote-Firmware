#include "model/device_loader.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "bluetooth/chromecast.h"
#include "infrared/ir_signal_parser.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "model/runtime_storage.h"
#include "util/display_text.h"

static bool isAndroidTv(JsonObjectConst source) {
  String bluetoothProfile = source["bluetoothProfile"] | "";
  String sourceName = source["name"] | "";
  bluetoothProfile.toLowerCase();
  sourceName.toLowerCase();
  return strcmp(source["id"] | "", "ble_chromecast") == 0 ||
    bluetoothProfile.indexOf("google-tv") >= 0 ||
    bluetoothProfile.indexOf("android-tv") >= 0 ||
    bluetoothProfile.indexOf("chromecast") >= 0 ||
    sourceName.indexOf("chromecast") >= 0 || sourceName.indexOf("google tv") >= 0;
}

static void loadInfraredCommand(DeviceCommand &runtimeCommand, JsonObjectConst ir) {
  const char *type = ir["type"] | "";
  if (strcmp(type, "raw") == 0) {
    uint32_t frequency = ir["frequency"] | 38000;
    runtimeCommand.frequencyKhz = constrain((int)(frequency / 1000U), 20, 60);
    if (loadRawTimings(runtimeCommand, ir["data"] | "")) {
      runtimeCommand.kind = DeviceCommand::RAW;
    }
  } else if (strcmp(type, "parsed") == 0) {
    strlcpy(runtimeCommand.protocol, ir["protocol"] | "",
            sizeof(runtimeCommand.protocol));
    const char *addressText = ir["address"] | "";
    const char *commandText = ir["command"] | "";
    runtimeCommand.address = addressText[0]
      ? parseFlipperHex(addressText)
      : (uint32_t)(ir["addressValue"] | 0U);
    runtimeCommand.command = commandText[0]
      ? parseFlipperHex(commandText)
      : (uint32_t)(ir["commandValue"] | 0U);
    runtimeCommand.sonyBits = ir["bits"] | 0;
    runtimeCommand.kind = DeviceCommand::PARSED;
  } else if (strcmp(type, "pronto") == 0) {
    // WebConfig writes the pasted Pronto Hex text through unchanged as
    // ir.data - the decode (carrier frequency + burst-pair timings) all
    // happens in loadProntoTimings() below, not in WebConfig's JS. This
    // is the one place every entry point converges - the same function
    // is also called from loadIrDeviceFileIntoRuntime() for a Pronto
    // line inside a .ir file copied over by Studio - so neither WebConfig
    // nor Studio needs its own copy of this decode logic.
    if (loadProntoTimings(runtimeCommand, ir["data"] | "")) {
      runtimeCommand.kind = DeviceCommand::RAW;
    }
  }
}

static void loadHomebridgeCommand(DeviceCommand &runtimeCommand, JsonObjectConst homebridge) {
  strlcpy(runtimeCommand.homebridgeAccessoryId,
          homebridge["accessoryId"] | "",
          sizeof(runtimeCommand.homebridgeAccessoryId));
  strlcpy(runtimeCommand.homebridgeCharacteristic,
          homebridge["characteristicType"] | "",
          sizeof(runtimeCommand.homebridgeCharacteristic));
  const char *operation = homebridge["operation"] | "set";
  runtimeCommand.homebridgeOperation = strcmp(operation, "toggle") == 0 ? 1 :
    (strcmp(operation, "relative") == 0 ? 2 : 0);
  runtimeCommand.homebridgeStep = homebridge["step"] | 0.0f;
  runtimeCommand.homebridgeMin = homebridge["min"] | 0.0f;
  runtimeCommand.homebridgeMax = homebridge["max"] | 100.0f;
  JsonVariantConst value = homebridge["value"];
  if (value.is<bool>()) {
    runtimeCommand.homebridgeValueType = 1;
    runtimeCommand.homebridgeValue = value.as<bool>() ? 1.0f : 0.0f;
  } else if (value.is<const char *>()) {
    runtimeCommand.homebridgeValueType = 3;
    strlcpy(runtimeCommand.homebridgeStringValue, value.as<const char *>(),
            sizeof(runtimeCommand.homebridgeStringValue));
  } else {
    runtimeCommand.homebridgeValueType = 2;
    runtimeCommand.homebridgeValue = value | 0.0f;
  }
  if (runtimeCommand.homebridgeAccessoryId[0] &&
      runtimeCommand.homebridgeCharacteristic[0]) {
    runtimeCommand.kind = DeviceCommand::HOMEBRIDGE;
  }
}

/*
  An MQTT command is a topic and a payload, which is all OMOTE's ever
  was. stateTopic is this build's addition: name a topic to subscribe
  to and the tile reports what the broker says rather than assuming
  the last publish worked.
*/
static void loadMqttCommand(DeviceCommand &runtimeCommand, JsonObjectConst mqtt) {
  runtimeCommand.mqttTopic = duplicateRuntimeString(String(mqtt["topic"] | ""));
  runtimeCommand.mqttPayload = duplicateRuntimeString(String(mqtt["payload"] | ""));
  runtimeCommand.mqttStateTopic = duplicateRuntimeString(String(mqtt["stateTopic"] | ""));
  runtimeCommand.mqttStateOnValue = duplicateRuntimeString(String(mqtt["onValue"] | ""));
  runtimeCommand.mqttQos = (uint8_t)constrain((int)(mqtt["qos"] | 0), 0, 1);
  runtimeCommand.mqttRetain = mqtt["retain"] | false;
  // A command with only a state topic is a read-only indicator, which
  // is a legitimate thing to put on a page, so either one qualifies.
  if (runtimeCommand.mqttTopic || runtimeCommand.mqttStateTopic) {
    runtimeCommand.kind = DeviceCommand::MQTT;
  }
}

/* Home Assistant: an entity and the service to call on it. */
static void loadHomeAssistantCommand(DeviceCommand &runtimeCommand, JsonObjectConst assistant) {
  runtimeCommand.haEntityId = duplicateRuntimeString(String(assistant["entityId"] | ""));
  runtimeCommand.haService = duplicateRuntimeString(String(assistant["service"] | ""));
  runtimeCommand.haDataKey = duplicateRuntimeString(String(assistant["dataKey"] | ""));
  runtimeCommand.haStateOnValue = duplicateRuntimeString(String(assistant["onState"] | "on"));
  runtimeCommand.haShowState = assistant["showState"] | true;
  runtimeCommand.haHasData = assistant["value"].is<float>();
  runtimeCommand.haDataValue = assistant["value"] | 0.0f;
  if (runtimeCommand.haEntityId && runtimeCommand.haService) {
    runtimeCommand.kind = DeviceCommand::HOMEASSISTANT;
  }
}

static void loadDeviceCommand(Device &device, JsonObjectConst command, bool androidTvProfile) {
  DeviceCommand &runtimeCommand = device.commands[device.commandCount];
  const char *label = command["name"] | "";
  if (!label[0]) label = command["label"] | "Command";
  copyDisplayTextAscii(label, runtimeCommand.label, sizeof(runtimeCommand.label));
  strlcpy(runtimeCommand.id, command["id"] | "", sizeof(runtimeCommand.id));
  runtimeCommand.showText = true;
  runtimeCommand.repeatDefault = command["repeat"] | false;
  runtimeCommand.slot = device.commandCount;

  loadInfraredCommand(runtimeCommand, command["ir"].as<JsonObjectConst>());
  // An RF433 code was sent by a dock, which this firmware no longer
  // supports. Its timings must not leave the infrared LED instead.
  if (strcmp(command["espNow"]["transport"] | "", "rf433") == 0) {
    runtimeCommand.kind = DeviceCommand::NONE;
  }
  JsonObjectConst hid = command["hid"].as<JsonObjectConst>();
  if (!hid.isNull()) {
    configureBluetoothCommand(runtimeCommand, label, hid["report"] | "consumer",
                              (uint16_t)(hid["usage"] | 0));
  }
  JsonObjectConst homebridge = command["homebridge"].as<JsonObjectConst>();
  if (!homebridge.isNull()) {
    loadHomebridgeCommand(runtimeCommand, homebridge);
  }

  JsonObjectConst mqtt = command["mqtt"].as<JsonObjectConst>();
  if (!mqtt.isNull()) {
    loadMqttCommand(runtimeCommand, mqtt);
  }

  JsonObjectConst assistant = command["homeAssistant"].as<JsonObjectConst>();
  if (!assistant.isNull()) {
    loadHomeAssistantCommand(runtimeCommand, assistant);
  }

  if (mqtt.isNull() && homebridge.isNull() && assistant.isNull() &&
      runtimeCommand.kind == DeviceCommand::NONE) {
    String deviceTransport = device.transport;
    deviceTransport.toLowerCase();
    if (deviceTransport.indexOf("ble") >= 0 ||
        deviceTransport.indexOf("bluetooth") >= 0) {
      configureBluetoothCommand(runtimeCommand, label);
    }
  }
  if (androidTvProfile) {
    const BluetoothPresetCommand *preset =
      findChromecastPresetCommand(runtimeCommand.id, label);
    if (preset) {
      configureBluetoothCommand(runtimeCommand, preset->name,
                                preset->report, preset->usage);
    }
  }
}

void loadDevices(JsonArrayConst sources) {
  for (JsonObjectConst source : sources) {
    const char *sourceId = source["id"] | "";
    if (sourceId[0] && findRuntimeDevice(sourceId)) continue;
    if (DEVICE_COUNT >= MAX_RUNTIME_DEVICES) {
      devicesNotLoaded++;
      continue;
    }
    bool androidTvProfile = isAndroidTv(source);
    Device &device = devices[DEVICE_COUNT++];
    strlcpy(device.id, sourceId, sizeof(device.id));
    // Also written back folded by buildRuntimePayload's next save, so a name
    // imported before 5.11 stops carrying its non-breaking spaces around.
    copyDisplayTextAscii(source["name"] | "Unnamed device", device.name, sizeof(device.name));
    const char *transport = source["protocol"] | "";
    if (!transport[0]) transport = source["transport"] | "IR";
    strlcpy(device.transport, transport, sizeof(device.transport));
    for (JsonObjectConst command : source["commands"].as<JsonArrayConst>()) {
      if (device.commandCount >= MAX_DEVICE_COMMANDS) break;
      loadDeviceCommand(device, command, androidTvProfile);
      device.commandCount++;
    }
  }
  Serial.printf("Devices: %u loaded, %u left out (limit %u)\n", (unsigned)DEVICE_COUNT,
                (unsigned)devicesNotLoaded, (unsigned)MAX_RUNTIME_DEVICES);
}
