#include "web/icon_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WebServer.h>
#include <ctype.h>

#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

static File customIconUploadFile;
String customIconUploadPath;
bool customIconUploadOk = false;

static String sanitizeIconFileName(String name) {
  int slash = max(name.lastIndexOf('/'), name.lastIndexOf('\\'));
  if (slash >= 0) name = name.substring(slash + 1);
  String output;
  output.reserve(56);
  for (size_t i = 0; i < name.length() && output.length() < 52; i++) {
    char c = name[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_') {
      output += c;
    } else if (c == '.') {
      output += c;
    } else if (output.length() && output[output.length() - 1] != '_') {
      output += '_';
    }
  }
  output.trim();
  String lower = output;
  lower.toLowerCase();
  if (!(lower.endsWith(".png") || lower.endsWith(".jpg") || lower.endsWith(".jpeg"))) {
    output += ".png";
  }
  return output.length() ? output : "custom_icon.png";
}

String iconDisplayName(String path) {
  String name = path.substring(path.lastIndexOf('/') + 1);
  int dot = name.lastIndexOf('.');
  if (dot > 0) name.remove(dot);
  name.replace('_', ' ');
  bool upperNext = true;
  for (size_t i = 0; i < name.length(); i++) {
    if (name[i] == ' ') upperNext = true;
    else if (upperNext) {
      name.setCharAt(i, toupper((unsigned char)name[i]));
      upperNext = false;
    }
  }
  return name;
}

static void appendIconDirectory(JsonArray target, const char *directory) {
  File root = SD.open(directory);
  if (!root || !root.isDirectory()) {
    if (root) root.close();
    return;
  }
  File entry = root.openNextFile();
  while (entry) {
    String path = entry.path();
    bool isFile = !entry.isDirectory();
    entry.close();
    String lower = path;
    lower.toLowerCase();
    if (isFile && (lower.endsWith(".png") || lower.endsWith(".jpg") || lower.endsWith(".jpeg"))) {
      JsonObject icon = target.add<JsonObject>();
      icon["name"] = iconDisplayName(path);
      icon["path"] = path;
    }
    entry = root.openNextFile();
  }
  root.close();
}

void handleIconList() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc(&psramJsonAllocator);
  doc["ok"] = true;
  appendIconDirectory(doc["defaults"].to<JsonArray>(), "/icons/Default");
  appendIconDirectory(doc["custom"].to<JsonArray>(), "/icons/Custom");
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

void handleCustomIconUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    customIconUploadOk = requestAuthorized() && sdReady;
    String requestedName = webServer.arg("name");
    if (!requestedName.length()) requestedName = upload.filename;
    customIconUploadPath = String("/icons/Custom/") + sanitizeIconFileName(requestedName);
    SD.remove("/tmp/custom_icon.upload");
    if (customIconUploadOk) customIconUploadFile = SD.open("/tmp/custom_icon.upload", FILE_WRITE);
    customIconUploadOk = customIconUploadOk && (bool)customIconUploadFile;
  } else if (upload.status == UPLOAD_FILE_WRITE && customIconUploadOk) {
    customIconUploadOk = writeUploadChunkToSd(customIconUploadFile, upload.totalSize, upload.buf, upload.currentSize);
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (customIconUploadFile) customIconUploadFile.close();
    if (customIconUploadOk) {
      SD.remove(customIconUploadPath);
      customIconUploadOk = SD.rename("/tmp/custom_icon.upload", customIconUploadPath);
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (customIconUploadFile) customIconUploadFile.close();
    SD.remove("/tmp/custom_icon.upload");
    customIconUploadOk = false;
  }
}

void handleCustomIconDelete() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  deserializeJson(doc, webServer.arg("plain"));
  String path = doc["path"] | "";
  if (!path.startsWith("/icons/Custom/") || path.indexOf("..") >= 0) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid custom icon path\"}");
    return;
  }
  bool removed = SD.remove(path);
  sendJson(removed ? 200 : 404,
           removed ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"Icon file not found\"}");
}

void handleCustomIconRename() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  deserializeJson(doc, webServer.arg("plain"));
  String oldPath = doc["path"] | "";
  String newName = doc["name"] | "";
  if (!oldPath.startsWith("/icons/Custom/") || oldPath.indexOf("..") >= 0 || !newName.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid custom icon rename\"}");
    return;
  }
  String newPath = String("/icons/Custom/") + sanitizeIconFileName(newName);
  SD.remove(newPath);
  if (!SD.rename(oldPath, newPath)) {
    sendJson(500, "{\"ok\":false,\"error\":\"Could not rename custom icon\"}");
    return;
  }
  sendJson(200, String("{\"ok\":true,\"path\":\"") + newPath +
                "\",\"name\":\"" + iconDisplayName(newPath) + "\"}");
}
