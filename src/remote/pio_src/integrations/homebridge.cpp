#include "integrations/homebridge.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESPmDNS.h>

#include "model/device.h"
#include "network/network_stack.h"
#include "storage/psram_json_allocator.h"
#include "ui/command_feedback.h"

String homebridgeAddress;
String homebridgeUsername;
String homebridgePassword;
String homebridgeToken;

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
                              const String &payload, const String &token, String &response) {
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(8000);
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
                          const String &payload, const String &token, String &response) {
  String base = normaliseHomebridgeAddress(address);
  if (!base.length()) {
    response = "Homebridge address is empty";
    return HTTPC_ERROR_CONNECTION_REFUSED;
  }
  String resolved = resolvedHomebridgeAddress(base);
  int status = homebridgeHttpOnce(resolved, method, path, payload, token, response);
  if (status < 0 && resolved != base) {
    status = homebridgeHttpOnce(base, method, path, payload, token, response);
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
                     const String &password, String &token, String &error) {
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
  int status = homebridgeHttp(address, "POST", "/api/auth/login", payload, "", response);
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

bool homebridgeAuthorizedRequest(const char *method, const String &path,
                                 const String &payload, String &response,
                                 int &status, String &error) {
  if (!homebridgeAddress.length() || !homebridgeUsername.length() ||
      !homebridgePassword.length()) {
    error = "Homebridge has not been configured in WebConfig";
    return false;
  }
  if (!ensureStationConnected()) {
    error = "Could not connect OpenRemote to its saved Wi-Fi network";
    scheduleNetworkShutdown();
    return false;
  }
  if (!homebridgeToken.length() && !homebridgeLogin(homebridgeAddress,
      homebridgeUsername, homebridgePassword, homebridgeToken, error)) {
    scheduleNetworkShutdown();
    return false;
  }
  status = homebridgeHttp(homebridgeAddress, method, path, payload,
                          homebridgeToken, response);
  if (status == 401 || status == 403) {
    homebridgeToken = "";
    if (!homebridgeLogin(homebridgeAddress, homebridgeUsername,
                         homebridgePassword, homebridgeToken, error)) {
      scheduleNetworkShutdown();
      return false;
    }
    status = homebridgeHttp(homebridgeAddress, method, path, payload,
                            homebridgeToken, response);
  }
  if (status < 200 || status >= 300) {
    error = homebridgeResponseError(response,
      String("Homebridge request failed (HTTP ") + status + ")");
    scheduleNetworkShutdown();
    return false;
  }
  scheduleNetworkShutdown();
  return true;
}

static bool readHomebridgeCharacteristic(const DeviceCommand &command, JsonVariant value,
                                         String &error) {
  String response;
  int status = 0;
  String path = String("/api/accessories/") + command.homebridgeAccessoryId;
  if (!homebridgeAuthorizedRequest("GET", path, "", response, status, error)) return false;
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

bool transmitHomebridgeCommand(const DeviceCommand &command) {
  if (!command.homebridgeAccessoryId[0] || !command.homebridgeCharacteristic[0]) return false;
  JsonDocument body;
  body["characteristicType"] = command.homebridgeCharacteristic;
  if (command.homebridgeOperation == 1 || command.homebridgeOperation == 2) {
    JsonDocument current;
    String error;
    if (!readHomebridgeCharacteristic(command, current["value"], error)) {
      Serial.printf("Homebridge read failed: %s\n", error.c_str());
      return false;
    }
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
  String error;
  int status = 0;
  String path = String("/api/accessories/") + command.homebridgeAccessoryId;
  if (!homebridgeAuthorizedRequest("PUT", path, payload, response, status, error)) {
    Serial.printf("Homebridge command failed: %s\n", error.c_str());
    return false;
  }
  flashCommandFeedback();
  return true;
}
