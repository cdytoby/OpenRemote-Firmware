#include "web/ir_device_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>
#include <WebServer.h>

#include "backup/backup_list.h"
#include "infrared/ir_device_files.h"
#include "infrared/ir_device_index.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "model/runtime_config.h"
#include "settings/settings_scheduler.h"
#include "storage/sd_card.h"
#include "ui/pages.h"
#include "usb/usb_upload.h"
#include "util/display_text.h"
#include "web/web_request.h"
#include "web/web_server.h"
#include "web/web_transfer.h"

static File deviceFileUploadFile;
String deviceFileUploadPath;
bool deviceFileUploadOk = false;

/*
  Renames an .ir-file device without touching the file.

  Renaming the file itself would change the id every other record keys on -
  activities reference a device by stableIrFileId(), which is derived from the
  path - so an activity would silently lose its device the moment it was
  renamed. The name is recorded against the path instead and applied when the
  model is built.
*/
void handleIrDeviceRenameApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument doc;
  if (deserializeJson(doc, webServer.arg("plain"))) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid rename request\"}");
    return;
  }
  String path = doc["path"] | "";
  String name = doc["name"] | "";
  name.trim();
  if (!path.startsWith("/devices/") || path.indexOf("..") >= 0) {
    sendJson(400, "{\"ok\":false,\"error\":\"That is not a device file\"}");
    return;
  }
  if (!SD.exists(path)) {
    sendJson(404, "{\"ok\":false,\"error\":\"No such device file\"}");
    return;
  }
  if (!setIrDeviceNameOverride(path, name)) {
    sendJson(507, "{\"ok\":false,\"error\":\"Too many renamed device files\"}");
    return;
  }
  // Applied to the device already in memory as well, so the remote's own screen
  // changes now rather than at the next reload.
  String deviceId = stableIrFileId("irf_", path);
  Device *device = findRuntimeDevice(deviceId.c_str());
  if (device) {
    String applied = name.length() ? name : irDeviceDisplayName(path);
    copyDisplayTextAscii(applied.c_str(), device->name, sizeof(device->name));
  }
  scheduleSettingsSave();
  pendingUiRefresh = true;
  Serial.printf("IR device rename: %s -> %s\n", path.c_str(),
                name.length() ? name.c_str() : "(filename)");
  sendJson(200, "{\"ok\":true}");
}

// /api/devices/file previously only supported DELETE, so there was no way at
// all for WebConfig to put a file-backed device (OpenRemote Studio / IRDB
// import, which lives purely as a /devices/*.ir file) back onto the SD card.
// Restoring a backup in the browser could therefore never recover those
// devices, no matter what the backup JSON contained - buildRuntimePayload()
// deliberately omits fileBacked devices from runtime.json, and POST
// /api/config never writes /devices. This accepts the real .ir bytes back.
void handleDeviceFileUploadData() {
  HTTPUpload &upload = webServer.upload();
  if (upload.status == UPLOAD_FILE_START) {
    String requested = webServer.arg("name");
    if (!requested.length()) requested = upload.filename;
    String name = sanitizeBackupFileName(requested);
    String lower = name;
    lower.toLowerCase();
    bool authorized = requestAuthorized();
    deviceFileUploadOk = authorized && sdReady && name.length() && lower.endsWith(".ir");
    deviceFileUploadPath = deviceFileUploadOk ? normaliseIrDevicePath(name) : "";
    SD.remove("/tmp/device.upload");
    if (deviceFileUploadOk) deviceFileUploadFile = SD.open("/tmp/device.upload", FILE_WRITE);
    deviceFileUploadOk = deviceFileUploadOk && (bool)deviceFileUploadFile;
    Serial.printf("Device file upload: name=%s authorized=%d sdReady=%d fileOpen=%d\n",
                  requested.c_str(), (int)authorized, (int)sdReady, (int)deviceFileUploadOk);
  } else if (upload.status == UPLOAD_FILE_WRITE && deviceFileUploadOk) {
    deviceFileUploadOk = writeUploadChunkToSd(deviceFileUploadFile, upload.totalSize, upload.buf, upload.currentSize);
    if (!deviceFileUploadOk) Serial.println("Device file upload: SD write failed mid-transfer");
    serviceUiDuringLongHttpTransfer();
  } else if (upload.status == UPLOAD_FILE_END) {
    if (deviceFileUploadFile) deviceFileUploadFile.close();
    // Same header check the USB import path uses, so a truncated or wrong
    // file can't land in /devices and be listed as a broken device.
    if (deviceFileUploadOk) deviceFileUploadOk = uploadedIrFileLooksValid("/tmp/device.upload");
    if (deviceFileUploadOk) {
      SD.remove(deviceFileUploadPath);
      deviceFileUploadOk = SD.rename("/tmp/device.upload", deviceFileUploadPath);
      if (deviceFileUploadOk) {
        rememberSavedIrDeviceFile(deviceFileUploadPath);
        // The USB .ir import path has always reloaded here; this HTTP one
        // never did. That gap is why a command added from WebConfig could be
        // sent from the LCD but not from WebConfig itself: the file on the
        // card was correct, but the running model - and therefore the command
        // ids WebConfig tests against - was still the pre-edit one.
        loadRuntimeConfig();
      }
      else Serial.printf("Device file upload: rename to %s failed\n", deviceFileUploadPath.c_str());
    } else {
      SD.remove("/tmp/device.upload");
      Serial.println("Device file upload: rejected (not a valid .ir file)");
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    if (deviceFileUploadFile) deviceFileUploadFile.close();
    SD.remove("/tmp/device.upload");
    deviceFileUploadOk = false;
    Serial.println("Device file upload: aborted");
  }
}

void handleFileBackedDeviceDelete() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  JsonDocument doc;
  DeserializationError error = deserializeJson(doc, webServer.arg("plain"));
  String path = doc["path"] | "";
  String lowerPath = path;
  lowerPath.toLowerCase();
  if (error || !path.startsWith("/devices/") || path.indexOf("..") >= 0 ||
      !lowerPath.endsWith(".ir")) {
    sendJson(400, "{\"ok\":false,\"error\":\"Invalid SD device path\"}");
    return;
  }
  if (!SD.exists(path)) {
    forgetSavedIrDeviceFile(path);
    sendJson(404, "{\"ok\":false,\"error\":\"The SD device file no longer exists\"}");
    return;
  }
  if (!SD.remove(path)) {
    sendJson(500, "{\"ok\":false,\"error\":\"Could not remove the SD device file\"}");
    return;
  }
  forgetSavedIrDeviceFile(path);
  sendJson(200, "{\"ok\":true,\"removed\":true}");
  pendingRuntimeReload = true;
  runtimeReloadAfterMs = millis() + 150UL;
}
