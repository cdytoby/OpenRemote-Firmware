#include "web/widget_wallpaper_api.h"

#include <Arduino.h>
#include <SD.h>
#include <WebServer.h>
#include <ctype.h>

#include "storage/sd_card.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"
#include "widgets/widget_tile.h"

static File widgetWallpaperUploadFile;
String widgetWallpaperUploadPath;
bool widgetWallpaperUploadOk = false;

/*
  Widget assets include a generated ID plus `_expanded.rgb565`. The theme
  filename limit is deliberately shorter and clipped that suffix from normal
  36-character generated IDs, so the expanded image was mistaken for a
  compact image and failed its exact-size check. Widget runtime paths have
  room for 72 safe filename characters; keep the complete supported suffix.
*/
static String sanitizeWidgetWallpaperFileName(String name) {
  String lowerName = name;
  lowerName.toLowerCase();
  bool jpeg = lowerName.endsWith(".jpg") || lowerName.endsWith(".jpeg");
  bool png = lowerName.endsWith(".png");
  String output;
  output.reserve(76);
  for (size_t i = 0; i < name.length() && output.length() < 72; i++) {
    char c = name[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_') output += c;
    else if (c == '.') output += c;
  }
  String lowerOutput = output;
  lowerOutput.toLowerCase();
  if (jpeg) {
    if (!(lowerOutput.endsWith(".jpg") || lowerOutput.endsWith(".jpeg"))) output += ".jpg";
  } else if (png) {
    if (!lowerOutput.endsWith(".png")) output += ".png";
  } else if (!lowerOutput.endsWith(".rgb565")) {
    output += ".rgb565";
  }
  return output.length() > 4 ? output
    : (jpeg ? "widget.jpg" : (png ? "widget.png" : "widget.rgb565"));
}

void handleWidgetWallpaperUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    widgetWallpaperUploadOk = requestAuthorized() && sdReady &&
      createSdFolderIfMissing("/widgets") &&
      createSdFolderIfMissing("/widgets/Wallpapers");
    String requestedName = webServer.arg("name");
    if (!requestedName.length()) requestedName = upload.filename;
    widgetWallpaperUploadPath = String("/widgets/Wallpapers/") +
      sanitizeWidgetWallpaperFileName(requestedName);
    SD.remove("/tmp/widget_wallpaper.upload");
    if (widgetWallpaperUploadOk) {
      widgetWallpaperUploadFile = SD.open("/tmp/widget_wallpaper.upload", FILE_WRITE);
    }
    widgetWallpaperUploadOk = widgetWallpaperUploadOk && (bool)widgetWallpaperUploadFile;
  } else if (upload.status == UPLOAD_FILE_WRITE && widgetWallpaperUploadOk) {
    widgetWallpaperUploadOk = writeUploadChunkToSd(widgetWallpaperUploadFile, upload.totalSize, upload.buf, upload.currentSize);
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (widgetWallpaperUploadFile) widgetWallpaperUploadFile.close();
    String lowerPath = widgetWallpaperUploadPath;
    lowerPath.toLowerCase();
    bool validSize = upload.totalSize > 0;
    if (lowerPath.endsWith(".rgb565")) {
      const size_t compactBytes = (size_t)WIDGET_TILE_WIDTH * WIDGET_TILE_HEIGHT * 2;
      const size_t expandedBytes = (size_t)228 * 268 * 2;
      validSize = lowerPath.endsWith("_expanded.rgb565")
        ? upload.totalSize == expandedBytes
        : upload.totalSize == compactBytes;
    }
    widgetWallpaperUploadOk = widgetWallpaperUploadOk && validSize;
    if (widgetWallpaperUploadOk) {
      SD.remove(widgetWallpaperUploadPath);
      widgetWallpaperUploadOk =
        SD.rename("/tmp/widget_wallpaper.upload", widgetWallpaperUploadPath);
    } else {
      SD.remove("/tmp/widget_wallpaper.upload");
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (widgetWallpaperUploadFile) widgetWallpaperUploadFile.close();
    SD.remove("/tmp/widget_wallpaper.upload");
    widgetWallpaperUploadOk = false;
  }
}

void handleWidgetWallpaperDelete() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  String id = webServer.arg("id");
  String safe;
  for (size_t i = 0; i < id.length() && safe.length() < 42; i++) {
    char c = id[i];
    if (isalnum((unsigned char)c) || c == '-' || c == '_') safe += c;
  }
  if (!safe.length()) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid wallpaper id\"}");
    return;
  }
  String base = String("/widgets/Wallpapers/") + safe;
  SD.remove(base + ".rgb565");
  SD.remove(base + "_expanded.rgb565");
  SD.remove(base + ".png");
  SD.remove(base + "_source.png");
  sendJson(200, "{\"ok\":true}");
}
