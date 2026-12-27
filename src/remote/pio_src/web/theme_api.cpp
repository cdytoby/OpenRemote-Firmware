#include "web/theme_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WebServer.h>
#include <ctype.h>

#include "display/lcd_panel.h"
#include "storage/sd_card.h"
#include "ui/wallpaper.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

static File themeUploadFile;
String themeUploadPath;
bool themeUploadOk = false;

static bool validDefaultThemeWallpaper(const char *path) {
  if (!sdReady || !SD.exists(path)) return false;
  File file = SD.open(path, FILE_READ);
  const size_t expected = LCD_W * LCD_H * sizeof(uint16_t);
  if (!file || file.size() != expected) {
    if (file) file.close();
    return false;
  }
  uint8_t buffer[256];
  bool havePixel = false;
  uint16_t firstPixel = 0;
  uint32_t visiblePixels = 0;
  uint32_t changedPixels = 0;
  while (file.available()) {
    size_t count = file.read(buffer, sizeof(buffer));
    for (size_t i = 0; i + 1 < count; i += 2) {
      uint16_t pixel = (uint16_t)buffer[i] | ((uint16_t)buffer[i + 1] << 8);
      if (!havePixel) {
        firstPixel = pixel;
        havePixel = true;
      }
      if (pixel != 0) visiblePixels++;
      if (pixel != firstPixel) changedPixels++;
    }
  }
  file.close();
  return havePixel && visiblePixels > 256 && changedPixels > 256;
}

static bool validDefaultThemePreview(const char *path) {
  if (!sdReady || !SD.exists(path)) return false;
  File file = SD.open(path, FILE_READ);
  if (!file || file.size() < 128) {
    if (file) file.close();
    return false;
  }
  uint8_t signature[8] = {};
  bool valid = file.read(signature, sizeof(signature)) == sizeof(signature) &&
    signature[0] == 0x89 && signature[1] == 'P' && signature[2] == 'N' &&
    signature[3] == 'G' && signature[4] == 0x0D && signature[5] == 0x0A &&
    signature[6] == 0x1A && signature[7] == 0x0A;
  file.close();
  return valid;
}

static bool defaultThemeAssetsReady(const char *id) {
  String base = String("/themes/Default/") + id;
  return validDefaultThemeWallpaper((base + ".rgb565").c_str()) &&
         validDefaultThemePreview((base + ".png").c_str());
}

void handleThemeStatusApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  doc["ok"] = true;
  JsonObject assets = doc["assets"].to<JsonObject>();
  assets["smooth_blue"] = defaultThemeAssetsReady("smooth_blue");
  assets["obsidian_silk"] = defaultThemeAssetsReady("obsidian_silk");
  assets["aurora_glass"] = defaultThemeAssetsReady("aurora_glass");
  assets["champagne_noir"] = defaultThemeAssetsReady("champagne_noir");
  assets["grand_cinema"] = defaultThemeAssetsReady("grand_cinema");
  assets["alpine_ember"] = defaultThemeAssetsReady("alpine_ember");
  assets["midnight_penthouse"] = defaultThemeAssetsReady("midnight_penthouse");
  String body;
  serializeJson(doc, body);
  sendJson(200, body);
}

static String sanitizeThemeFileName(String name) {
  String lowerName = name;
  lowerName.toLowerCase();
  bool jpeg = lowerName.endsWith(".jpg") || lowerName.endsWith(".jpeg");
  bool png = lowerName.endsWith(".png");
  String output;
  output.reserve(56);
  for (size_t i = 0; i < name.length() && output.length() < 48; i++) {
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
  return output.length() > 4 ? output : (jpeg ? "theme.jpg" : (png ? "theme.png" : "theme.rgb565"));
}

void handleThemeUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    themeUploadOk = requestAuthorized() && sdReady;
    String requestedName = webServer.arg("name");
    if (!requestedName.length()) requestedName = upload.filename;
    String library = webServer.arg("library");
    library = library.equalsIgnoreCase("Default") ? "Default" : "Custom";
    String libraryPath = String("/themes/") + library;
    themeUploadOk = themeUploadOk && createSdFolderIfMissing(libraryPath.c_str());
    themeUploadPath = libraryPath + "/" + sanitizeThemeFileName(requestedName);
    SD.remove("/tmp/theme.upload");
    if (themeUploadOk) themeUploadFile = SD.open("/tmp/theme.upload", FILE_WRITE);
    themeUploadOk = themeUploadOk && (bool)themeUploadFile;
  } else if (upload.status == UPLOAD_FILE_WRITE && themeUploadOk) {
    themeUploadOk = writeUploadChunkToSd(themeUploadFile, upload.totalSize, upload.buf, upload.currentSize);
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (themeUploadFile) themeUploadFile.close();
    String lowerPath = themeUploadPath;
    lowerPath.toLowerCase();
    bool validSize = lowerPath.endsWith(".rgb565")
      ? upload.totalSize == LCD_W * LCD_H * sizeof(uint16_t)
      : upload.totalSize > 0;
    themeUploadOk = themeUploadOk && validSize;
    if (themeUploadOk) {
      SD.remove(themeUploadPath);
      themeUploadOk = SD.rename("/tmp/theme.upload", themeUploadPath);
      if (themeUploadOk && lowerPath.endsWith(".rgb565")) {
        invalidateWallpaperCacheForPath(themeUploadPath);
      }
    } else {
      SD.remove("/tmp/theme.upload");
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (themeUploadFile) themeUploadFile.close();
    SD.remove("/tmp/theme.upload");
    themeUploadOk = false;
  }
}
