#include "integrations/home_assistant.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>

#include "integrations/live_state.h"
#include "model/device.h"
#include "model/runtime_storage.h"
#include "network/network_stack.h"
#include "network/wifi_profiles.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "storage/psram_json_allocator.h"

/* Home Assistant's direct polling holds the radio the same way, and is
   declared here for the same reason: scheduleNetworkShutdown() and
   serviceNetworkPower() sit far above where the rest of the HA code lives. */
bool haDirectOwnsRadio = false;
static uint32_t haPollNextMs = 0;
static uint8_t haPollCursor = 0;
static const char *haRefreshNow = nullptr;   // Entity to re-read at the next chance.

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
  of Home Assistant is either a connectivity check, the entity list, or a
  service call.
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

static bool callHomeAssistantDirect(const DeviceCommand &command) {
  String domain, action;
  if (!splitHomeAssistantService(command.haService, domain, action)) {
    Serial.printf("Home Assistant: '%s' is not a domain.service\n",
                  command.haService ? command.haService : "");
    return false;
  }
  String response, error;
  int status = homeAssistantRequest("POST", "/api/services/" + domain + "/" + action,
                                    homeAssistantCallBody(command), response, error);
  if (status >= 200 && status < 300 && command.haShowState) {
    // Confirm from the server at the next service tick rather than assuming.
    haRefreshNow = command.haEntityId;
  } else {
    scheduleNetworkShutdown();
  }
  if (status < 200 || status >= 300) {
    Serial.printf("Home Assistant: %s on %s failed - %s\n", command.haService,
                  command.haEntityId, error.c_str());
    return false;
  }
  Serial.printf("Home Assistant: %s on %s ok\n", command.haService, command.haEntityId);
  return true;
}

/* Every entity a tile on any page wants to watch. Deduplicated, because an
   On and an Off button for the same light both report it. */
static uint8_t collectHomeAssistantEntities(const char *entities[], uint8_t maximum) {
  uint8_t count = 0;
  for (uint8_t d = 0; d < DEVICE_COUNT && count < maximum; d++) {
    for (uint16_t c = 0; c < devices[d].commandCount && count < maximum; c++) {
      const DeviceCommand &command = devices[d].commands[c];
      if (command.kind != DeviceCommand::HOMEASSISTANT) continue;
      if (!command.haShowState || !command.haEntityId || !command.haEntityId[0]) continue;
      bool seen = false;
      for (uint8_t i = 0; i < count; i++) {
        if (strcmp(entities[i], command.haEntityId) == 0) { seen = true; break; }
      }
      if (!seen) entities[count++] = command.haEntityId;
    }
  }
  return count;
}

static void releaseHomeAssistantRadio() {
  if (!haDirectOwnsRadio) return;
  haDirectOwnsRadio = false;
  scheduleNetworkShutdown();
}

/*
  Reads one entity's current state over REST.

  Filtered to the single field that matters: a light with a colour wheel
  reports a long attribute block, and none of it belongs on a 68px tile.
*/
static bool pollHomeAssistantEntity(const char *entityId) {
  if (!entityId || !entityId[0]) return false;
  String response, error;
  int status = homeAssistantRequest("GET", String("/api/states/") + entityId, "",
                                    response, error);
  if (status < 200 || status >= 300) {
    Serial.printf("Home Assistant: could not read %s - %s\n", entityId, error.c_str());
    return false;
  }
  JsonDocument filter;
  filter["state"] = true;
  JsonDocument doc(&psramJsonAllocator);
  if (deserializeJson(doc, response, DeserializationOption::Filter(filter))) return false;
  const char *state = doc["state"] | "";
  if (!state[0]) return false;
  setLiveState(entityId, state);
  return true;
}

/*
  Keeps Home Assistant tiles current.

  The remote polls, but only while the screen is awake: a tile nobody is
  looking at is not worth the radio.
*/
void serviceHomeAssistantLive(uint32_t now) {
  if (!homeAssistantConfigured()) {
    releaseHomeAssistantRadio();
    return;
  }

  const char *entities[MAX_LIVE_STATES];
  uint8_t count = collectHomeAssistantEntities(entities, MAX_LIVE_STATES);
  if (!count || displaySleeping) {
    releaseHomeAssistantRadio();
    return;
  }

  /* A tile the user just pressed jumps the queue - waiting out the rotation
     to confirm a light came on reads as the button not having worked. */
  if (haRefreshNow) {
    const char *entityId = haRefreshNow;
    haRefreshNow = nullptr;
    if (WiFi.status() == WL_CONNECTED) {
      pollHomeAssistantEntity(entityId);
      return;
    }
  }

  if (haPollNextMs && (int32_t)(now - haPollNextMs) < 0) return;
  haPollNextMs = now + 2500UL;

  if (WiFi.status() != WL_CONNECTED) {
    if (!hasAnyWifiProfile()) return;
    wifiOn = true;
    ensureSelectedWifiProfile();
    haDirectOwnsRadio = true;
    networkShutdownAtMs = 0;
    if (!ensureStationConnected(12000UL)) {
      releaseHomeAssistantRadio();
      haPollNextMs = now + 30000UL;
      return;
    }
  }
  haDirectOwnsRadio = true;
  if (haPollCursor >= count) haPollCursor = 0;
  pollHomeAssistantEntity(entities[haPollCursor]);
  haPollCursor++;
}

bool transmitHomeAssistantCommand(const DeviceCommand &command) {
  if (!homeAssistantConfigured()) {
    Serial.println("Home Assistant: not set up");
    return false;
  }
  if (!command.haEntityId || !command.haService) return false;
  return callHomeAssistantDirect(command);
}
