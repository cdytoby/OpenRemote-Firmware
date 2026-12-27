#include "web/webconfig_page.h"

#include <Arduino.h>
#include <SD.h>
#include <WebServer.h>

#include "power/display_sleep.h"
#include "storage/file_validation.h"
#include "storage/sd_card.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

bool webConfigUploadOk = false;

static File webConfigUploadFile;

String installedWebConfigVersion() {
  if (!sdReady || !SD.exists(WEB_CONFIG_PATH)) return "";
  File file = SD.open(WEB_CONFIG_PATH, FILE_READ);
  if (!file) return "";
  String version;
  for (uint8_t lineNumber = 0; lineNumber < 24 && file.available(); lineNumber++) {
    String line = file.readStringUntil('\n');
    int marker = line.indexOf("openremote-webconfig-version");
    if (marker >= 0) {
      int content = line.indexOf("content=\"", marker);
      if (content >= 0) {
        content += 9;
        int end = line.indexOf('"', content);
        if (end > content) version = line.substring(content, end);
      }
    }
    if (!version.length()) {
      int title = line.indexOf("OpenRemote Web Config v");
      if (title >= 0) {
        title += 23;
        int end = line.indexOf('<', title);
        version = line.substring(title, end > title ? end : line.length());
      }
    }
    if (version.length()) break;
  }
  file.close();
  version.trim();
  return version;
}

void serveWebConfig() {
  if (!sdReady || !SD.exists(WEB_CONFIG_PATH)) {
    webServer.send(503, "text/plain",
      "OpenRemote WebConfig is not installed. Copy WebConfig to /www/index.html on the SD card.");
    return;
  }
  if (!requestFromSetupAp() && !webServer.hasArg("token")) {
    webServer.sendHeader("Location", webConfigUrl(), true);
    webServer.send(302, "text/plain", "Opening authenticated OpenRemote WebConfig...");
    return;
  }
  File file = SD.open(WEB_CONFIG_PATH, FILE_READ);
  if (!file) {
    webServer.send(500, "text/plain", "Could not open WebConfig from SD card.");
    return;
  }
  lastWakeMs = millis();
  webConfigTransferCancelRequested = false;
  webConfigTransferActive = true;
  streamSdFileCooperatively(file, "text/html; charset=utf-8");
  webConfigTransferActive = false;
  file.close();
}

bool uploadedWebConfigLooksValid(const String &path) {
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  String header;
  header.reserve(768);
  while (file.available() && header.length() < 768) header += (char)file.read();
  file.close();
  header.toLowerCase();
  if (header.indexOf("<html") < 0 ||
      header.indexOf("openremote-webconfig-version") < 0) {
    return false;
  }
  return htmlFileLooksComplete(path);
}

// Self-heal a WebConfig that was installed incomplete. Every install already
// moves the outgoing copy to /backups/index.previous.html, so a known-good
// version is normally sitting right there - but nothing ever looked at it,
// and a truncated install simply locked the user out of the web UI with no
// way back in except pulling the SD card. Runs at boot, before the HTTP
// server can serve anything.
void recoverWebConfigIfIncomplete() {
  if (!sdReady || !SD.exists(WEB_CONFIG_PATH)) return;
  if (htmlFileLooksComplete(WEB_CONFIG_PATH)) return;
  Serial.println("WebConfig: installed copy is incomplete (no closing </html>)");
  const char *previousPath = "/backups/index.previous.html";
  if (!SD.exists(previousPath) || !htmlFileLooksComplete(previousPath)) {
    Serial.println("WebConfig: no complete previous copy available to restore");
    return;
  }
  SD.remove("/backups/index.corrupt.html");
  SD.rename(WEB_CONFIG_PATH, "/backups/index.corrupt.html");
  if (SD.rename(previousPath, WEB_CONFIG_PATH)) {
    Serial.println("WebConfig: restored the previous working copy from /backups");
  } else {
    Serial.println("WebConfig: could not restore the previous copy");
  }
}

void handleWebConfigUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    webConfigUploadOk = requestAuthorized() && sdReady && upload.filename.endsWith(".html");
    SD.remove("/tmp/index.upload.html");
    if (webConfigUploadOk) webConfigUploadFile = SD.open("/tmp/index.upload.html", FILE_WRITE);
    webConfigUploadOk = webConfigUploadOk && (bool)webConfigUploadFile;
    Serial.printf("WebConfig upload: %s\n", upload.filename.c_str());
  } else if (upload.status == UPLOAD_FILE_WRITE && webConfigUploadOk) {
    webConfigUploadOk = writeUploadChunkToSd(webConfigUploadFile, upload.totalSize, upload.buf, upload.currentSize);
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (webConfigUploadFile) webConfigUploadFile.close();
    if (webConfigUploadOk) {
      SD.remove("/backups/index.previous.html");
      if (SD.exists(WEB_CONFIG_PATH)) SD.rename(WEB_CONFIG_PATH, "/backups/index.previous.html");
      webConfigUploadOk = SD.rename("/tmp/index.upload.html", WEB_CONFIG_PATH);
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (webConfigUploadFile) webConfigUploadFile.close();
    SD.remove("/tmp/index.upload.html");
    webConfigUploadOk = false;
  }
}
