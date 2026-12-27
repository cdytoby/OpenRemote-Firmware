#include "web/sd_browser_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WebServer.h>

#include "backup/backup_job.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"
#include "storage/sd_tree.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

/* ------------------------------------------------------------------------
   SD card browser

   A real file manager over HTTP: list, download, upload, copy, move, rename,
   create and delete, applied to the card immediately rather than staged for a
   sync. It exists because everything else in WebConfig is a curated view of
   the card, and when something is wrong in a way those views do not cover -
   a stray file, a folder that should not be there, a config to pull off and
   inspect - the only alternative was pulling the card out.

   It is deliberately unguarded beyond path safety: this can delete
   runtime.json, the IR database or the whole of /www, and that is the point of
   having it. WebConfig labels it as dangerous and asks before anything
   destructive.

   The one rule enforced here is that a path is absolute and contains no "..".
   Everything reachable is on the card by construction, so traversal is the
   only way out of it.
   ------------------------------------------------------------------------ */
static bool sdBrowserPathOk(const String &path) {
  if (path.length() < 1 || path.length() > 190) return false;
  if (path[0] != '/') return false;
  if (path.indexOf("..") >= 0) return false;
  return true;
}

/*
  Paths the browser may never remove or move, enforced here rather than in the
  page.

  A warning is not a guard: it relies on the user reading it, and on WebConfig
  being the only thing that ever calls these endpoints. Neither holds. So the
  refusal lives in the firmware, and the UI mirrors it purely as a courtesy.

  The list is deliberately short - only what leaves the remote unable to
  recover by itself:

    /config             the runtime configuration folder
    /config/runtime.json  every device, activity, macro and page
    /config/settings.json, credentials.json, bluetooth.json  the settings
    /www                the folder WebConfig is served from
    /www/index.html     WebConfig itself - delete it and the page that would
                        let you put it back is the page you just deleted

  Everything else stays deletable, including /irdb and the backups: those cost
  a re-copy, not a dead remote, and being able to clear them is most of why a
  file browser is useful. Copying a protected path is fine, since it leaves the
  original where it is. Replacing one by upload is fine too - that is how a
  WebConfig update works.
*/
static bool sdBrowserProtectedPath(const String &path) {
  static const char *protectedPaths[] = {
    "/config", "/config/runtime.json", "/config/settings.json",
    "/config/credentials.json", "/config/bluetooth.json", "/www", "/www/index.html"
  };
  String lower = path;
  lower.toLowerCase();
  if (lower.length() > 1 && lower.endsWith("/")) lower.remove(lower.length() - 1);
  for (const char *candidate : protectedPaths) {
    if (lower == candidate) return true;
    // An ancestor too: deleting a folder takes everything under it with it, so
    // refusing /config while allowing whatever might one day contain it would
    // be a guard with a hole in it. Nothing sits above these today except the
    // card root, which is refused separately - this keeps that true if the
    // list ever grows a deeper path.
    if (String(candidate).startsWith(lower + "/")) return true;
  }
  return false;
}

static bool sdBrowserRejectProtected(const String &path, const char *verb) {
  if (!sdBrowserProtectedPath(path)) return false;
  Serial.printf("SD browser: refused to %s protected path %s\n", verb, path.c_str());
  sendJson(403, String("{\"ok\":false,\"protected\":true,\"error\":\"") + path +
                " is required for the remote to work and cannot be " + verb +
                ". Copy it or replace it by uploading over it instead.\"}");
  return true;
}

static bool sdBrowserReject(const String &path) {
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return true;
  }
  if (!sdBrowserPathOk(path)) {
    sendJson(400, "{\"ok\":false,\"error\":\"That path is not allowed\"}");
    return true;
  }
  return false;
}

// Like copySdTree() but without the backup exclusions - the browser is allowed
// to copy anything the user points it at, including /irdb and /backups.
static bool copySdTreeRaw(const String &sourcePath, const String &destinationPath) {
  File source = SD.open(sourcePath);
  if (!source) return false;
  if (!source.isDirectory()) {
    source.close();
    return copySdFile(sourcePath, destinationPath);
  }
  if (!SD.exists(destinationPath) && !SD.mkdir(destinationPath)) {
    source.close();
    return false;
  }
  bool ok = true;
  while (true) {
    File entry = source.openNextFile();
    if (!entry) break;
    String entryPath = entry.path();
    String name = entryPath.substring(entryPath.lastIndexOf('/') + 1);
    entry.close();
    if (!name.length()) continue;
    ok = copySdTreeRaw(entryPath, destinationPath + "/" + name) && ok;
    serviceUiDuringLongHttpTransfer();
  }
  source.close();
  return ok;
}

void handleSdBrowseList() {
  if (sdBusyWithBackupJob()) {
    sendJson(409, "{\"ok\":false,\"busy\":true,\"error\":\"The remote is writing a backup\"}");
    return;
  }
  if (!requestAuthorized()) { sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}"); return; }
  String path = webServer.arg("path");
  if (!path.length()) path = "/";
  if (sdBrowserReject(path)) return;
  File root = SD.open(path);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    sendJson(404, "{\"ok\":false,\"error\":\"No such folder\"}");
    return;
  }
  JsonDocument doc(&psramJsonAllocator);
  doc["ok"] = true;
  doc["path"] = path;
  JsonArray entries = doc["entries"].to<JsonArray>();
  // Capped because /irdb/details on an older card holds thousands of files and
  // neither the JSON nor the browser table is worth building at that size.
  const uint16_t maxEntries = 400;
  uint16_t shown = 0, total = 0;
  while (true) {
    File entry = root.openNextFile();
    if (!entry) break;
    total++;
    if (shown < maxEntries) {
      String entryPath = entry.path();
      JsonObject row = entries.add<JsonObject>();
      row["name"] = entryPath.substring(entryPath.lastIndexOf('/') + 1);
      row["dir"] = entry.isDirectory();
      row["size"] = (double)(entry.isDirectory() ? 0 : entry.size());
      shown++;
    }
    entry.close();
    if ((total % 64) == 0) serviceUiDuringLongHttpTransfer();
  }
  root.close();
  doc["shown"] = shown;
  doc["total"] = total;
  // So the page can mark them rather than discovering the refusal on click.
  for (JsonObject row : entries) {
    String childPath = path == "/" ? String("/") + (const char *)row["name"]
                                   : path + "/" + (const char *)row["name"];
    if (sdBrowserProtectedPath(childPath)) row["protected"] = true;
  }
  doc["freeBytes"] = (double)(SD.totalBytes() - SD.usedBytes());
  doc["totalBytes"] = (double)SD.totalBytes();
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

/*
  Recursive size of a folder, in one request.

  The browser could add up what /api/sd/browse returns, but only for one level:
  finding the size of /backups would mean a request per subfolder, and the card
  is full of trees the browser has no reason to walk. Done here it is a single
  directory traversal with no file reads at all.

  Behind a button rather than shown for every row, because on a folder like
  /irdb it is still a walk, and most of the time nobody is asking.
*/
static void sdBrowseMeasure(const String &path, uint64_t &bytes, uint32_t &files, uint32_t &folders) {
  File root = SD.open(path);
  if (!root) return;
  if (!root.isDirectory()) {
    bytes += (uint64_t)root.size();
    files++;
    root.close();
    return;
  }
  while (true) {
    File entry = root.openNextFile();
    if (!entry) break;
    String childPath = entry.path();
    bool directory = entry.isDirectory();
    uint64_t size = directory ? 0 : (uint64_t)entry.size();
    entry.close();
    if (directory) {
      folders++;
      sdBrowseMeasure(childPath, bytes, files, folders);
      serviceUiDuringLongHttpTransfer();
    } else {
      bytes += size;
      files++;
    }
  }
  root.close();
}

void handleSdBrowseSize() {
  if (sdBusyWithBackupJob()) {
    sendJson(409, "{\"ok\":false,\"busy\":true,\"error\":\"The remote is writing a backup\"}");
    return;
  }
  if (!requestAuthorized()) { sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}"); return; }
  String path = webServer.arg("path");
  if (sdBrowserReject(path)) return;
  if (!SD.exists(path)) { sendJson(404, "{\"ok\":false,\"error\":\"No such folder\"}"); return; }
  uint64_t bytes = 0;
  uint32_t files = 0, folders = 0;
  unsigned long startedMs = millis();
  sdBrowseMeasure(path, bytes, files, folders);
  Serial.printf("SD browser: measured %s = %.2f MB in %lu file(s), %lums\n",
                path.c_str(), bytes / 1048576.0, (unsigned long)files,
                (unsigned long)(millis() - startedMs));
  String body = String("{\"ok\":true,\"bytes\":") + String((double)bytes, 0) +
                ",\"files\":" + String((unsigned long)files) +
                ",\"folders\":" + String((unsigned long)folders) + "}";
  sendJson(200, body);
}

void handleSdBrowseDownload() {
  if (sdBusyWithBackupJob()) {
    sendJson(409, "{\"ok\":false,\"busy\":true,\"error\":\"The remote is writing a backup\"}");
    return;
  }
  if (!requestAuthorized()) { sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}"); return; }
  String path = webServer.arg("path");
  if (sdBrowserReject(path)) return;
  File file = SD.open(path, FILE_READ);
  if (!file || file.isDirectory()) {
    if (file) file.close();
    sendJson(404, "{\"ok\":false,\"error\":\"No such file\"}");
    return;
  }
  String name = path.substring(path.lastIndexOf('/') + 1);
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.sendHeader("Content-Disposition", String("attachment; filename=\"") + name + "\"");
  webServer.streamFile(file, "application/octet-stream");
  file.close();
}

void handleSdBrowseMkdir() {
  if (!requestAuthorized()) { sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}"); return; }
  JsonDocument doc;
  deserializeJson(doc, webServer.arg("plain"));
  String path = doc["path"] | "";
  if (sdBrowserReject(path)) return;
  if (SD.exists(path)) { sendJson(409, "{\"ok\":false,\"error\":\"That name is already taken\"}"); return; }
  bool ok = SD.mkdir(path);
  Serial.printf("SD browser: mkdir %s %s\n", path.c_str(), ok ? "ok" : "FAILED");
  sendJson(ok ? 200 : 500, ok ? "{\"ok\":true}"
                              : "{\"ok\":false,\"error\":\"Could not create that folder\"}");
}

void handleSdBrowseRename() {
  if (!requestAuthorized()) { sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}"); return; }
  JsonDocument doc;
  deserializeJson(doc, webServer.arg("plain"));
  String from = doc["from"] | "";
  String to = doc["to"] | "";
  if (sdBrowserReject(from) || sdBrowserReject(to)) return;
  // A rename is also how the browser moves things, so this covers Cut as well
  // as Rename - both would take the path out from under the firmware.
  if (sdBrowserRejectProtected(from, "moved or renamed")) return;
  if (!SD.exists(from)) { sendJson(404, "{\"ok\":false,\"error\":\"No such file or folder\"}"); return; }
  if (SD.exists(to)) { sendJson(409, "{\"ok\":false,\"error\":\"That name is already taken\"}"); return; }
  // Works for a folder as well as a file, and moves rather than copies when
  // the destination is elsewhere on the same card.
  bool ok = SD.rename(from, to);
  Serial.printf("SD browser: rename %s -> %s %s\n", from.c_str(), to.c_str(), ok ? "ok" : "FAILED");
  sendJson(ok ? 200 : 500, ok ? "{\"ok\":true}"
                              : "{\"ok\":false,\"error\":\"Could not rename that\"}");
}

void handleSdBrowseCopy() {
  if (!requestAuthorized()) { sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}"); return; }
  JsonDocument doc;
  deserializeJson(doc, webServer.arg("plain"));
  String from = doc["from"] | "";
  String to = doc["to"] | "";
  if (sdBrowserReject(from) || sdBrowserReject(to)) return;
  if (!SD.exists(from)) { sendJson(404, "{\"ok\":false,\"error\":\"No such file or folder\"}"); return; }
  if (SD.exists(to)) { sendJson(409, "{\"ok\":false,\"error\":\"That name is already taken\"}"); return; }
  // Copying a folder into itself would recurse until the card filled.
  if (to.startsWith(from + "/")) {
    sendJson(400, "{\"ok\":false,\"error\":\"Cannot copy a folder into itself\"}");
    return;
  }
  bool ok = copySdTreeRaw(from, to);
  Serial.printf("SD browser: copy %s -> %s %s\n", from.c_str(), to.c_str(), ok ? "ok" : "FAILED");
  sendJson(ok ? 200 : 500, ok ? "{\"ok\":true}"
                              : "{\"ok\":false,\"error\":\"Could not copy that\"}");
}

void handleSdBrowseDelete() {
  if (!requestAuthorized()) { sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}"); return; }
  JsonDocument doc;
  deserializeJson(doc, webServer.arg("plain"));
  String path = doc["path"] | "";
  if (sdBrowserReject(path)) return;
  if (path == "/") { sendJson(400, "{\"ok\":false,\"error\":\"Refusing to delete the card root\"}"); return; }
  if (sdBrowserRejectProtected(path, "deleted")) return;
  if (!SD.exists(path)) { sendJson(404, "{\"ok\":false,\"error\":\"No such file or folder\"}"); return; }
  File probe = SD.open(path);
  bool directory = probe && probe.isDirectory();
  if (probe) probe.close();
  bool ok;
  if (directory) {
    deleteSdTree(path);
    ok = !SD.exists(path);
  } else {
    ok = SD.remove(path);
  }
  Serial.printf("SD browser: delete %s %s %s\n", directory ? "folder" : "file",
                path.c_str(), ok ? "ok" : "FAILED");
  sendJson(ok ? 200 : 500, ok ? "{\"ok\":true}"
                              : "{\"ok\":false,\"error\":\"Could not delete that\"}");
}

static File sdBrowserUploadFile;
static String sdBrowserUploadTarget;
bool sdBrowserUploadOk = false;

void handleSdBrowseUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    String target = webServer.arg("path");
    sdBrowserUploadOk = requestAuthorized() && sdReady && sdBrowserPathOk(target);
    sdBrowserUploadTarget = sdBrowserUploadOk ? target : "";
    SD.remove("/tmp/sdbrowse.upload");
    if (sdBrowserUploadOk) sdBrowserUploadFile = SD.open("/tmp/sdbrowse.upload", FILE_WRITE);
    sdBrowserUploadOk = sdBrowserUploadOk && (bool)sdBrowserUploadFile;
    Serial.printf("SD browser upload: %s ok=%d\n", target.c_str(), (int)sdBrowserUploadOk);
  } else if (upload.status == UPLOAD_FILE_WRITE && sdBrowserUploadOk) {
    sdBrowserUploadOk = writeUploadChunkToSd(sdBrowserUploadFile, upload.totalSize,
                                             upload.buf, upload.currentSize);
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (sdBrowserUploadFile) sdBrowserUploadFile.close();
    if (sdBrowserUploadOk) {
      SD.remove(sdBrowserUploadTarget);
      sdBrowserUploadOk = SD.rename("/tmp/sdbrowse.upload", sdBrowserUploadTarget);
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (sdBrowserUploadFile) sdBrowserUploadFile.close();
    SD.remove("/tmp/sdbrowse.upload");
    sdBrowserUploadOk = false;
  }
}
