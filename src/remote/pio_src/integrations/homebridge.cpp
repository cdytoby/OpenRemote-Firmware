#include "integrations/homebridge.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>
#include <mutex>

#include "model/device.h"
#include "storage/psram_json_allocator.h"

String homebridgeAddress;
String homebridgeUsername;
String homebridgePassword;

static std::mutex homebridgeTokenLock;
static String homebridgeToken;

static String currentHomebridgeToken() {
  std::lock_guard<std::mutex> lock(homebridgeTokenLock);
  return homebridgeToken;
}

void setHomebridgeToken(const String &token) {
  std::lock_guard<std::mutex> lock(homebridgeTokenLock);
  homebridgeToken = token;
}

HomebridgeLogin savedHomebridgeLogin() {
  return {homebridgeAddress, homebridgeUsername, homebridgePassword};
}

// A command takes several requests, which share its time. deadlineMs 0: no limit.
static uint32_t timeLeft(uint32_t wantedMs, unsigned long deadlineMs) {
  if (!deadlineMs) return wantedMs;
  int32_t left = (int32_t)(deadlineMs - millis());
  return left < 500 ? 500UL : min(wantedMs, (uint32_t)left);
}

String normaliseHomebridgeAddress(String address) {
  address.trim();
  if (!address.length()) return "";
  if (!address.startsWith("http://") && !address.startsWith("https://")) {
    address = "http://" + address;
  }
  int schemeEnd = address.indexOf("://");
  int pathStart = address.indexOf('/', schemeEnd + 3);
  if (pathStart >= 0) address.remove(pathStart);
  while (address.endsWith("/")) address.remove(address.length() - 1);
  return address;
}

static String resolvedHomebridgeAddress(const String &address) {
  int schemeEnd = address.indexOf("://");
  if (schemeEnd < 0) return address;
  int authorityStart = schemeEnd + 3;
  int authorityEnd = address.indexOf('/', authorityStart);
  if (authorityEnd < 0) authorityEnd = address.length();
  String authority = address.substring(authorityStart, authorityEnd);
  int colon = authority.indexOf(':');
  String host = colon >= 0 ? authority.substring(0, colon) : authority;
  String port = colon >= 0 ? authority.substring(colon) : "";
  String lowerHost = host;
  lowerHost.toLowerCase();
  if (!lowerHost.endsWith(".local")) return address;
  String mdnsHost = host.substring(0, host.length() - 6);
  IPAddress resolved = MDNS.queryHost(mdnsHost, 2500);
  if (!(resolved[0] || resolved[1] || resolved[2] || resolved[3])) return address;
  return address.substring(0, authorityStart) + resolved.toString() + port +
    address.substring(authorityEnd);
}

static int homebridgeHttpOnce(const String &base, const char *method, const String &path,
                              const String &payload, const String &token, String &response,
                              unsigned long deadlineMs) {
  HTTPClient http;
  http.setConnectTimeout(timeLeft(4000, deadlineMs));
  http.setTimeout(timeLeft(8000, deadlineMs));
  if (!http.begin(base + path)) return HTTPC_ERROR_CONNECTION_REFUSED;
  http.addHeader("Accept", "application/json");
  if (payload.length()) http.addHeader("Content-Type", "application/json");
  if (token.length()) http.addHeader("Authorization", "Bearer " + token);
  int status = strcmp(method, "GET") == 0 ? http.GET() :
    (strcmp(method, "PUT") == 0 ? http.PUT(payload) : http.POST(payload));
  response = status > 0 ? http.getString() : HTTPClient::errorToString(status);
  http.end();
  return status;
}

static int homebridgeHttp(const String &address, const char *method, const String &path,
                          const String &payload, const String &token, String &response,
                          unsigned long deadlineMs) {
  String base = normaliseHomebridgeAddress(address);
  if (!base.length()) {
    response = "Homebridge address is empty";
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }
  String resolved = resolvedHomebridgeAddress(base);
  int status = homebridgeHttpOnce(resolved, method, path, payload, token, response, deadlineMs);
  if (status < 0 && resolved != base) {
    status = homebridgeHttpOnce(base, method, path, payload, token, response, deadlineMs);
  }
  return status;
}

static String homebridgeResponseError(const String &response, const String &fallback) {
  JsonDocument doc(&psramJsonAllocator);
  if (!deserializeJson(doc, response)) {
    const char *message = doc["message"] | "";
    if (!message[0]) message = doc["error"] | "";
    if (message[0]) return String(message);
  }
  return response.length() && response.length() < 180 ? response : fallback;
}

bool homebridgeLogin(const String &address, const String &username,
                     const String &password, String &token, String &error,
                     unsigned long deadlineMs) {
  if (WiFi.status() != WL_CONNECTED) {
    error = "Connect OpenRemote to Wi-Fi before using Homebridge";
    return false;
  }
  if (!username.length() || !password.length()) {
    error = "Homebridge username and password are required";
    return false;
  }
  JsonDocument request;
  request["username"] = username;
  request["password"] = password;
  String payload;
  serializeJson(request, payload);
  String response;
  int status = homebridgeHttp(address, "POST", "/api/auth/login", payload, "", response,
                              deadlineMs);
  if (status != 200 && status != 201) {
    error = homebridgeResponseError(response, String("Homebridge login failed (HTTP ") + status + ")");
    return false;
  }
  JsonDocument result(&psramJsonAllocator);
  if (deserializeJson(result, response) || !(result["access_token"] | "")[0]) {
    error = "Homebridge returned no access token";
    return false;
  }
  token = String((const char *)(result["access_token"] | ""));
  return true;
}

bool homebridgeAuthorizedRequest(const HomebridgeLogin &login, const char *method,
                                 const String &path, const String &payload, String &response,
                                 int &status, String &error, uint32_t limitMs) {
  if (!login.address.length() || !login.username.length() || !login.password.length()) {
    error = "Homebridge has not been configured in WebConfig";
    return false;
  }
  unsigned long deadlineMs = limitMs ? millis() + limitMs : 0;
  if (limitMs && !deadlineMs) deadlineMs = 1;
  String token = currentHomebridgeToken();
  if (!token.length()) {
    if (!homebridgeLogin(login.address, login.username, login.password, token, error,
                         deadlineMs)) return false;
    setHomebridgeToken(token);
  }
  status = homebridgeHttp(login.address, method, path, payload, token, response, deadlineMs);
  if (status == 401 || status == 403) {
    setHomebridgeToken("");
    if (!homebridgeLogin(login.address, login.username, login.password, token, error,
                         deadlineMs)) return false;
    setHomebridgeToken(token);
    status = homebridgeHttp(login.address, method, path, payload, token, response, deadlineMs);
  }
  if (status < 200 || status >= 300) {
    error = homebridgeResponseError(response,
      String("Homebridge request failed (HTTP ") + status + ")");
    return false;
  }
  return true;
}

static bool readHomebridgeCharacteristic(const HomebridgeLogin &login,
                                         const DeviceCommand &command, JsonVariant value,
                                         uint32_t limitMs, String &error) {
  String response;
  int status = 0;
  String path = String("/api/accessories/") + command.homebridgeAccessoryId;
  if (!homebridgeAuthorizedRequest(login, "GET", path, "", response, status, error,
                                   limitMs)) return false;
  JsonDocument accessory(&psramJsonAllocator);
  if (deserializeJson(accessory, response)) {
    error = "Homebridge returned invalid accessory data";
    return false;
  }
  for (JsonObjectConst characteristic : accessory["serviceCharacteristics"].as<JsonArrayConst>()) {
    if (strcmp(characteristic["type"] | "", command.homebridgeCharacteristic) != 0) continue;
    value.set(characteristic["value"]);
    return true;
  }
  error = "Homebridge characteristic is no longer available";
  return false;
}

bool sendHomebridgeCommand(const HomebridgeLogin &login, const DeviceCommand &command,
                           uint32_t limitMs, String &error) {
  unsigned long started = millis();
  JsonDocument body;
  body["characteristicType"] = command.homebridgeCharacteristic;
  if (command.homebridgeOperation == 1 || command.homebridgeOperation == 2) {
    JsonDocument current;
    if (!readHomebridgeCharacteristic(login, command, current["value"].to<JsonVariant>(),
                                      limitMs, error)) return false;
    if (command.homebridgeOperation == 1) {
      body["value"] = !current["value"].as<bool>();
    } else {
      float value = current["value"].as<float>() + command.homebridgeStep;
      value = constrain(value, command.homebridgeMin, command.homebridgeMax);
      body["value"] = value;
    }
  } else if (command.homebridgeValueType == 1) {
    body["value"] = command.homebridgeValue >= 0.5f;
  } else if (command.homebridgeValueType == 2) {
    body["value"] = command.homebridgeValue;
  } else {
    body["value"] = command.homebridgeStringValue;
  }
  String payload;
  serializeJson(body, payload);
  String response;
  int status = 0;
  String path = String("/api/accessories/") + command.homebridgeAccessoryId;
  uint32_t used = millis() - started;
  return homebridgeAuthorizedRequest(login, "PUT", path, payload, response, status, error,
                                     used + 500UL < limitMs ? limitMs - used : 500UL);
}
