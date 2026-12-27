#include "web/runtime_config_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>

#include "backup/backup_job.h"
#include "core/version.h"
#include "infrared/ir_device_files.h"
#include "model/runtime_config.h"
#include "settings/settings_store.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"
#include "storage/sd_files.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

static File runtimeConfigUploadFile;
static bool runtimeConfigUploadStarted = false;
static bool runtimeConfigUploadOk = false;
static size_t runtimeConfigUploadBytes = 0;
static String runtimeConfigUploadError;

static bool rawBufferContainsKey(const uint8_t *data, size_t size, const char *key) {
  size_t keyLength = strlen(key);
  if (!data || size < keyLength) return false;
  for (size_t i = 0; i + keyLength <= size; i++) {
    if (data[i] == (uint8_t)key[0] && memcmp(data + i, key, keyLength) == 0) return true;
  }
  return false;
}

// Validating the upload used to deserialize the entire document into a
// JsonDocument just to confirm three top-level arrays existed. ArduinoJson's
// in-memory representation of a multi-megabyte config runs several times the
// size of its text, so a large-but-perfectly-valid runtime.json could exhaust
// the 8 MB PSRAM and come back as "Invalid runtime JSON: NoMemory" - reported
// to the user only as a generic "sync failed" - and the parse itself never
// yields, putting a long single-shot allocation-heavy operation on the same
// core as the Wi-Fi stack right before the HTTP response has to be sent.
// A filtered parse validates exactly the same syntax while materialising
// nothing, and the three required sections are confirmed against the raw text
// instead, so validation cost no longer scales with configuration size.
bool runtimeConfigFileLooksValid(const char *path, String &errorText) {
  File file = SD.open(path, FILE_READ);
  if (!file) {
    errorText = "Could not open uploaded runtime config";
    return false;
  }
  size_t rawSize = 0;
  uint32_t startedMs = millis();
  uint8_t *raw = readSdFileToPsramBuffer(file, rawSize);
  file.close();
  if (!raw) {
    errorText = "Could not read uploaded runtime config";
    Serial.printf("Runtime validate: PSRAM buffer alloc failed (largest free block %u)\n",
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
    return false;
  }

  JsonDocument filter;
  filter.to<JsonObject>();  // empty object: check syntax, keep nothing
  JsonDocument doc(&psramJsonAllocator);
  DeserializationError parseError =
    deserializeJson(doc, raw, rawSize, DeserializationOption::Filter(filter));
  if (parseError) {
    Serial.printf("Runtime validate: parse failed (%s) size=%u\n",
                  parseError.c_str(), (unsigned)rawSize);
    free(raw);
    errorText = String("Invalid runtime JSON: ") + parseError.c_str();
    return false;
  }

  bool hasSections = rawBufferContainsKey(raw, rawSize, "\"devices\"") &&
                     rawBufferContainsKey(raw, rawSize, "\"activities\"") &&
                     rawBufferContainsKey(raw, rawSize, "\"pages\"");
  Serial.printf("Runtime validate: ok size=%u took=%ums heapFree=%u psramFree=%u\n",
                (unsigned)rawSize, (unsigned)(millis() - startedMs),
                (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
  free(raw);
  if (!hasSections) {
    errorText = "Runtime config is missing devices, activities or pages";
    return false;
  }
  return true;
}

bool commitRuntimeConfigTemp(String &errorText) {
  if (SD.exists(RUNTIME_CONFIG_BACKUP_PATH) &&
      !SD.remove(RUNTIME_CONFIG_BACKUP_PATH)) {
    errorText = "Could not replace the previous runtime rollback file";
    return false;
  }

  bool hadCurrentConfig = SD.exists(RUNTIME_CONFIG_PATH);
  if (hadCurrentConfig &&
      !SD.rename(RUNTIME_CONFIG_PATH, RUNTIME_CONFIG_BACKUP_PATH)) {
    errorText = "Could not preserve the current runtime config";
    return false;
  }
  if (!SD.rename(RUNTIME_CONFIG_UPLOAD_PATH, RUNTIME_CONFIG_PATH)) {
    if (hadCurrentConfig) {
      SD.rename(RUNTIME_CONFIG_BACKUP_PATH, RUNTIME_CONFIG_PATH);
    }
    errorText = "Could not install the uploaded runtime config";
    return false;
  }
  runtimeReloadCanRollback = hadCurrentConfig;
  return true;
}

void scheduleRuntimeReloadAfterSync() {
  pendingRuntimeReload = true;
  // Let the JSON response fully leave the TCP stack before parsing the new
  // model and rebuilding LVGL objects from SD.
  runtimeReloadAfterMs = millis() + 1200UL;
}

void handleRuntimeConfigUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    webConfigTransferCancelRequested = false;
    webConfigTransferActive = true;
    runtimeConfigUploadStarted = true;
    Serial.printf("Runtime sync: upload starting heapFree=%u psramFree=%u\n",
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    runtimeConfigUploadOk = requestAuthorized() && sdReady;
    runtimeConfigUploadBytes = 0;
    runtimeConfigUploadError = runtimeConfigUploadOk ? "" :
      (sdReady ? "Not authorized" : "SD card unavailable");
    if (runtimeConfigUploadFile) runtimeConfigUploadFile.close();
    SD.remove(RUNTIME_CONFIG_UPLOAD_PATH);
    if (runtimeConfigUploadOk) {
      runtimeConfigUploadFile = SD.open(RUNTIME_CONFIG_UPLOAD_PATH, FILE_WRITE);
      runtimeConfigUploadOk = (bool)runtimeConfigUploadFile;
      if (!runtimeConfigUploadOk) {
        runtimeConfigUploadError = "Could not open temporary runtime config";
      }
    }
  } else if (upload.status == UPLOAD_FILE_WRITE && runtimeConfigUploadOk) {
    if (webConfigTransferCancelRequested) {
      if (runtimeConfigUploadFile) runtimeConfigUploadFile.close();
      SD.remove(RUNTIME_CONFIG_UPLOAD_PATH);
      runtimeConfigUploadOk = false;
      runtimeConfigUploadError = "Runtime sync cancelled";
      webServer.client().stop();
      webConfigTransferActive = false;
      return;
    }
    // Was 2 MB, which a real configuration outgrew: runtime.json carries
    // embedded icon/theme image data, and a fully populated remote now sends
    // well over that, so every sync was rejected part-way through and
    // reported only as a generic failure at the end. Raised to 6 MB - the
    // ceiling that matters is PSRAM during validation, and both
    // readSdFileToPsramBuffer() and deserializeJson() already fail cleanly
    // (nullptr / NoMemory) rather than crashing if a file really is too big.
    static const size_t MAX_RUNTIME_UPLOAD_BYTES = 6UL * 1024UL * 1024UL;
    if (runtimeConfigUploadBytes + upload.currentSize > MAX_RUNTIME_UPLOAD_BYTES) {
      runtimeConfigUploadOk = false;
      runtimeConfigUploadError = "Runtime config is larger than 6 MB";
    } else if (runtimeConfigUploadFile.write(upload.buf, upload.currentSize) !=
               upload.currentSize) {
      runtimeConfigUploadOk = false;
      runtimeConfigUploadError = "SD write failed during runtime sync";
    } else {
      runtimeConfigUploadBytes += upload.currentSize;
    }
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (runtimeConfigUploadFile) runtimeConfigUploadFile.close();
    if (!runtimeConfigUploadBytes && runtimeConfigUploadOk) {
      runtimeConfigUploadOk = false;
      runtimeConfigUploadError = "Runtime config upload was empty";
    }
    if (runtimeConfigUploadOk) {
      runtimeConfigUploadOk = runtimeConfigFileLooksValid(
        RUNTIME_CONFIG_UPLOAD_PATH, runtimeConfigUploadError);
    }
    if (runtimeConfigUploadOk) {
      runtimeConfigUploadOk = commitRuntimeConfigTemp(runtimeConfigUploadError);
    }
    if (!runtimeConfigUploadOk) SD.remove(RUNTIME_CONFIG_UPLOAD_PATH);
    Serial.printf("Runtime sync: %s received=%u %s\n",
                  runtimeConfigUploadOk ? "committed" : "FAILED",
                  (unsigned)runtimeConfigUploadBytes,
                  runtimeConfigUploadOk ? "" : runtimeConfigUploadError.c_str());
    webConfigTransferActive = false;
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (runtimeConfigUploadFile) runtimeConfigUploadFile.close();
    SD.remove(RUNTIME_CONFIG_UPLOAD_PATH);
    runtimeConfigUploadOk = false;
    runtimeConfigUploadError = "Runtime config upload was interrupted";
    Serial.printf("Runtime sync: ABORTED after %u byte(s)\n",
                  (unsigned)runtimeConfigUploadBytes);
    webConfigTransferActive = false;
  }
}

void handleRuntimeConfigUpload() {
  if (runtimeConfigUploadStarted) {
    bool ok = runtimeConfigUploadOk;
    String response = ok
      ? String("{\"ok\":true,\"firmwareVersion\":\"") +
          OPENREMOTE_VERSION_TEXT + "\",\"bytes\":" +
          String(runtimeConfigUploadBytes) + "}"
      : String("{\"ok\":false,\"error\":\"") +
          runtimeConfigUploadError + "\"}";
    sendJson(ok ? 200 : 400, response);
    runtimeConfigUploadStarted = false;
    if (ok) scheduleRuntimeReloadAfterSync();
    return;
  }

  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }

  JsonDocument doc(&psramJsonAllocator);
  DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
  if (error) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid JSON\"}");
    return;
  }

  JsonArray savedDevices = doc["devices"].as<JsonArray>();
  for (int index = (int)savedDevices.size() - 1; index >= 0; index--) {
    if (savedDevices[index]["fileBacked"] | false) savedDevices.remove(index);
  }
  SD.remove(RUNTIME_CONFIG_UPLOAD_PATH);
  File file = SD.open(RUNTIME_CONFIG_UPLOAD_PATH, FILE_WRITE);
  size_t expected = measureJson(doc);
  size_t written = file ? serializeJson(doc, file) : 0;
  if (file) file.close();
  String commitError;
  if (!written || written != expected ||
      !commitRuntimeConfigTemp(commitError)) {
    SD.remove(RUNTIME_CONFIG_UPLOAD_PATH);
    sendJson(500, String("{\"ok\":false,\"error\":\"") +
      (commitError.length() ? commitError : "Could not write runtime config") + "\"}");
    return;
  }
  sendJson(200, String("{\"ok\":true,\"firmwareVersion\":\"") + OPENREMOTE_VERSION_TEXT + "\"}");
  scheduleRuntimeReloadAfterSync();
}

void handleRuntimeConfigDownload() {
  if (sdBusyWithBackupJob()) {
    sendJson(409, "{\"ok\":false,\"busy\":true,\"error\":\"The remote is writing a backup\"}");
    return;
  }
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  JsonDocument doc(&psramJsonAllocator);
  if (SD.exists(RUNTIME_CONFIG_PATH)) {
    File file = SD.open(RUNTIME_CONFIG_PATH, FILE_READ);
    size_t rawSize = 0;
    uint8_t *raw = readSdFileToPsramBuffer(file, rawSize);
    file.close();
    if (!raw) {
      sendJson(500, "{\"ok\":false,\"error\":\"Could not read runtime configuration\"}");
      return;
    }
    DeserializationError error = deserializeJson(doc, raw, rawSize);
    free(raw);
    if (error) {
      sendJson(500, "{\"ok\":false,\"error\":\"Runtime configuration is invalid\"}");
      return;
    }
  } else {
    doc["ok"] = true;
    doc["schemaVersion"] = 1;
    doc["activities"].to<JsonArray>();
    doc["macros"].to<JsonArray>();
  }
  composeSettings(doc, false);
  JsonArray configDevices = doc["devices"].as<JsonArray>();
  if (configDevices.isNull()) configDevices = doc["devices"].to<JsonArray>();
  appendIrDeviceFileSummaries(configDevices);
  size_t responseSize = measureJson(doc);
  uint8_t *response = static_cast<uint8_t *>(
    psramFound() ? ps_malloc(responseSize + 1) : malloc(responseSize + 1));
  if (!response) {
    sendJson(503, "{\"ok\":false,\"error\":\"Not enough memory to send runtime configuration\"}");
    return;
  }
  size_t written = serializeJson(doc, reinterpret_cast<char *>(response),
                                 responseSize + 1);
  if (written != responseSize) {
    free(response);
    sendJson(500, "{\"ok\":false,\"error\":\"Could not serialize runtime configuration\"}");
    return;
  }

  webServer.sendHeader("Cache-Control", "no-store");
  webServer.setContentLength(written);
  webServer.send(200, "application/json", "");
  WiFiClient client = webServer.client();
  size_t sent = 0;
  unsigned long lastProgressMs = millis();
  webConfigTransferCancelRequested = false;
  webConfigTransferActive = true;
  while (!webConfigTransferCancelRequested && client.connected() && sent < written) {
    size_t chunk = min((size_t)1024, written - sent);
    size_t count = client.write(response + sent, chunk);
    if (count) {
      sent += count;
      lastProgressMs = millis();
    } else if (millis() - lastProgressMs > 2000UL) {
      break;
    }
    serviceUiDuringLongHttpTransfer();
  }
  if (webConfigTransferCancelRequested) client.stop();
  webConfigTransferActive = false;
  free(response);
  Serial.printf("Runtime API: %u/%u bytes sent\n", (unsigned)sent,
                (unsigned)written);
}
