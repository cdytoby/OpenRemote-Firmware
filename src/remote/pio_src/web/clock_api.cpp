#include "web/clock_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>

#include "settings/user_settings.h"
#include "web/web_control_requests.h"
#include "web/web_request.h"
#include "web/web_server.h"

void handleClockSettingsApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
  if (error) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid Clock settings\"}");
    return;
  }

  WebClockRequest request;
  request.pending = true;
  request.enabled = doc["clockEnabled"] | clockEnabled;
  request.useInternetTime = doc["clockUseInternetTime"] | clockUseInternetTime;
  request.use24Hour = doc["clock24Hour"] | clock24Hour;
  if (request.useInternetTime && WiFi.status() != WL_CONNECTED) {
    sendJson(409, "{\"ok\":false,\"error\":\"Connect the remote to Wi-Fi before enabling Internet time\"}");
    return;
  }
  request.utcOffsetMinutes = constrain(
    (int)(doc["clockUtcOffsetMinutes"] | clockUtcOffsetMinutes),
    -12 * 60, 14 * 60);
  const char *city = doc["clockCity"] | clockCityName.c_str();
  strlcpy(request.city, city && city[0] ? city : "UTC", sizeof(request.city));
  uint64_t manualEpoch = doc["manualClockEpoch"] | (uint64_t)0;
  request.hasManualEpoch = manualEpoch > 0;
  request.manualEpoch = manualEpoch;

  portENTER_CRITICAL(&webControlMux);
  webClockRequest = request;
  portEXIT_CRITICAL(&webControlMux);
  sendJson(202, "{\"ok\":true,\"accepted\":true}");
}
