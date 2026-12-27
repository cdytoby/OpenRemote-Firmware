#include "web/battery_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "power/battery_history.h"
#include "power/battery_log.h"
#include "storage/sd_card.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

// The battery log (batteryLog()), as CSV. ?old=1 for the rotated file.
void handleBatteryLog() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  const char *path = webServer.hasArg("old") ? BATTERY_LOG_OLD_PATH : BATTERY_LOG_PATH;
  File file = sdReady ? SD.open(path, FILE_READ) : File();
  if (!file) {
    sendJson(404, "{\"ok\":false,\"error\":\"No battery log yet\"}");
    return;
  }
  streamSdFileCooperatively(file, "text/csv");
  file.close();
}

// The samples kept in NVS for the Battery page's last-hour / last-24-hours
// figures, oldest first.
void handleBatteryHistory() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  doc["ok"] = true;
  JsonArray samples = doc["samples"].to<JsonArray>();
  uint8_t count = batteryHistory.count;
  for (uint8_t k = 0; k < count && k < 49; k++) {
    uint8_t i = count < 49 ? k : (uint8_t)((batteryHistory.next + k) % 49);
    JsonObject sample = samples.add<JsonObject>();
    sample["epoch"] = batteryHistory.samples[i].epoch;
    sample["percent"] = roundf(batteryHistory.samples[i].percent * 100.0f) / 100.0f;
  }
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}
