#include "web/homebridge_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <HTTPClient.h>

#include "integrations/homebridge.h"
#include "integrations/network_commands.h"
#include "model/device.h"
#include "network/network_stack.h"
#include "settings/settings_cache.h"
#include "storage/psram_json_allocator.h"
#include "util/display_text.h"
#include "web/web_request.h"
#include "web/web_server.h"

static bool homebridgeCharacteristicWritable(JsonObjectConst characteristic) {
  if (characteristic["canWrite"] | false) return true;
  for (JsonVariantConst permission : characteristic["perms"].as<JsonArrayConst>()) {
    // Guarded: a non-string entry returns nullptr here, and strcmp(nullptr, ..)
    // is undefined - a malformed reply from Homebridge should not crash the
    // remote mid-discovery.
    const char *text = permission.as<const char *>();
    if (text && strcmp(text, "pw") == 0) return true;
  }
  return false;
}

static bool homebridgeCommandFromJson(JsonObjectConst spec, DeviceCommand &command,
                                      String &error) {
  memset(&command, 0, sizeof(command));
  strlcpy(command.homebridgeAccessoryId, spec["accessoryId"] | "",
          sizeof(command.homebridgeAccessoryId));
  strlcpy(command.homebridgeCharacteristic, spec["characteristicType"] | "",
          sizeof(command.homebridgeCharacteristic));
  if (!command.homebridgeAccessoryId[0] || !command.homebridgeCharacteristic[0]) {
    error = "Homebridge command is missing its accessory or characteristic";
    return false;
  }
  const char *operation = spec["operation"] | "set";
  command.homebridgeOperation = strcmp(operation, "toggle") == 0 ? 1 :
    (strcmp(operation, "relative") == 0 ? 2 : 0);
  command.homebridgeStep = spec["step"] | 0.0f;
  command.homebridgeMin = spec["min"] | 0.0f;
  command.homebridgeMax = spec["max"] | 100.0f;
  JsonVariantConst value = spec["value"];
  if (value.is<bool>()) {
    command.homebridgeValueType = 1;
    command.homebridgeValue = value.as<bool>() ? 1.0f : 0.0f;
  } else if (value.is<const char *>()) {
    command.homebridgeValueType = 3;
    strlcpy(command.homebridgeStringValue, value.as<const char *>(),
            sizeof(command.homebridgeStringValue));
  } else {
    command.homebridgeValueType = 2;
    command.homebridgeValue = value | 0.0f;
  }
  command.kind = DeviceCommand::HOMEBRIDGE;
  return true;
}

// Parses Homebridge's accessory list straight off the socket.
//
// The ordinary path buffers a reply into a String with http.getString(), which
// is fine for the small ones. The accessory list is not small: a house with
// sixty services and their full characteristics runs to hundreds of kilobytes,
// and this remote has around 135KB of free heap. The buffer could not hold it,
// and the list came back cut short - which looked exactly like "some of my
// devices are missing" while the earliest entries were all present and the
// later ones simply gone.
//
// Streaming removes the ceiling: ArduinoJson reads from the socket and builds
// the document in PSRAM, so nothing has to hold the whole reply at once. The
// filter throws away every field discovery does not use while parsing, rather
// than after, which cuts what is kept to a fraction of what arrives.
static int homebridgeFetchAccessories(const String &base, const String &token,
                                      JsonDocument &target, String &error) {
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(15000);              // A long list takes longer to send.
  if (!http.begin(base + "/api/accessories")) {
    error = "Could not reach Homebridge";
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }
  http.addHeader("Accept", "application/json");
  if (token.length()) http.addHeader("Authorization", "Bearer " + token);
  int status = http.GET();
  if (status < 200 || status >= 300) {
    error = String("Accessory discovery failed (HTTP ") + status + ")";
    http.end();
    return status;
  }

  JsonDocument filter(&psramJsonAllocator);
  JsonObject service = filter.add<JsonObject>();
  service["uniqueId"] = true;
  service["serviceName"] = true;
  service["displayName"] = true;
  service["name"] = true;
  service["type"] = true;
  service["serviceType"] = true;
  JsonObject characteristic = service["serviceCharacteristics"].add<JsonObject>();
  characteristic["type"] = true;
  characteristic["displayName"] = true;
  characteristic["description"] = true;
  characteristic["format"] = true;
  characteristic["value"] = true;
  characteristic["canWrite"] = true;
  characteristic["perms"] = true;
  characteristic["minValue"] = true;
  characteristic["maxValue"] = true;
  characteristic["minStep"] = true;
  characteristic["validValues"] = true;

  DeserializationError parse = deserializeJson(target, http.getStream(),
                                               DeserializationOption::Filter(filter));
  http.end();
  if (parse) {
    error = String("Homebridge returned unreadable accessory data (") + parse.c_str() + ")";
    return -1;
  }
  return status;
}

void handleHomebridgeDiscover() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request(&psramJsonAllocator);
  if (deserializeJson(request, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid Homebridge request\"}");
    return;
  }
  String address = normaliseHomebridgeAddress(request["address"] | homebridgeAddress.c_str());
  String username = String((const char *)(request["username"] | homebridgeUsername.c_str()));
  String password = String((const char *)(request["password"] | ""));
  if (!password.length()) password = homebridgePassword;
  String token;
  String error;
  if (!homebridgeLogin(address, username, password, token, error)) {
    JsonDocument response;
    response["ok"] = false;
    response["error"] = error;
    String body;
    serializeJson(response, body);
    sendJson(401, body);
    return;
  }

  JsonDocument source(&psramJsonAllocator);
  String fetchError;
  int status = homebridgeFetchAccessories(address, token, source, fetchError);
  if (status < 200 || status >= 300) {
    JsonDocument response;
    response["ok"] = false;
    response["error"] = fetchError.length() ? fetchError
                                            : String("Accessory discovery failed (HTTP ") + status + ")";
    String body;
    serializeJson(response, body);
    sendJson(status == 400 ? 400 : 502, body);
    return;
  }
  JsonArrayConst services = source.as<JsonArrayConst>();
  if (services.isNull()) services = source["services"].as<JsonArrayConst>();
  JsonDocument response(&psramJsonAllocator);
  response["ok"] = true;
  response["address"] = address;
  JsonArray accessories = response["accessories"].to<JsonArray>();
  // 200 rather than 40. The old cap was arbitrary - it matched nothing, and
  // MAX_DEVICE_COMMANDS is already 200 - and it stopped silently, so anyone
  // with a large Homebridge setup saw part of their list and no explanation.
  // The response is built in PSRAM, so the size is not the constraint it would
  // be on the heap.
  static const size_t MAX_DISCOVERED = 200;
  size_t servicesSeen = 0;
  size_t readOnlySkipped = 0;
  bool truncated = false;
  for (JsonObjectConst service : services) {
    servicesSeen++;
    if (accessories.size() >= MAX_DISCOVERED) { truncated = true; continue; }
    JsonArrayConst characteristics = service["serviceCharacteristics"].as<JsonArrayConst>();
    uint8_t writableCount = 0;
    for (JsonObjectConst characteristic : characteristics) {
      if (homebridgeCharacteristicWritable(characteristic)) writableCount++;
    }
    // Read-only services - temperature, motion, contact sensors - have nothing
    // this remote could send, so they are not offered. Counted, so the UI can
    // say how many were left out instead of the user wondering where they went.
    if (!writableCount) { readOnlySkipped++; continue; }
    JsonObject accessory = accessories.add<JsonObject>();
    accessory["uniqueId"] = service["uniqueId"] | "";
    const char *name = service["serviceName"] | "";
    if (!name[0]) name = service["displayName"] | "";
    if (!name[0]) name = service["name"] | "";
    if (!name[0]) name = service["type"] | "Homebridge accessory";
    /*
      Folded here, not only where it is displayed.

      Homebridge names routinely contain a non-breaking space between words -
      "Office\u00A0Ceiling\u00A0Fan" - and the LCD fonts carry ASCII only, so
      every one of those drew a missing-glyph box. copyDisplayTextAscii() has
      folded names as they enter the runtime model since 4.76, which fixes the
      screen, but the raw U+00A0 still went into runtime.json and into every
      backup, leaving every future consumer to fold it again.

      Cleaning it at the point it enters the system means what is stored is what
      is shown, and a name copied out of a backup or read over the API is
      already the name on the remote's screen.
    */
    char foldedName[64];
    copyDisplayTextAscii(name, foldedName, sizeof(foldedName));
    accessory["name"] = foldedName;
    const char *serviceType = service["type"] | "";
    if (!serviceType[0]) serviceType = service["serviceType"] | "Accessory";
    accessory["type"] = serviceType;
    JsonArray writable = accessory["characteristics"].to<JsonArray>();
    for (JsonObjectConst characteristic : characteristics) {
      if (!homebridgeCharacteristicWritable(characteristic)) continue;
      JsonObject output = writable.add<JsonObject>();
      output["type"] = characteristic["type"] | "";
      const char *displayName = characteristic["displayName"] | "";
      if (!displayName[0]) displayName = characteristic["description"] | "";
      if (!displayName[0]) displayName = characteristic["type"] | "Control";
      output["displayName"] = displayName;
      output["format"] = characteristic["format"] | "";
      output["value"].set(characteristic["value"]);
      if (characteristic.containsKey("minValue")) output["minValue"] = characteristic["minValue"];
      if (characteristic.containsKey("maxValue")) output["maxValue"] = characteristic["maxValue"];
      if (characteristic.containsKey("minStep")) output["minStep"] = characteristic["minStep"];
      if (characteristic["validValues"].is<JsonArrayConst>()) {
        output["validValues"].set(characteristic["validValues"]);
      }
    }
  }
  response["count"] = accessories.size();
  response["servicesSeen"] = servicesSeen;
  response["readOnlySkipped"] = readOnlySkipped;
  response["truncated"] = truncated;
  Serial.printf("Homebridge discovery: %u service(s), %u controllable, %u read-only%s\n",
                (unsigned)servicesSeen, (unsigned)accessories.size(),
                (unsigned)readOnlySkipped, truncated ? ", LIST TRUNCATED" : "");
  saveHomebridgeCredentials(address, username, password);
  setHomebridgeToken(token);
  String body;
  serializeJson(response, body);
  sendJson(200, body);
}

void handleHomebridgeConfigApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request(&psramJsonAllocator);
  if (deserializeJson(request, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid Homebridge request\"}");
    return;
  }
  String address = normaliseHomebridgeAddress(
    String((const char *)(request["address"] | homebridgeAddress.c_str())));
  String username = String((const char *)(request["username"] | homebridgeUsername.c_str()));
  String password = request["password"].is<const char *>()
    ? String((const char *)(request["password"] | "")) : homebridgePassword;
  address.trim();
  username.trim();
  if (!address.length() || !username.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Enter the Homebridge address and username\"}");
    return;
  }
  saveHomebridgeCredentials(address, username, password);
  saveSettings();
  setHomebridgeToken("");

  JsonDocument response;
  response["ok"] = true;
  response["configured"] = true;
  String body;
  serializeJson(response, body);
  sendJson(200, body);
}

void handleHomebridgeStatus() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument response;
  response["ok"] = true;
  response["configured"] = homebridgeAddress.length() && homebridgeUsername.length();
  response["address"] = homebridgeAddress;
  response["username"] = homebridgeUsername;
  // Whether a password is stored - never the password itself. Discovery
  // already treats an empty password as "use the saved one", but WebConfig had
  // no way to know that was on offer, so it asked for it again every time.
  response["passwordSaved"] = homebridgePassword.length() > 0;
  response["connected"] = false;
  if (response["configured"].as<bool>() && ensureStationConnected()) {
    String raw;
    String error;
    int status = 0;
    response["connected"] = homebridgeAuthorizedRequest(
      savedHomebridgeLogin(), "GET", "/api/auth/check", "", raw, status, error);
    if (!response["connected"].as<bool>()) response["error"] = error;
    scheduleNetworkShutdown();
  } else if (response["configured"].as<bool>()) {
    response["error"] = "Could not connect OpenRemote to its saved Wi-Fi network";
  }
  String body;
  serializeJson(response, body);
  sendJson(200, body);
}

void handleHomebridgeControl() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request(&psramJsonAllocator);
  if (deserializeJson(request, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid Homebridge command\"}");
    return;
  }
  JsonObjectConst spec = request["homebridge"].as<JsonObjectConst>();
  if (spec.isNull()) spec = request.as<JsonObjectConst>();
  DeviceCommand command;
  String error;
  if (!homebridgeCommandFromJson(spec, command, error)) {
    JsonDocument response;
    response["ok"] = false;
    response["error"] = error;
    String body;
    serializeJson(response, body);
    sendJson(400, body);
    return;
  }
  uint32_t ticket = 0;
  RuntimeCommandResult result = startNetworkCommand(command, &ticket);
  if (result == RUNTIME_COMMAND_BUSY) {
    sendJson(409, "{\"ok\":false,\"error\":\"The remote is still sending another command\"}");
    return;
  }
  if (result != RUNTIME_COMMAND_SENT || !waitForNetworkCommand(ticket, error)) {
    Serial.printf("Homebridge command failed: %s\n", error.c_str());
    sendJson(502, "{\"ok\":false,\"error\":\"Homebridge did not accept the command\"}");
    return;
  }
  sendJson(200, "{\"ok\":true,\"sent\":true}");
}
