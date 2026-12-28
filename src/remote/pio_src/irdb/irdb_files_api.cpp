#include "irdb/irdb_files_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>

#include "irdb/irdb_metadata.h"
#include "storage/sd_card.h"
#include "storage/sd_tree.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

static const size_t IRDB_STREAM_CHUNK_BYTES = 1024;

bool irdbUploadOk = false;

static File irdbUploadFile;

void handleIrdbDownload() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady || !SD.exists(IRDB_PATH)) {
    sendJson(404, "{\"ok\":false,\"error\":\"Copy OpenRemote.irdb to /irdb/OpenRemote.irdb\"}");
    return;
  }
  File file = SD.open(IRDB_PATH, FILE_READ);
  if (!file) {
    sendJson(500, "{\"ok\":false,\"error\":\"Could not open OpenRemote.irdb\"}");
    return;
  }
  size_t total = file.size();
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader("Content-Disposition", "inline; filename=OpenRemote.irdb");
  webServer.setContentLength(total);
  webServer.send(200, "application/vnd.sqlite3", "");
  WiFiClient client = webServer.client();
  uint8_t buffer[IRDB_STREAM_CHUNK_BYTES];
  size_t sent = 0;
  unsigned long lastLogMs = millis();
  while (client.connected() && file.available()) {
    size_t n = file.read(buffer, sizeof(buffer));
    if (!n) break;
    size_t written = client.write(buffer, n);
    sent += written;
    if (written != n) {
      Serial.println("IRDB stream: client write short");
      break;
    }
    unsigned long now = millis();
    if (now - lastLogMs >= 2000UL) {
      lastLogMs = now;
      Serial.printf("IRDB stream: %u/%u KB\n",
                    (unsigned)(sent / 1024U), (unsigned)(total / 1024U));
    }
    delay(1);
  }
  client.flush();
  file.close();
  Serial.printf("IRDB stream: sent %u/%u bytes\n", (unsigned)sent, (unsigned)total);
}

/*
  Removes the infrared database from the SD card.

  It is the one thing on the card that is both enormous and entirely
  replaceable - Studio rebuilds it on demand - so being able to reclaim the
  space without pulling the card out is worth an endpoint. Deliberately narrow:
  it removes the database and the older separate index files and touches
  nothing else, so a mistaken press costs a re-copy, never a configuration.
*/
void handleIrdbDelete() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  uint64_t freed = 0;
  File probe = SD.open(IRDB_PATH, FILE_READ);
  if (probe) { freed = (uint64_t)probe.size(); probe.close(); }
  bool removed = SD.exists(IRDB_PATH) && SD.remove(IRDB_PATH);
  // The rollback copy goes with it. Leaving it behind frees only half the
  // space "Remove from SD card" implies, and a rollback for a database that is
  // no longer installed protects nothing.
  if (SD.exists(IRDB_ROLLBACK_PATH)) {
    File rollback = SD.open(IRDB_ROLLBACK_PATH, FILE_READ);
    if (rollback) { freed += (uint64_t)rollback.size(); rollback.close(); }
    SD.remove(IRDB_ROLLBACK_PATH);
  }
  // The older separate-file form, if this card still carries it.
  if (SD.exists(IRDB_SEARCH_INDEX_PATH)) SD.remove(IRDB_SEARCH_INDEX_PATH);
  if (SD.exists(IRDB_DETAIL_DIR)) deleteSdTree(IRDB_DETAIL_DIR);
  if (SD.exists(IRDB_MANIFEST_PATH)) SD.remove(IRDB_MANIFEST_PATH);
  if (SD.exists(IRDB_ALT_MANIFEST_PATH)) SD.remove(IRDB_ALT_MANIFEST_PATH);
  loadIrdbMetadata();
  JsonDocument doc;
  doc["ok"] = removed;
  doc["freedBytes"] = (double)freed;
  if (!removed) doc["error"] = "No IR database was installed";
  String body;
  serializeJson(doc, body);
  sendJson(removed ? 200 : 404, body);
  Serial.printf("IRDB delete: %s, %.1f MB freed\n",
                removed ? "removed" : "nothing to remove", freed / 1048576.0);
}

void handleIrdbUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    irdbUploadOk = requestAuthorized() && sdReady && upload.filename.endsWith(".irdb");
    SD.remove("/tmp/OpenRemote.upload.irdb");
    if (irdbUploadOk) irdbUploadFile = SD.open("/tmp/OpenRemote.upload.irdb", FILE_WRITE);
    irdbUploadOk = irdbUploadOk && (bool)irdbUploadFile;
    Serial.printf("IRDB upload: %s\n", upload.filename.c_str());
  } else if (upload.status == UPLOAD_FILE_WRITE && irdbUploadOk) {
    irdbUploadOk = writeUploadChunkToSd(irdbUploadFile, upload.totalSize, upload.buf, upload.currentSize);
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (irdbUploadFile) irdbUploadFile.close();
    if (irdbUploadOk) {
      rollbackExistingIrdb();
      irdbUploadOk = SD.rename("/tmp/OpenRemote.upload.irdb", IRDB_PATH);
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (irdbUploadFile) irdbUploadFile.close();
    SD.remove("/tmp/OpenRemote.upload.irdb");
    irdbUploadOk = false;
  }
}
