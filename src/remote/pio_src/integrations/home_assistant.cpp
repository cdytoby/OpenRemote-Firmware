#include "integrations/home_assistant.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <NetworkClientSecure.h>

#include "integrations/live_state.h"
#include "model/device.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "model/tile.h"
#include "network/network_stack.h"
#include "storage/psram_json_allocator.h"
#include "ui/navigation.h"

/*
  Home Assistant.

  A different thing from MQTT rather than a layer on top of it: HA knows what
  an entity is, so WebConfig can list them and the user can pick. The token is
  a long-lived access token created in HA's own profile page; it is in
  /config/credentials.json on the SD card.
*/
bool haEnabled = false;
String haBaseUrl;
String haToken;

/* ====================================================================== *
   Home Assistant

   Deliberately a separate integration from MQTT rather than a layer on it.
   MQTT moves a topic and a payload and understands neither; Home Assistant
   knows what an entity is, which is exactly what makes a device list
   browsable in WebConfig. Someone may run one, the other, or both.

   Calls use the REST API - POST /api/services/<domain>/<service> with the
   entity in the body - because that is one round trip and needs no session.
   The WebSocket API would buy live state, which this build does not attempt.
 * ====================================================================== */
String normaliseHomeAssistantUrl(const String &raw) {
  String url = raw;
  url.trim();
  if (!url.length()) return url;
  if (!url.startsWith("http://") && !url.startsWith("https://")) url = "http://" + url;
  while (url.endsWith("/")) url.remove(url.length() - 1);
  return url;
}

bool homeAssistantConfigured() {
  return haEnabled && haBaseUrl.length() && haToken.length();
}

/*
  One authorised request. Kept small deliberately: everything this build asks
  of Home Assistant from WebConfig is a connectivity check or the entity list.
*/
int homeAssistantRequest(const char *method, const String &path, const String &body,
                         String &response, String &error) {
  if (!haBaseUrl.length() || !haToken.length()) {
    error = "Home Assistant has not been set up in WebConfig";
    return -1;
  }
  if (!ensureStationConnected()) {
    error = "Could not connect OpenRemote to its saved Wi-Fi network";
    scheduleNetworkShutdown();
    return -1;
  }
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(10000);
  String url = normaliseHomeAssistantUrl(haBaseUrl) + path;
  if (!http.begin(url)) {
    error = "Could not reach Home Assistant at " + url;
    return -1;
  }
  http.addHeader("Authorization", "Bearer " + haToken);
  http.addHeader("Content-Type", "application/json");
  int status = strcmp(method, "POST") == 0 ? http.POST(body) : http.GET();
  if (status > 0) response = http.getString();
  http.end();
  if (status <= 0) {
    error = String("Home Assistant did not answer (") + status + ")";
  } else if (status == 401 || status == 403) {
    error = "Home Assistant rejected the access token";
  } else if (status < 200 || status >= 300) {
    error = String("Home Assistant returned HTTP ") + status;
  }
  return status;
}

/* Splits "light.turn_on" into the two path segments the REST API wants. */
static bool splitHomeAssistantService(const char *service, String &domain, String &action) {
  if (!service || !service[0]) return false;
  String full(service);
  int dot = full.indexOf('.');
  if (dot <= 0 || dot >= (int)full.length() - 1) return false;
  domain = full.substring(0, dot);
  action = full.substring(dot + 1);
  return true;
}

static String homeAssistantCallBody(const DeviceCommand &command) {
  JsonDocument body;
  body["entity_id"] = command.haEntityId;
  if (command.haHasData && command.haDataKey && command.haDataKey[0]) {
    body[command.haDataKey] = command.haDataValue;
  }
  String text;
  serializeJson(body, text);
  return text;
}

static void useLogin(HTTPClient &http, const HomeAssistantCall &call) {
  http.addHeader("Authorization", "Bearer " + call.token);
  http.addHeader("Content-Type", "application/json");
}

// Without a limit of its own, an https:// handshake may take two minutes.
static bool beginHomeAssistant(HTTPClient &http, NetworkClientSecure &secure,
                               const HomeAssistantCall &call, uint32_t limitMs) {
  http.setConnectTimeout(limitMs);
  if (!call.url.startsWith("https://")) return http.begin(call.url);
  secure.setInsecure();
  secure.setHandshakeTimeout(max(1UL, (unsigned long)limitMs / 1000UL));
  return http.begin(secure, call.url);
}

bool prepareHomeAssistantCall(const DeviceCommand &command, HomeAssistantCall &call) {
  if (!homeAssistantConfigured()) {
    Serial.println("Home Assistant: not set up");
    return false;
  }
  if (!command.haEntityId || !command.haService) return false;
  String domain, action;
  if (!splitHomeAssistantService(command.haService, domain, action)) {
    Serial.printf("Home Assistant: '%s' is not a domain.service\n", command.haService);
    return false;
  }
  call.url = normaliseHomeAssistantUrl(haBaseUrl) + "/api/services/" + domain + "/" + action;
  call.token = haToken;
  call.body = homeAssistantCallBody(command);
  return true;
}

HomeAssistantCall homeAssistantStateCall(const String &entityId) {
  return {normaliseHomeAssistantUrl(haBaseUrl) + "/api/states/" + entityId, haToken, ""};
}

/*
  Home Assistant answers a scene only once every device in it is done, which can
  take long. It finishes a command that it has started even if the connection
  closes, so one second is enough: a wrong token or an unknown entity is answered
  at once.
*/
static const uint16_t HOME_ASSISTANT_ANSWER_MS = 1000;

bool sendHomeAssistantCall(const HomeAssistantCall &call, uint32_t limitMs, String &error) {
  NetworkClientSecure secure;
  HTTPClient http;
  if (!beginHomeAssistant(http, secure, call, limitMs)) {
    error = "The Home Assistant address is not valid";
    return false;
  }
  http.setTimeout(HOME_ASSISTANT_ANSWER_MS);
  useLogin(http, call);
  int status = http.POST(call.body);
  http.end();
  if (status == HTTPC_ERROR_READ_TIMEOUT || (status >= 200 && status < 300)) return true;
  if (status <= 0) error = "Home Assistant not reached (" + HTTPClient::errorToString(status) + ")";
  else if (status == 401 || status == 403) error = "Home Assistant rejected the access token";
  else error = String("Home Assistant returned HTTP ") + status;
  return false;
}

static void addShownEntity(const DeviceCommand &command, const char *entities[], uint8_t &count,
                           uint8_t maximum) {
  if (command.kind != DeviceCommand::HOMEASSISTANT || !command.haShowState ||
      !command.haEntityId || !command.haEntityId[0] || count >= maximum) return;
  for (uint8_t i = 0; i < count; i++) {
    if (strcmp(entities[i], command.haEntityId) == 0) return;
  }
  entities[count++] = command.haEntityId;
}

/* Every entity a tile on the current page shows; the others are not worth the
   radio. Deduplicated, because an On and an Off button for the same light both
   report it. */
uint8_t collectHomeAssistantEntities(const char *entities[], uint8_t maximum) {
  uint8_t count = 0;
  if (pages[currentPage].kind == PAGE_DEVICE && activeDevice >= 0 && activeDevice < DEVICE_COUNT) {
    const Device &device = devices[activeDevice];
    for (uint8_t i = 0; i < device.commandCount; i++) {
      if (device.commands[i].slot == DEVICE_COMMAND_NOT_ON_PAGE) continue;
      addShownEntity(device.commands[i], entities, count, maximum);
    }
  } else if (pages[currentPage].kind == PAGE_ACTIVITY && activeActivity >= 0 &&
             activeActivity < ACTIVITY_COUNT) {
    for (uint8_t i = 0; i < activityTileCounts[activeActivity]; i++) {
      const Tile &tile = activityTiles[activeActivity][i];
      if (tile.kind != Tile::COMMAND || tile.deviceIndex >= DEVICE_COUNT ||
          tile.commandIndex >= devices[tile.deviceIndex].commandCount) continue;
      addShownEntity(devices[tile.deviceIndex].commands[tile.commandIndex], entities, count, maximum);
    }
  }
  return count;
}

/*
  Reads one entity's current state over REST.

  Filtered to the single field that matters: a light with a colour wheel
  reports a long attribute block, and none of it belongs on a 68px tile.
*/
bool readHomeAssistantState(const HomeAssistantCall &call, const String &entityId, String &error) {
  NetworkClientSecure secure;
  HTTPClient http;
  // Short, because a command that is started meanwhile waits for this.
  if (!beginHomeAssistant(http, secure, call, 3000)) {
    error = "The Home Assistant address is not valid";
    return false;
  }
  http.setTimeout(3000);
  useLogin(http, call);
  int status = http.GET();
  String response = status > 0 ? http.getString() : String();
  http.end();
  if (status < 200 || status >= 300) {
    error = "Could not read " + entityId + " from Home Assistant (" + status + ")";
    return false;
  }
  JsonDocument filter;
  filter["state"] = true;
  JsonDocument doc(&psramJsonAllocator);
  const char *state = "";
  if (!deserializeJson(doc, response, DeserializationOption::Filter(filter))) {
    state = doc["state"] | "";
  }
  if (!state[0]) {
    error = "Home Assistant gave no state for " + entityId;
    return false;
  }
  setLiveState(entityId.c_str(), state);
  return true;
}
