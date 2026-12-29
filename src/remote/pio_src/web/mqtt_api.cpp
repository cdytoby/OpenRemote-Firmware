#include "web/mqtt_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "integrations/live_state.h"
#include "integrations/mqtt.h"
#include "integrations/network_commands.h"
#include "model/device.h"
#include "settings/settings_cache.h"
#include "storage/psram_json_allocator.h"
#include "web/web_request.h"
#include "web/web_server.h"

/*
  Broker details. Saved to /config/credentials.json on the SD card, as the
  Homebridge and Home Assistant logins are.
*/
void handleMqttConfigApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request(&psramJsonAllocator);
  if (deserializeJson(request, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid MQTT request\"}");
    return;
  }
  String host = String((const char *)(request["host"] | mqttHost.c_str()));
  int port = request["port"] | (int)mqttPort;
  String username = String((const char *)(request["username"] | mqttUsername.c_str()));
  // An absent password means "keep the stored one", so WebConfig does not
  // have to ask for it again every time something else on the card changes.
  String password = request["password"].is<const char *>()
    ? String((const char *)(request["password"] | "")) : mqttPassword;
  String clientId = String((const char *)(request["clientId"] | mqttClientId.c_str()));

  saveMqttCredentials(host, (uint16_t)constrain(port, 1, 65535), username,
                      password, clientId);
  mqttEnabled = request["enabled"] | mqttEnabled;
  saveSettings();

  restartMqttSession();

  JsonDocument response;
  response["ok"] = true;
  response["configured"] = mqttConfigured();
  String body;
  serializeJson(response, body);
  sendJson(200, body);
  Serial.printf("MQTT: settings saved (%s:%u, %s)\n",
                mqttHost.length() ? mqttHost.c_str() : "(none)", (unsigned)mqttPort,
                mqttEnabled ? "enabled" : "disabled");
}

void handleMqttStatusApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument response;
  response["ok"] = true;
  response["enabled"] = mqttEnabled;
  response["host"] = mqttHost;
  response["port"] = mqttPort;
  response["username"] = mqttUsername;
  response["clientId"] = mqttClientId;
  response["passwordSaved"] = mqttPassword.length() > 0;
  response["configured"] = mqttConfigured();
  response["connected"] = mqttSessionConnected();
  JsonArray states = response["states"].to<JsonArray>();
  for (uint8_t i = 0; i < liveStateCount; i++) {
    if (!liveStates[i].valid) continue;
    JsonObject entry = states.add<JsonObject>();
    entry["topic"] = liveStates[i].topic;
    entry["value"] = liveStates[i].value;
  }
  String body;
  serializeJson(response, body);
  sendJson(200, body);
}

void handleMqttConnectApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  String error;
  uint32_t ticket = 0;
  RuntimeCommandResult result = startMqttConnectTest(&ticket);
  bool connected = result == RUNTIME_COMMAND_SENT && waitForNetworkCommand(ticket, error);
  if (result == RUNTIME_COMMAND_BUSY) error = "The remote is still sending another command";
  else if (result != RUNTIME_COMMAND_SENT) error = "MQTT is not configured";
  JsonDocument response;
  response["ok"] = connected;
  response["connected"] = connected;
  if (!connected) response["error"] = error;
  String body;
  serializeJson(response, body);
  sendJson(connected ? 200 : 502, body);
}

/* Publishes a one-off topic/payload so the broker settings can be proved
   from WebConfig without first building a device and putting it on a page. */
void handleMqttTestApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request(&psramJsonAllocator);
  if (deserializeJson(request, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid MQTT test request\"}");
    return;
  }
  DeviceCommand probe = {};
  probe.kind = DeviceCommand::MQTT;
  String topic = String((const char *)(request["topic"] | "openremote/test"));
  String payload = String((const char *)(request["payload"] | "hello"));
  probe.mqttTopic = const_cast<char *>(topic.c_str());
  probe.mqttPayload = const_cast<char *>(payload.c_str());
  strlcpy(probe.label, "test message", sizeof(probe.label));
  String error;
  uint32_t ticket = 0;
  RuntimeCommandResult result = startNetworkCommand(probe, &ticket);
  bool ok = result == RUNTIME_COMMAND_SENT && waitForNetworkCommand(ticket, error);
  if (result == RUNTIME_COMMAND_BUSY) error = "The remote is still sending another command";
  // The probe never owned these; clear before anything can try to free them.
  probe.mqttTopic = nullptr;
  probe.mqttPayload = nullptr;

  JsonDocument response;
  response["ok"] = ok;
  if (!ok) {
    response["error"] = error.length() ? error
      : String("Could not publish - check the broker address, port and credentials");
  }
  String body;
  serializeJson(response, body);
  sendJson(ok ? 200 : 502, body);
}
