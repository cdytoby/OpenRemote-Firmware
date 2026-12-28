#include "web/wifi_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>

#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "web/web_control_requests.h"
#include "web/web_request.h"
#include "web/web_server.h"

void handleWifiNetworksApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  doc["ok"] = true;
  doc["scanning"] = wifiScanPending || webWifiScanRequested;
  doc["connecting"] = wifiConnectPending;
  doc["connected"] = WiFi.status() == WL_CONNECTED;
  doc["ssid"] = WiFi.status() == WL_CONNECTED ? WiFi.SSID() : "";
  doc["ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString() : "";
  doc["setupApActive"] = setupApActive;
  doc["setupIp"] = setupApActive ? WiFi.softAPIP().toString() : "";
  doc["message"] = webWifiStatusText;
  JsonArray networks = doc["networks"].to<JsonArray>();
  for (uint8_t i = 0; i < wifiScanResultCount; i++) {
    JsonObject network = networks.add<JsonObject>();
    network["ssid"] = wifiScanResults[i].ssid;
    network["rssi"] = wifiScanResults[i].rssi;
    network["secure"] = wifiScanResults[i].encryption != WIFI_AUTH_OPEN;
    network["saved"] = findWifiProfile(wifiScanResults[i].ssid) >= 0;
    network["connected"] = WiFi.status() == WL_CONNECTED &&
                           WiFi.SSID() == wifiScanResults[i].ssid;
  }
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

void handleWifiScanApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (wifiScanPending || webWifiScanRequested) {
    sendJson(202, "{\"ok\":true,\"scanning\":true}");
    return;
  }
  webWifiScanRequested = true;
  strlcpy(webWifiStatusText, "Scanning for nearby networks...",
          sizeof(webWifiStatusText));
  sendJson(202, "{\"ok\":true,\"scanning\":true}");
}

void handleWifiConnectApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
  const char *ssid = doc["ssid"] | "";
  const char *password = doc["password"] | "";
  bool useSavedPassword = doc["useSavedPassword"] | false;
  if (error || !ssid[0] || strlen(ssid) > 32 || strlen(password) > 64) {
    sendJson(400, "{\"ok\":false,\"error\":\"Choose a valid Wi-Fi network\"}");
    return;
  }
  if (useSavedPassword && findWifiProfile(String(ssid)) < 0) {
    sendJson(404, "{\"ok\":false,\"error\":\"No saved password exists for that network\"}");
    return;
  }

  webWifiActionNotBeforeMs = millis() + 350UL;
  portENTER_CRITICAL(&webControlMux);
  webWifiRequest.action = WEB_WIFI_CONNECT;
  webWifiRequest.useSavedPassword = useSavedPassword;
  strlcpy(webWifiRequest.ssid, ssid, sizeof(webWifiRequest.ssid));
  strlcpy(webWifiRequest.password, password, sizeof(webWifiRequest.password));
  portEXIT_CRITICAL(&webControlMux);
  strlcpy(webWifiStatusText, "Connection request accepted", sizeof(webWifiStatusText));
  sendJson(202, "{\"ok\":true,\"accepted\":true}");
}

void handleWifiForgetApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
  const char *ssid = doc["ssid"] | "";
  if (error || !ssid[0] || strlen(ssid) > 32) {
    sendJson(400, "{\"ok\":false,\"error\":\"Choose a saved Wi-Fi network\"}");
    return;
  }
  webWifiActionNotBeforeMs = millis() + 350UL;
  portENTER_CRITICAL(&webControlMux);
  webWifiRequest.action = WEB_WIFI_FORGET;
  webWifiRequest.useSavedPassword = false;
  strlcpy(webWifiRequest.ssid, ssid, sizeof(webWifiRequest.ssid));
  webWifiRequest.password[0] = '\0';
  portEXIT_CRITICAL(&webControlMux);
  sendJson(202, "{\"ok\":true,\"accepted\":true}");
}
