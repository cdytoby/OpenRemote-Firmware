#include "web/command_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "control/command_dispatch.h"
#include "control/power_memory.h"
#include "infrared/ir_signal_parser.h"
#include "integrations/network_commands.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "util/display_text.h"
#include "web/web_request.h"
#include "web/web_server.h"

/*
  Transmits one IR signal that is not a saved device.

  /api/command/test can only fire a command that already exists in the runtime
  model, which is no use for trying a device out of the IR database before
  adding it - the whole point being to find out whether it is the right one.
  This takes the signal itself, in exactly the shape loadRuntimeModel() reads
  from runtime.json ("ir": {type, protocol, address, command, bits, frequency,
  data}), so WebConfig can hand over an entry straight out of the database's
  irJson with no translation of its own.

  It goes out through transmitIrCommand() like everything else.

  Nothing is stored. The command lives on the stack for the length of the
  request and its raw timings are freed before returning, so trying fifty
  candidates costs nothing permanent.
*/
void handleIrSendApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid IR signal request\"}");
    return;
  }
  JsonObjectConst ir = doc["ir"].is<JsonObjectConst>()
    ? doc["ir"].as<JsonObjectConst>() : doc.as<JsonObjectConst>();

  DeviceCommand command = {};
  command.slot = 0;
  command.showText = true;
  copyDisplayTextAscii(doc["label"] | "IRDB test", command.label, sizeof(command.label));

  const char *type = ir["type"] | "";
  if (strcmp(type, "raw") == 0) {
    uint32_t frequency = ir["frequency"] | 38000;
    command.frequencyKhz = constrain((int)(frequency / 1000U), 20, 60);
    if (loadRawTimings(command, ir["data"] | "")) command.kind = DeviceCommand::RAW;
  } else if (strcmp(type, "parsed") == 0) {
    strlcpy(command.protocol, ir["protocol"] | "", sizeof(command.protocol));
    const char *addressText = ir["address"] | "";
    const char *commandText = ir["command"] | "";
    command.address = addressText[0] ? parseFlipperHex(addressText)
                                     : (uint32_t)(ir["addressValue"] | 0U);
    command.command = commandText[0] ? parseFlipperHex(commandText)
                                     : (uint32_t)(ir["commandValue"] | 0U);
    command.sonyBits = ir["bits"] | 0;
    command.kind = DeviceCommand::PARSED;
  } else if (strcmp(type, "pronto") == 0) {
    if (loadProntoTimings(command, ir["data"] | "")) command.kind = DeviceCommand::RAW;
  } else {
    sendJson(400, "{\"ok\":false,\"error\":\"Unsupported IR signal type\"}");
    return;
  }

  if (command.kind != DeviceCommand::RAW && command.kind != DeviceCommand::PARSED) {
    if (command.rawTimings) { free(command.rawTimings); command.rawTimings = nullptr; }
    sendJson(400, "{\"ok\":false,\"error\":\"That IR signal carried no usable data\"}");
    return;
  }

  bool sent = transmitIrCommand(command);
  Serial.printf("IRDB test send: %s %s (%s) -> %s\n", command.label,
                command.kind == DeviceCommand::RAW ? "raw" : command.protocol,
                command.kind == DeviceCommand::RAW ? String(command.rawCount).c_str() : "parsed",
                sent ? "sent" : "FAILED");
  if (command.rawTimings) { free(command.rawTimings); command.rawTimings = nullptr; }

  if (!sent) {
    sendJson(422, "{\"ok\":false,\"error\":\"Nothing transmitted. This IR protocol "
                  "is not supported.\"}");
    return;
  }
  sendJson(200, "{\"ok\":true,\"sent\":true}");
}

// Corrects the power memory; sends nothing to the device.
void handleDevicePowerApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, webServer.arg("plain")) || !doc["on"].is<bool>()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid power request\"}");
    return;
  }
  Device *device = findRuntimeDevice(doc["deviceId"] | "");
  if (!device) {
    sendJson(404, "{\"ok\":false,\"error\":\"The remote does not have this device yet. Sync first.\"}");
    return;
  }
  if (!rememberDevicePower(*device, doc["on"].as<bool>())) {
    sendJson(507, "{\"ok\":false,\"error\":\"The power memory is full. Restart the remote.\"}");
    return;
  }
  sendJson(200, "{\"ok\":true}");
}

void handleCommandTest() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
  if (error) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid command request\"}");
    return;
  }
  Device *device = findRuntimeDevice(doc["deviceId"] | "");
  DeviceCommand *command = findRuntimeCommand(device, doc["commandId"] | "");
  if (!device || !command) {
    sendJson(404, "{\"ok\":false,\"error\":\"Device command was not found\"}");
    return;
  }
  uint32_t networkTicket = 0;
  RuntimeCommandResult result = transmitRuntimeCommand(command, &networkTicket);
  if (result == RUNTIME_COMMAND_BUSY) {
    sendJson(409, "{\"ok\":false,\"error\":\"The remote is still sending another command\"}");
    return;
  }
  String networkError;
  if (networkTicket && !waitForNetworkCommand(networkTicket, networkError)) {
    JsonDocument response;
    response["ok"] = false;
    response["error"] = networkError;
    String body;
    serializeJson(response, body);
    sendJson(502, body);
    return;
  }
  if (result == RUNTIME_COMMAND_FAILED) {
    sendJson(422, "{\"ok\":false,\"error\":\"This command cannot be transmitted by the installed firmware\"}");
    return;
  }
  // Not sent: the device is already remembered as on or off.
  sendJson(200, result == RUNTIME_COMMAND_SENT ? "{\"ok\":true,\"sent\":true}"
                                               : "{\"ok\":true,\"sent\":false}");
}
