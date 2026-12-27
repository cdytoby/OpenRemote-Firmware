#include "web/remote_api.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "network/network_stack.h"
#include "power/restart_request.h"
#include "storage/sd_card.h"
#include "ui/remote_identify.h"
#include "web/web_request.h"
#include "widgets/media_art.h"
#include "widgets/widget_media.h"

void handleRemoteIdentifyApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!webConfigQrPageActive()) {
    sendJson(409, "{\"ok\":false,\"error\":\"Open the WebConfig QR page on the remote first\"}");
    return;
  }
  // The HTTP worker runs on core 0; LVGL belongs exclusively to loop() on
  // core 1.  Publish one flag and let the display task create the flashes.
  remoteIdentifyRequested = true;
  sendJson(202, "{\"ok\":true,\"state\":\"flashing\"}");
}

void handleMediaArtworkClearApi() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (!sdReady) {
    sendJson(503, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  // WebConfig is only reachable while its QR page is visible, so no Media
  // widget transaction can be active.  Remove only the dedicated artwork
  // cache; source wallpapers, icons and media settings are untouched.
  uint16_t removed = 0;
  File directory = SD.open(MEDIA_ART_DIR);
  if (directory && directory.isDirectory()) {
    File entry = directory.openNextFile();
    while (entry) {
      String path = entry.path();
      bool regular = !entry.isDirectory();
      entry.close();
      if (regular && path.startsWith(String(MEDIA_ART_DIR) + "/") && SD.remove(path)) {
        removed++;
      }
      entry = directory.openNextFile();
    }
    directory.close();
  }
  mediaArtRelease();
  nowPlayingDirty = true;
  JsonDocument response;
  response["ok"] = true;
  response["removed"] = removed;
  String body;
  serializeJson(response, body);
  sendJson(200, body);
  Serial.printf("Artwork: cleared %u cached file(s) from %s\n",
                (unsigned)removed, MEDIA_ART_DIR);
}

void handleReboot() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  sendJson(200, "{\"ok\":true,\"restarting\":true}");
  restartPending = true;
}
