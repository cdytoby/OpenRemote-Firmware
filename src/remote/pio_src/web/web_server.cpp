#include "web/web_server.h"

#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>

#include "infrared/ir_transceiver.h"
#include "irdb/irdb_files_api.h"
#include "irdb/irdb_search.h"
#include "network/setup_access_point.h"
#include "storage/sd_card.h"
#include "ui/pages.h"
#include "web/backup_api.h"
#include "web/battery_api.h"
#include "web/bluetooth_api.h"
#include "web/chunk_upload.h"
#include "web/chunk_upload_api.h"
#include "web/clock_api.h"
#include "web/command_api.h"
#include "web/factory_reset.h"
#include "web/home_assistant_api.h"
#include "web/homebridge_api.h"
#include "web/icon_api.h"
#include "web/ir_device_api.h"
#include "web/mqtt_api.h"
#include "web/remote_api.h"
#include "web/remote_web_server.h"
#include "web/runtime_config_api.h"
#include "web/sd_browser_api.h"
#include "web/status_api.h"
#include "web/theme_api.h"
#include "web/web_request.h"
#include "web/web_transfer.h"
#include "web/webconfig_page.h"
#include "web/widget_wallpaper_api.h"
#include "web/wifi_api.h"

RemoteWebServer webServer(80);
static bool webServerConfigured = false;
volatile bool webServerStarted = false;
static volatile bool webServerListenRequested = false;
static volatile bool webServerRebindRequested = false;
static volatile bool webServerStopRequested = false;

// The HTTP task only exists while WebConfig is open: its stack alone is 12 KB of
// internal RAM. The lock covers its decision to end and the requests to it.
static TaskHandle_t volatile webServerTaskHandle = nullptr;
static volatile bool webServerTaskEnding = false;
bool webServerStartFailed = false;   // no memory for the task; shown on the QR page
static portMUX_TYPE webServerTaskMux = portMUX_INITIALIZER_UNLOCKED;

static void serveCaptivePortal() {
  String url = setupApActive
    ? String("http://192.168.4.1/?token=") + setupToken
    : webConfigUrl();
  String plainAddress = setupApActive ? "http://192.168.4.1" :
    String("http://") + WiFi.localIP().toString();
  String html =
    "<!doctype html><html><head><meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<title>OpenRemote</title><style>body{margin:0;background:#07101c;color:#fff;font-family:-apple-system,BlinkMacSystemFont,sans-serif;display:grid;place-items:center;min-height:100vh}"
    "main{width:min(360px,calc(100% - 40px));text-align:center}i{display:block;width:72px;height:72px;border:10px solid #2f8cff;border-radius:50%;margin:0 auto 22px;box-shadow:0 0 30px #2f8cff66}"
    "h1{font-size:30px;margin:0 0 10px}p{color:#9fb1c9;line-height:1.5;margin:0 0 18px}a{display:block;background:#1677ef;color:#fff;text-decoration:none;font-weight:800;padding:15px;border-radius:8px}small{display:block;color:#7890ad;line-height:1.45;margin-top:18px}b{color:#d9e9ff}</style></head>"
    "<body><main><i></i><h1>OpenRemote</h1><p>The setup network is connected. Open WebConfig in your normal browser.</p><a href='" +
    url + "' onclick=\"location.href=this.href;return false\">Open WebConfig</a><small>If this setup window does not open your browser, open Safari, Chrome or Edge and enter <b>" +
    plainAddress + "</b>.</small></main></body></html>";
  webServer.sendHeader("Cache-Control", "no-store");
  webServer.send(200, "text/html; charset=utf-8", html);
}

// The library calls the upload function for any body that is not a form. For one
// that is not multipart either, webServer.upload() is null and crashes the remote.
static WebServer::THandlerFunction multipartOnly(void (*handleUpload)()) {
  return [handleUpload]() {
    if (webServer.header("Content-Type").startsWith("multipart/")) handleUpload();
  };
}

static void configureWebServer() {
  if (webServerConfigured) return;
  // The raw upload path never parses the query string (see
  // handleChunkUploadRaw), so its target and offset arrive as headers and have
  // to be collected explicitly.
  // Content-Type is collected because the upload routes have to tell a
  // multipart body from a raw one themselves - see handleChunkUploadData().
  const char *headers[] = {"X-OpenRemote-Token", "X-OR-Target", "X-OR-Offset",
                           "Content-Type"};
  webServer.collectHeaders(headers, 4);
  webServer.on("/", HTTP_GET, serveWebConfig);
  webServer.on("/index.html", HTTP_GET, serveWebConfig);
  webServer.on("/hotspot-detect.html", HTTP_GET, serveCaptivePortal);
  webServer.on("/library/test/success.html", HTTP_GET, serveCaptivePortal);
  webServer.on("/generate_204", HTTP_GET, serveCaptivePortal);
  webServer.on("/gen_204", HTTP_GET, serveCaptivePortal);
  webServer.on("/fwlink", HTTP_GET, serveCaptivePortal);
  webServer.on("/connecttest.txt", HTTP_GET, serveCaptivePortal);
  webServer.on("/api/status", HTTP_GET, handleStatusApi);
  webServer.on("/api/clock", HTTP_POST, handleClockSettingsApi);
  webServer.on("/api/wifi/networks", HTTP_GET, handleWifiNetworksApi);
  webServer.on("/api/themes/status", HTTP_GET, handleThemeStatusApi);
  webServer.on("/api/wifi/scan", HTTP_POST, handleWifiScanApi);
  webServer.on("/api/wifi/connect", HTTP_POST, handleWifiConnectApi);
  webServer.on("/api/wifi/forget", HTTP_POST, handleWifiForgetApi);
  webServer.on("/api/reboot", HTTP_POST, handleReboot);
  webServer.on("/api/config", HTTP_GET, handleRuntimeConfigDownload);
  webServer.on("/api/config", HTTP_POST, handleRuntimeConfigUpload,
               multipartOnly(handleRuntimeConfigUploadData));
  webServer.on("/api/command/test", HTTP_POST, handleCommandTest);
  webServer.on("/api/devices/power", HTTP_POST, handleDevicePowerApi);
  webServer.on("/api/ir/send", HTTP_POST, handleIrSendApi);
  webServer.on("/api/homeassistant/config", HTTP_POST, handleHomeAssistantConfigApi);
  webServer.on("/api/homeassistant/status", HTTP_GET, handleHomeAssistantStatusApi);
  webServer.on("/api/homeassistant/discover", HTTP_POST, handleHomeAssistantDiscover);
  webServer.on("/api/mqtt/config", HTTP_POST, handleMqttConfigApi);
  webServer.on("/api/mqtt/status", HTTP_GET, handleMqttStatusApi);
  webServer.on("/api/mqtt/connect", HTTP_POST, handleMqttConnectApi);
  webServer.on("/api/mqtt/test", HTTP_POST, handleMqttTestApi);
  webServer.on("/api/homebridge/config", HTTP_POST, handleHomebridgeConfigApi);
  webServer.on("/api/homebridge/discover", HTTP_POST, handleHomebridgeDiscover);
  webServer.on("/api/homebridge/status", HTTP_GET, handleHomebridgeStatus);
  webServer.on("/api/homebridge/control", HTTP_POST, handleHomebridgeControl);
  webServer.on("/api/bluetooth/pair", HTTP_POST, handleBluetoothApi);
  webServer.on("/api/identify/remote", HTTP_POST, handleRemoteIdentifyApi);
  webServer.on("/api/media/artwork/clear", HTTP_POST, handleMediaArtworkClearApi);
  webServer.on("/api/devices/file/name", HTTP_POST, handleIrDeviceRenameApi);
  webServer.on("/api/devices/file", HTTP_DELETE, handleFileBackedDeviceDelete);
  webServer.on("/api/devices/file", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(deviceFileUploadOk ? 200 : 400,
                  deviceFileUploadOk
                    ? String("{\"ok\":true,\"path\":\"") + deviceFileUploadPath + "\"}"
                    : "{\"ok\":false,\"error\":\"Device file upload failed; expected a valid .ir file\"}");
  }, multipartOnly(handleDeviceFileUploadData));
  webServer.on("/api/ir/learn/start", HTTP_POST, handleIrLearnStart);
  webServer.on("/api/ir/learn/status", HTTP_GET, handleIrLearnStatus);
  webServer.on("/api/ir/learn/cancel", HTTP_POST, handleIrLearnCancel);
  webServer.on("/api/icons", HTTP_GET, handleIconList);
  webServer.on("/api/icons/custom", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(customIconUploadOk ? 200 : 400,
                  customIconUploadOk
                    ? String("{\"ok\":true,\"path\":\"") + customIconUploadPath +
                      "\",\"name\":\"" + iconDisplayName(customIconUploadPath) + "\"}"
                    : "{\"ok\":false,\"error\":\"Custom icon upload failed\"}");
  }, multipartOnly(handleCustomIconUploadData));
  webServer.on("/api/icons/custom", HTTP_DELETE, handleCustomIconDelete);
  webServer.on("/api/icons/custom/rename", HTTP_POST, handleCustomIconRename);
  webServer.on("/api/themes", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(themeUploadOk ? 200 : 400,
                  themeUploadOk
                    ? String("{\"ok\":true,\"path\":\"") + themeUploadPath + "\"}"
                    : "{\"ok\":false,\"error\":\"Theme upload failed\"}");
  }, multipartOnly(handleThemeUploadData));
  webServer.on("/api/widget-wallpapers", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(widgetWallpaperUploadOk ? 200 : 400,
                  widgetWallpaperUploadOk
                    ? String("{\"ok\":true,\"path\":\"") + widgetWallpaperUploadPath + "\"}"
                    : "{\"ok\":false,\"error\":\"Widget Wallpaper upload failed\"}");
  }, multipartOnly(handleWidgetWallpaperUploadData));
  webServer.on("/api/widget-wallpapers", HTTP_DELETE, handleWidgetWallpaperDelete);
  webServer.on("/api/battery/log", HTTP_GET, handleBatteryLog);
  webServer.on("/api/battery/history", HTTP_GET, handleBatteryHistory);
  webServer.on("/api/irdb/search", HTTP_GET, handleIrdbSearch);
  webServer.on("/api/irdb/detail", HTTP_GET, handleIrdbDetail);
  webServer.on("/api/irdb", HTTP_GET, handleIrdbDownload);
  webServer.on("/api/irdb", HTTP_DELETE, handleIrdbDelete);
  webServer.on("/api/irdb", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(irdbUploadOk ? 200 : 400,
                  irdbUploadOk ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"IRDB upload failed; use OpenRemote Studio's .irdb file\"}");
  }, multipartOnly(handleIrdbUploadData));
  webServer.on("/api/upload/begin", HTTP_POST, handleChunkUploadBegin);
  webServer.on("/api/upload/cancel", HTTP_POST, handleChunkUploadCancel);
  webServer.on("/api/upload/status", HTTP_GET, handleChunkUploadStatus);
  webServer.on("/api/upload/finish", HTTP_POST, handleChunkUploadFinish);
  webServer.on("/api/upload/chunk", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(chunkUploadChunkOk ? 200 : 400,
                  chunkUploadChunkOk
                    ? String("{\"ok\":true,\"bytes\":") + String((unsigned)chunkUploadBytes) + "}"
                    : String("{\"ok\":false,\"error\":\"") + chunkUploadError +
                      "\",\"bytes\":" + String((unsigned)chunkUploadBytes) + "}");
  }, handleChunkUploadData);
  // Same session, same chunking, same acknowledgement - only the framing is
  // cheaper. Clients that do not know about it keep using /api/upload/chunk.
  webServer.on("/api/upload/raw", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(chunkUploadChunkOk ? 200 : 400,
                  chunkUploadChunkOk
                    ? String("{\"ok\":true,\"bytes\":") + String((unsigned)chunkUploadBytes) + "}"
                    : String("{\"ok\":false,\"error\":\"") + chunkUploadError +
                      "\",\"bytes\":" + String((unsigned)chunkUploadBytes) + "}");
  }, handleChunkUploadData);
  webServer.on("/api/upload/verify", HTTP_POST, handleChunkUploadVerify);
  webServer.on("/api/factory-reset", HTTP_POST, handleFactoryReset);
  webServer.on("/api/sd/browse", HTTP_GET, handleSdBrowseList);
  webServer.on("/api/sd/download", HTTP_GET, handleSdBrowseDownload);
  webServer.on("/api/sd/size", HTTP_GET, handleSdBrowseSize);
  webServer.on("/api/sd/mkdir", HTTP_POST, handleSdBrowseMkdir);
  webServer.on("/api/sd/rename", HTTP_POST, handleSdBrowseRename);
  webServer.on("/api/sd/copy", HTTP_POST, handleSdBrowseCopy);
  webServer.on("/api/sd/delete", HTTP_POST, handleSdBrowseDelete);
  webServer.on("/api/sd/upload", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(sdBrowserUploadOk ? 200 : 400,
                  sdBrowserUploadOk ? "{\"ok\":true}"
                                    : "{\"ok\":false,\"error\":\"Upload failed\"}");
  }, multipartOnly(handleSdBrowseUploadData));
  webServer.on("/api/backups/create", HTTP_POST, handleBackupCreateApi);
  webServer.on("/api/backups/progress", HTTP_GET, handleBackupProgressApi);
  webServer.on("/api/backups", HTTP_GET, handleBackupList);
  webServer.on("/api/backups/file", HTTP_GET, handleBackupDownload);
  webServer.on("/api/backups/file", HTTP_DELETE, handleBackupDelete);
  webServer.on("/api/backups/restore", HTTP_POST, handleBackupRestoreApi);
  webServer.on("/api/backups/file", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(backupUploadOk ? 200 : 400,
                  backupUploadOk
                    ? String("{\"ok\":true,\"path\":\"") + backupUploadPath + "\"}"
                    : "{\"ok\":false,\"error\":\"Backup upload failed\"}");
  }, multipartOnly(handleBackupUploadData));
  webServer.on("/api/webconfig", HTTP_POST, []() {
    if (!requestAuthorized()) webServer.send(403, "application/json", "{\"ok\":false}");
    else sendJson(webConfigUploadOk ? 200 : 400,
                  webConfigUploadOk ? "{\"ok\":true}" : "{\"ok\":false,\"error\":\"WebConfig upload failed; use a complete .html file\"}");
  }, multipartOnly(handleWebConfigUploadData));
  webServer.serveStatic("/icons/", SD, "/icons/", "max-age=300");
  webServer.serveStatic("/themes/", SD, "/themes/", "max-age=300");
  webServer.serveStatic("/widgets/", SD, "/widgets/", "max-age=300");
  // WebConfig's own "Backup All Categories" builds its JSON entirely in the
  // browser, so it can only embed what it can actually fetch. Icons and
  // themes were already reachable this way; /devices was not, which is why a
  // WebConfig-created backup could never carry file-backed (Studio/IRDB)
  // devices at all - unlike a backup created on the LCD, which reads the SD
  // card directly. No caching: a re-imported device can reuse a filename.
  webServer.serveStatic("/devices/", SD, "/devices/", "no-store");
  webServer.onNotFound([]() {
    if (webServer.uri().startsWith("/api/")) sendJson(404, "{\"ok\":false,\"error\":\"Not found\"}");
    else serveWebConfig();
  });
  webServerConfigured = true;
}

static void webServerTask(void *parameter) {
  Serial.printf("WebConfig HTTP worker: core %d, priority %u\n",
                xPortGetCoreID(), (unsigned)uxTaskPriorityGet(nullptr));
  for (;;) {
    if (webServerStopRequested) {
      WiFiClient activeClient = webServer.client();
      if (activeClient) activeClient.stop();
      webServer.stop();
      webServerStarted = false;
      webServerStopRequested = false;
      webConfigTransferActive = false;
      closeChunkUploadSession();
      Serial.printf("WebConfig server: stopped (heap=%u)\n", (unsigned)ESP.getFreeHeap());
    }

    if (webServerListenRequested && webServerConfigured) {
      if (webServerStarted || webServerRebindRequested) webServer.stop();
      webServer.begin();
      webServerStarted = true;
      webServerListenRequested = false;
      webServerRebindRequested = false;
      webServerStopRequested = false;
      webConfigTransferCancelRequested = false;
      Serial.printf("WebConfig server: listening on port 80 (heap=%u, psram=%u)\n",
                  (unsigned)ESP.getFreeHeap(), (unsigned)ESP.getFreePsram());
    }

    if (webServerStarted) {
      /*
        Heartbeat, because "listening on port 80" is not the same as serving.
        Observed after a BLE activity: TCP connects to port 80 in 9ms - so the
        listener is genuinely up - but an HTTP request then returns zero bytes
        and hangs forever. That means the socket is being accepted by lwIP
        while this loop is not processing it, and from outside there is no way
        to tell whether the task is stuck inside handleClient() or has stopped
        running altogether.
        The counter distinguishes them: if it keeps climbing while requests
        hang, the loop is alive and handleClient() is the problem; if it stops,
        the task is blocked or dead. Also times a single handleClient() call so
        a long one names itself.
      */
      static uint32_t httpLoopCount = 0;
      static unsigned long nextHttpHeartbeatMs = 0;
      unsigned long beforeMs = millis();
      webServer.handleClient();
      if (chunkUploadSessionActive && !chunkUploadWriting &&
          millis() - chunkUploadLastActivityMs > CHUNK_UPLOAD_IDLE_TIMEOUT_MS) {
        Serial.println("Chunked upload: abandoned session expired");
        closeChunkUploadSession();
      }
      unsigned long spentMs = millis() - beforeMs;
      httpLoopCount++;
      if (spentMs >= 1000UL) {
        Serial.printf("WebConfig server: handleClient() took %lums\n",
                      (unsigned long)spentMs);
      }
      if ((int32_t)(millis() - nextHttpHeartbeatMs) >= 0) {
        nextHttpHeartbeatMs = millis() + 5000UL;
        Serial.printf("WebConfig server: alive, %lu loops, heap=%u, sdReady=%d\n",
                      (unsigned long)httpLoopCount, (unsigned)ESP.getFreeHeap(),
                      (int)sdReady);
      }
      vTaskDelay(1);
      continue;
    }

    portENTER_CRITICAL(&webServerTaskMux);
    bool ending = !webServerListenRequested && !webServerStopRequested;
    webServerTaskEnding = ending;
    portEXIT_CRITICAL(&webServerTaskMux);
    if (!ending) {
      vTaskDelay(1);
      continue;
    }
    webServer.forgetRoutes();
    webServerConfigured = false;
    Serial.println("WebConfig HTTP worker: ended");
    portENTER_CRITICAL(&webServerTaskMux);
    webServerTaskHandle = nullptr;
    webServerTaskEnding = false;
    portEXIT_CRITICAL(&webServerTaskMux);
    vTaskDelete(nullptr);
  }
}

void requestWebServerListen(bool rebind) {
  portENTER_CRITICAL(&webServerTaskMux);
  bool running = webServerTaskHandle && !webServerTaskEnding;
  if (running) {
    webServerRebindRequested = webServerRebindRequested || rebind;
    webServerStopRequested = false;
    webServerListenRequested = true;
  }
  portEXIT_CRITICAL(&webServerTaskMux);
  if (running) return;

  while (webServerTaskHandle) delay(1);   // a previous one is just ending
  webServerStartFailed = false;
  configureWebServer();
  webServerRebindRequested = rebind;
  webServerStopRequested = false;
  webServerListenRequested = true;
  if (xTaskCreatePinnedToCore(webServerTask, "openremote_http", 12288, nullptr, 1,
                              const_cast<TaskHandle_t *>(&webServerTaskHandle), 0) != pdPASS) {
    webServerTaskHandle = nullptr;
    webServerListenRequested = false;
    webServerStartFailed = true;
    pendingUiRefresh = true;
    Serial.printf("WebConfig HTTP worker: could not start (internal heap %u, largest block %u)\n",
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
  }
}

static void requestWebServerStop() {
  webConfigTransferCancelRequested = true;
  portENTER_CRITICAL(&webServerTaskMux);
  webServerListenRequested = false;
  // Only the task clears the stop request, so without one it would stay set.
  webServerStopRequested = webServerTaskHandle && !webServerTaskEnding;
  if (!webServerStopRequested) webServerStarted = false;
  portEXIT_CRITICAL(&webServerTaskMux);
}

bool requestWebServerStopAndWait(uint32_t timeoutMs) {
  requestWebServerStop();
  unsigned long started = millis();
  while ((webServerStarted || webServerStopRequested) &&
         (uint32_t)(millis() - started) < timeoutMs) {
    delay(2);
  }
  return !webServerStarted && !webServerStopRequested;
}

// Also waits until the task has given back its memory, about 27 KB. Bluetooth
// starts when WebConfig is left, and switched Wi-Fi off if it was still in use.
void endWebServer(uint32_t timeoutMs) {
  requestWebServerStop();
  unsigned long started = millis();
  while (webServerTaskHandle && (uint32_t)(millis() - started) < timeoutMs) delay(2);
  delay(20);   // the idle task frees the stack
}
