#include "web/backup_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WebServer.h>

#include "backup/backup_job.h"
#include "backup/backup_list.h"
#include "backup/backup_restore.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"
#include "storage/sd_files.h"
#include "storage/sd_tree.h"
#include "ui/backup_progress.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

static File backupUploadFile;
String backupUploadPath;
bool backupUploadOk = false;

void handleBackupList() {
  if (sdBusyWithBackupJob()) {
    sendJson(409, "{\"ok\":false,\"busy\":true,\"error\":\"The remote is writing a backup\"}");
    return;
  }
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc(&psramJsonAllocator);
  doc["ok"] = true;
  JsonArray files = doc["files"].to<JsonArray>();
  File root = SD.open("/backups");
  if (root && root.isDirectory()) {
    while (true) {
      File entry = root.openNextFile();
      if (!entry) break;
      if (!entry.isDirectory()) {
        String path = entry.path();
        String name = path.substring(path.lastIndexOf('/') + 1);
        String lowerName = name;
        lowerName.toLowerCase();
        if (lowerName.endsWith(".json") || lowerName.endsWith(".ir")) {
          /*
            Same trap as the LCD list: reading multi-megabyte backups whole,
            to recover a handful of short fields at the top, and silently
            dropping any file too large to allocate. The head gives category
            and exportedAt for anything either writer produced; counts are a
            nested object and only worth a full parse on a file small enough
            that reading it costs nothing.
          */
          // 1536, not 768: counts ends around byte 300 in a real backup, and
          // the margin means a field added ahead of it cannot silently push it
          // out of the window and take the numbers back to zero.
          char head[1536];
          readFileHead(entry, head, sizeof(head));
          char headCategory[40] = "";
          char headExportedAt[48] = "";
          bool fromHead = backupHeadValue(head, "category", headCategory, sizeof(headCategory)) &&
                          backupHeadValue(head, "exportedAt", headExportedAt, sizeof(headExportedAt));
          size_t entrySize = (size_t)entry.size();
          bool wantFullParse = !fromHead || entrySize < 512UL * 1024UL;
          JsonDocument filter;
          filter["category"] = true;
          filter["exportedAt"] = true;
          filter["appVersion"] = true;
          filter["counts"] = true;
          filter["count"] = true;
          size_t rawSize = 0;
          entry.seek(0);
          uint8_t *raw = wantFullParse ? readSdFileToPsramBuffer(entry, rawSize) : nullptr;
          JsonDocument summary(&psramJsonAllocator);
          DeserializationError error = raw
            ? deserializeJson(summary, raw, rawSize, DeserializationOption::Filter(filter))
            : DeserializationError::EmptyInput;
          if (raw) free(raw);
          // The head wins when the file was too large to parse; the parse wins
          // when it ran, because it also carries the counts.
          bool parsed = raw && !error;
          const char *category = parsed ? (summary["category"] | "") : headCategory;
          const char *exportedAt = parsed ? (summary["exportedAt"] | "") : headExportedAt;
          bool usable = parsed || fromHead;
          bool isFull = strcmp(category, "full-backup") == 0;
          if (usable && (isFull || backupCategoryIsRestorable(category))) {
            JsonObject item = files.add<JsonObject>();
            item["name"] = name;
            item["size"] = entry.size();
            item["exportedAt"] = exportedAt;
            item["appVersion"] = parsed ? (summary["appVersion"] | "") : "";
            item["category"] = category;
            // From the parse when it ran, from the head when it did not.
            JsonObjectConst counts = summary["counts"];
            item["devices"]    = parsed ? (counts["devices"]    | 0) : (int)backupHeadNumber(head, "\"counts\"", "devices");
            item["learned"]    = parsed ? (counts["learned"]    | 0) : (int)backupHeadNumber(head, "\"counts\"", "learned");
            item["activities"] = parsed ? (counts["activities"] | 0) : (int)backupHeadNumber(head, "\"counts\"", "activities");
            item["macros"]     = parsed ? (counts["macros"]     | 0) : (int)backupHeadNumber(head, "\"counts\"", "macros");
            item["icons"]      = parsed ? (counts["icons"]      | 0) : (int)backupHeadNumber(head, "\"counts\"", "icons");
            item["themes"]     = parsed ? (counts["themes"]     | 0) : (int)backupHeadNumber(head, "\"counts\"", "themes");
            item["widgets"]    = parsed ? (counts["widgets"]    | 0) : (int)backupHeadNumber(head, "\"counts\"", "widgets");
            // A category export has no per-category counts block, just one
            // total, so report it against its own category.
            if (!isFull) {
              const char *key = (strcmp(category, "learned-device") == 0 ||
                                 strcmp(category, "device") == 0) ? "learned" : category;
              long total = parsed ? (long)(summary["count"] | 1) : backupHeadNumber(head, nullptr, "count");
              if (item[key].is<int>()) item[key] = (int)(total ? total : 1);
            }
          }
        }
      }
      entry.close();
    }
  }
  if (root) root.close();
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

void handleBackupDownload() {
  if (sdBusyWithBackupJob()) {
    sendJson(409, "{\"ok\":false,\"busy\":true,\"error\":\"The remote is writing a backup\"}");
    return;
  }
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  String name = sanitizeBackupFileName(webServer.arg("name"));
  if (!name.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid backup filename\"}");
    return;
  }
  File file = SD.open(String("/backups/") + name, FILE_READ);
  if (!file) {
    sendJson(404, "{\"ok\":false,\"error\":\"Backup file not found\"}");
    return;
  }
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader("Content-Disposition", String("attachment; filename=\"") + name + "\"");
  webServer.streamFile(file, "application/octet-stream");
  file.close();
}

void handleBackupDelete() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  String name = sanitizeBackupFileName(webServer.arg("name"));
  String lowerName = name;
  lowerName.toLowerCase();
  // .ir as well as .json: a single-device export is named "<Device> (IR).ir"
  // and /backups accepts it on upload and applies it on restore, so refusing
  // to delete it left a file that could be put there and never taken away
  // except through the SD browser.
  if (!name.length() || !(lowerName.endsWith(".json") || lowerName.endsWith(".ir"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid backup filename\"}");
    return;
  }
  String path = String("/backups/") + name;
  if (!SD.exists(path)) {
    sendJson(404, "{\"ok\":false,\"error\":\"Backup file not found\"}");
    return;
  }
  String nativeAssets;
  File metadata = SD.open(path, FILE_READ);
  if (metadata) {
    JsonDocument filter;
    filter["nativeAssets"] = true;
    size_t rawSize = 0;
    uint8_t *raw = readSdFileToPsramBuffer(metadata, rawSize);
    JsonDocument summary(&psramJsonAllocator);
    if (raw && !deserializeJson(summary, raw, rawSize, DeserializationOption::Filter(filter))) {
      nativeAssets = summary["nativeAssets"] | "";
    }
    if (raw) free(raw);
    metadata.close();
  }
  bool removed = SD.remove(path);
  if (removed && nativeAssets.startsWith("/backups/") && nativeAssets.endsWith("_assets")) {
    deleteSdTree(nativeAssets);
  }
  sendJson(removed ? 200 : 500,
           removed ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Could not delete backup\"}");
}

void handleBackupUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    String name = sanitizeBackupFileName(upload.filename);
    bool authorized = requestAuthorized();
    backupUploadOk = authorized && sdReady && name.length();
    backupUploadPath = backupUploadOk ? String("/backups/") + name : "";
    SD.remove("/tmp/backup.upload");
    if (backupUploadOk) backupUploadFile = SD.open("/tmp/backup.upload", FILE_WRITE);
    backupUploadOk = backupUploadOk && (bool)backupUploadFile;
    // Unlike the sibling WebConfig/IRDB upload handlers, this one never
    // logged anything, so a failed "Backup All Categories... to SD Card"
    // save had no way to be diagnosed beyond WebConfig's own (previously
    // misleading, see backupAllCategories()) status text.
    Serial.printf("Backup upload: name=%s authorized=%d sdReady=%d fileOpen=%d\n",
                  upload.filename.c_str(), (int)authorized, (int)sdReady, (int)backupUploadOk);
  } else if (upload.status == UPLOAD_FILE_WRITE && backupUploadOk) {
    backupUploadOk = writeUploadChunkToSd(backupUploadFile, upload.totalSize, upload.buf, upload.currentSize);
    if (!backupUploadOk) Serial.println("Backup upload: SD write failed mid-transfer");
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (backupUploadFile) backupUploadFile.close();
    if (backupUploadOk) {
      SD.remove(backupUploadPath);
      backupUploadOk = SD.rename("/tmp/backup.upload", backupUploadPath);
      if (!backupUploadOk) {
        Serial.printf("Backup upload: rename to %s failed (totalSize=%u)\n",
                      backupUploadPath.c_str(), (unsigned)upload.totalSize);
      }
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (backupUploadFile) backupUploadFile.close();
    SD.remove("/tmp/backup.upload");
    backupUploadOk = false;
    Serial.println("Backup upload: aborted");
  }
}

/*
  Build a full backup on the remote, on request.

  createLcdFullBackup() has always existed but only the LCD menu could reach it,
  so WebConfig built its own backup in the browser instead - a different shape
  from the remote's, and one that embedded whatever an asset fetch returned. A
  missing wallpaper answered with the WebConfig page itself, HTTP 200, and 1.9 MB
  of HTML was stored as a .rgb565; three of those took one backup to 14.9 MB
  against the remote's 6.8 MB for the same configuration, past what the remote
  can parse back in ("NoMemory at byte 5876730 of 10117360").

  With this route WebConfig can ask for the remote's own backup and download it,
  so there is one format, written by one piece of code, restorable from either
  side.
*/
void handleBackupCreateApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  if (backupRequestPending || backupRequestRunning) {
    sendJson(409, "{\"ok\":false,\"error\":\"A backup is already being written\"}");
    return;
  }
  backupRequestName[0] = '\0';
  backupRequestError[0] = '\0';
  backupRequestPending = true;
  Serial.println("Backup create (WebConfig): queued for the Arduino loop");
  sendJson(202, "{\"ok\":true,\"started\":true}");
}

/*
  How far the queued backup has got. Safe to poll: it only reads state the loop
  publishes, so it answers in milliseconds while the backup is running.
*/
void handleBackupProgressApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  bool busy = backupRequestPending || backupRequestRunning || restoreRequestPending;
  doc["ok"] = true;
  doc["running"] = busy;
  doc["phase"] = busy ? lcdBackupPhase : "";
  float f = lcdBackupFraction < 0.0f ? 0.0f : (lcdBackupFraction > 1.0f ? 1.0f : lcdBackupFraction);
  doc["percent"] = busy ? (int)(f * 100.0f + 0.5f) : (backupRequestName[0] ? 100 : 0);
  doc["name"] = backupRequestName;
  doc["error"] = backupRequestError;
  doc["restarting"] = (bool)restoreNeedsRestart;
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

// Restores a backup that is already sitting on the SD card, entirely on the
// remote. WebConfig previously had to download the whole backup, rebuild its
// model in the browser and then push every byte back - regenerating and
// re-uploading each theme's 150 KB .rgb565, every custom icon and the full
// runtime.json - to restore data that had never left the card. This runs the
// same restoreLcdFullBackup() the LCD's own Backup/Restore menu uses, so an
// SD restore costs no upload at all and behaves identically either way.
void handleBackupRestoreApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  JsonDocument request;
  deserializeJson(request, webServer.arg("plain"));
  String name = request["name"] | "";
  if (!name.length()) name = webServer.arg("name");
  String clean = sanitizeBackupFileName(name);
  if (!clean.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid backup filename\"}");
    return;
  }
  if (backupRequestPending || backupRequestRunning || restoreRequestPending) {
    sendJson(409, "{\"ok\":false,\"error\":\"The remote is already busy with a backup\"}");
    return;
  }
  /*
    Queued for the Arduino loop rather than done here, for the same reasons as
    a backup: the request returns at once so /api/backups/progress can be
    polled, the progress bar is driven (the helpers ignore any core but 1), and
    the writing no longer races the loop for the SD card.
  */
  strlcpy(restoreRequestName, clean.c_str(), sizeof(restoreRequestName));
  backupRequestName[0] = '\0';
  backupRequestError[0] = '\0';
  restoreRequestPending = true;
  Serial.printf("SD restore (WebConfig): %s queued for the Arduino loop\n", clean.c_str());
  sendJson(202, "{\"ok\":true,\"started\":true}");
}
