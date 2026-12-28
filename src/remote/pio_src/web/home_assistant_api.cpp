#include "web/home_assistant_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>

#include "integrations/home_assistant.h"
#include "network/network_stack.h"
#include "settings/settings_cache.h"
#include "storage/psram_json_allocator.h"
#include "web/web_request.h"
#include "web/web_server.h"

/* Domains a remote can actually act on. A sensor has nothing to press, and
   listing hundreds of them buries the handful of lights the user wants. */
static bool homeAssistantDomainIsControllable(const char *entityId) {
  static const char *allowed[] = {
    "light.", "switch.", "fan.", "cover.", "climate.", "media_player.",
    "scene.", "script.", "input_boolean.", "automation.", "vacuum.",
    "lock.", "button.", "humidifier.", "water_heater.", "siren."
  };
  if (!entityId) return false;
  for (uint8_t i = 0; i < sizeof(allowed) / sizeof(allowed[0]); i++) {
    if (strncmp(entityId, allowed[i], strlen(allowed[i])) == 0) return true;
  }
  return false;
}

/* The service that turns a domain on. Everything else the user can adjust in
   WebConfig, but these defaults mean a light imported from the list works
   without anyone typing "light.turn_on". */
static const char *homeAssistantDefaultService(const char *entityId, bool on) {
  if (!entityId) return on ? "homeassistant.turn_on" : "homeassistant.turn_off";
  if (strncmp(entityId, "scene.", 6) == 0) return "scene.turn_on";
  if (strncmp(entityId, "script.", 7) == 0) return "script.turn_on";
  if (strncmp(entityId, "button.", 7) == 0) return "button.press";
  if (strncmp(entityId, "cover.", 6) == 0) return on ? "cover.open_cover" : "cover.close_cover";
  if (strncmp(entityId, "lock.", 5) == 0) return on ? "lock.unlock" : "lock.lock";
  // homeassistant.turn_on works across every remaining domain, so a fan, a
  // switch and a media player all behave without a per-domain table.
  return on ? "homeassistant.turn_on" : "homeassistant.turn_off";
}

void handleHomeAssistantConfigApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request(&psramJsonAllocator);
  if (deserializeJson(request, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid Home Assistant request\"}");
    return;
  }
  String url = normaliseHomeAssistantUrl(
    String((const char *)(request["url"] | haBaseUrl.c_str())));
  // An absent token means "keep the stored one", so changing the URL alone
  // does not force the user to paste a 180-character JWT again.
  String token = request["token"].is<const char *>()
    ? String((const char *)(request["token"] | "")) : haToken;
  token.trim();

  saveHomeAssistantCredentials(url, token);
  haEnabled = request["enabled"] | haEnabled;
  saveSettings();

  JsonDocument response;
  response["ok"] = true;
  response["configured"] = homeAssistantConfigured();
  String body;
  serializeJson(response, body);
  sendJson(200, body);
  Serial.printf("Home Assistant: settings saved (%s, %s)\n",
                haBaseUrl.length() ? haBaseUrl.c_str() : "(none)",
                haEnabled ? "enabled" : "disabled");
}

void handleHomeAssistantStatusApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument response;
  response["ok"] = true;
  response["enabled"] = haEnabled;
  response["url"] = haBaseUrl;
  response["tokenSaved"] = haToken.length() > 0;
  response["configured"] = homeAssistantConfigured();
  response["connected"] = false;
  if (homeAssistantConfigured() && WiFi.status() == WL_CONNECTED) {
    String raw, error;
    int status = homeAssistantRequest("GET", "/api/", "", raw, error);
    response["connected"] = status >= 200 && status < 300;
    if (!response["connected"].as<bool>()) response["error"] = error;
    scheduleNetworkShutdown();
  }
  String body;
  serializeJson(response, body);
  sendJson(200, body);
}

/*
  Entity discovery.

  Streamed and filtered rather than buffered. /api/states returns every
  entity with all of its attributes, which on a real installation is far
  more than this remote's free heap - and 4.10 already showed what that looks
  like from the outside: a list that comes back truncated and reads as
  "some of my devices are missing" rather than as a memory limit.
*/
void handleHomeAssistantDiscover() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request(&psramJsonAllocator);
  deserializeJson(request, webServer.arg("plain"));
  String url = normaliseHomeAssistantUrl(
    String((const char *)(request["url"] | haBaseUrl.c_str())));
  String token = request["token"].is<const char *>()
    ? String((const char *)(request["token"] | "")) : haToken;
  token.trim();
  if (!token.length()) token = haToken;

  if (!url.length() || !token.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Enter the Home Assistant address and an access token\"}");
    return;
  }
  if (!ensureStationConnected()) {
    scheduleNetworkShutdown();
    sendJson(502, "{\"ok\":false,\"error\":\"Could not connect OpenRemote to its saved Wi-Fi network\"}");
    return;
  }

  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(20000);          // A large installation takes a while to send.
  if (!http.begin(url + "/api/states")) {
    scheduleNetworkShutdown();
    sendJson(502, "{\"ok\":false,\"error\":\"Could not reach Home Assistant\"}");
    return;
  }
  http.addHeader("Authorization", "Bearer " + token);
  http.addHeader("Accept", "application/json");
  int status = http.GET();
  if (status < 200 || status >= 300) {
    http.end();
    scheduleNetworkShutdown();
    JsonDocument error;
    error["ok"] = false;
    error["error"] = status == 401 || status == 403
      ? "Home Assistant rejected the access token"
      : String("Home Assistant returned HTTP ") + status;
    String body;
    serializeJson(error, body);
    sendJson(status == 401 || status == 403 ? 401 : 502, body);
    return;
  }

  JsonDocument filter(&psramJsonAllocator);
  JsonObject entity = filter.add<JsonObject>();
  entity["entity_id"] = true;
  entity["state"] = true;
  entity["attributes"]["friendly_name"] = true;

  JsonDocument source(&psramJsonAllocator);
  DeserializationError parse = deserializeJson(source, http.getStream(),
                                               DeserializationOption::Filter(filter));
  http.end();
  scheduleNetworkShutdown();
  if (parse) {
    JsonDocument error;
    error["ok"] = false;
    error["error"] = String("Home Assistant returned unreadable entity data (") + parse.c_str() + ")";
    String body;
    serializeJson(error, body);
    sendJson(502, body);
    return;
  }

  JsonDocument response(&psramJsonAllocator);
  response["ok"] = true;
  JsonArray entities = response["entities"].to<JsonArray>();
  uint16_t total = 0;
  uint16_t skipped = 0;
  for (JsonObjectConst item : source.as<JsonArrayConst>()) {
    total++;
    const char *entityId = item["entity_id"] | "";
    if (!entityId[0]) continue;
    if (!homeAssistantDomainIsControllable(entityId)) { skipped++; continue; }
    JsonObject output = entities.add<JsonObject>();
    output["entityId"] = entityId;
    const char *name = item["attributes"]["friendly_name"] | "";
    output["name"] = name[0] ? name : entityId;
    output["state"] = item["state"] | "";
    output["onService"] = homeAssistantDefaultService(entityId, true);
    output["offService"] = homeAssistantDefaultService(entityId, false);
  }
  response["total"] = total;
  response["skipped"] = skipped;
  // Saving here rather than only in /config means discovering with typed
  // details keeps them, exactly as the Homebridge importer does.
  if (url != haBaseUrl || token != haToken) saveHomeAssistantCredentials(url, token);

  String body;
  serializeJson(response, body);
  sendJson(200, body);
  Serial.printf("Home Assistant: %u entities, %u controllable\n",
                (unsigned)total, (unsigned)entities.size());
}
