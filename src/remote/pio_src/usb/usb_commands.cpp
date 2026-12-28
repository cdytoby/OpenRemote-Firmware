#include "usb/usb_commands.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <esp_rom_sys.h>
#include <SD.h>
#include <WiFi.h>

#include "audio/microphone.h"
#include "backup/backup_job.h"
#include "backup/backup_list.h"
#include "core/version.h"
#include "display/display_drivers.h"
#include "infrared/ir_device_index.h"
#include "model/runtime_config.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "power/reset_reason.h"
#include "power/restart_request.h"
#include "settings/settings_cache.h"
#include "settings/user_settings.h"
#include "storage/sd_card.h"
#include "storage/sd_format.h"
#include "ui/backup_progress.h"
#include "ui/navigation.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"
#include "usb/usb_download.h"
#include "usb/usb_requests.h"
#include "usb/usb_serial.h"
#include "usb/usb_upload.h"
#include "web/factory_reset.h"
#include "web/status_api.h"
#include "web/web_request.h"
#include "web/web_transfer.h"
#include "widgets/widget_media.h"

static void replyToPing(Stream &port, UsbSerialSession &session) {
  clearUsbDownload(session);
  // Reset reason and uptime are reported so a failed USB transfer can be
  // diagnosed without a serial monitor - Studio holds the only serial port
  // during a transfer, so a crash could not previously be observed at all.
  // A short uptime plus a panic/watchdog reason after a failure means the
  // remote rebooted mid-copy; a long uptime means it stayed up and the
  // fault is in the link or the SD write.
  usbImportReply(port, String("{\"ok\":true,\"firmwareVersion\":\"") +
    OPENREMOTE_VERSION_TEXT + "\",\"deviceFileCount\":" +
    String(countSavedIrDeviceFiles()) +
    ",\"resetReason\":\"" + resetReasonText(esp_reset_reason()) +
    "\",\"uptimeSec\":" + String((uint32_t)(millis() / 1000UL)) +
    ",\"heapFree\":" + String((uint32_t)ESP.getFreeHeap()) +
    ",\"psramFree\":" + String((uint32_t)ESP.getFreePsram()) +
    ",\"uartRxOverflows\":" + String((uint32_t)usbSerialRxOverflows) + "}");
}

static void prepareSdCard(Stream &port) {
  if (!sdReady) sdReady = initSdStorage();
  if (!sdReady) {
    // Studio offers to format the card only on cardUnreadable. A card that
    // mounts but cannot take the folders still holds the user's files.
    usbImportReply(port, SD.cardType() == CARD_NONE
      ? "{\"ok\":false,\"cardUnreadable\":true,\"error\":\"The remote cannot read its SD card. It is missing or not formatted as FAT32\"}"
      : "{\"ok\":false,\"error\":\"The SD card can be read, but folders could not be created on it. It may be full, damaged or write-protected\"}");
    return;
  }
  // Count what was actually missing so Studio can report it, rather than
  // silently bootstrapping and leaving the user unsure anything happened.
  uint8_t foldersCreated = 0;
  for (uint8_t i = 0; i < SD_FOLDER_COUNT; i++) {
    if (SD.exists(sdFolders[i])) continue;
    if (createSdFolderIfMissing(sdFolders[i])) foldersCreated++;
  }
  usbImportReply(port, String("{\"ok\":true,\"sdReady\":true,\"runtimeExists\":") +
    (SD.exists(RUNTIME_CONFIG_PATH) ? "true" : "false") +
    ",\"foldersTotal\":" + String((unsigned)SD_FOLDER_COUNT) +
    ",\"foldersCreated\":" + String((unsigned)foldersCreated) +
    ",\"cardMb\":" + String((uint32_t)(SD.cardSize() / (1024ULL * 1024ULL))) + "}");
}

static void formatSdCardAndRestart(Stream &port, const String &command) {
  if (realMicrophoneActive || webConfigTransferBusy() || usbSdTransferActive() ||
      backupRequestPending || backupRequestRunning || restoreRequestPending) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"The remote is busy with the SD card. Try again when it has finished\"}");
    return;
  }
  // Nothing else may use the card meanwhile.
  stopNetworkStack();
  String error;
  bool formatted = false;
  bool ok = formatSdCard(command.endsWith(" UNREADABLE"), formatted, error);
  Serial.printf("USB SD format: %s\n",
                !ok ? error.c_str() : formatted ? "ok" : "card is readable, left as it is");
  usbImportReply(port, ok
    ? String("{\"ok\":true,\"restarting\":true,\"formatted\":") + (formatted ? "true}" : "false}")
    : String("{\"ok\":false,\"error\":\"") + error + "\"}");
  port.flush();
  // Restart at once instead of through hardRestartPending: the loop could
  // still save the old devices and settings from memory to the empty card.
  if (activeDisplayDriver == 0) tft.waitDMA();
  delay(100);
  esp_rom_software_reset_system();
  while (true) delay(1000);
}

static void cancelUsbTransfer(Stream &port, UsbSerialSession &session) {
  clearUsbDownload(session);
  clearUsbUpload(session, true);
  usbImportReply(port, "{\"ok\":true,\"cancelled\":true}");
}

static void startFileUpload(Stream &port, UsbSerialSession &session, const String &command) {
  int pathEnd = command.indexOf(' ', 12);
  if (pathEnd < 0) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Missing USB file path or length\"}");
    return;
  }
  String path = command.substring(12, pathEnd);
  size_t length = (size_t)command.substring(pathEnd + 1).toInt();
  if (!usbWritableSdPath(path)) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"USB writes are not allowed for this path\"}");
    return;
  }
  clearUsbDownload(session);
  beginUsbFileUpload(port, session, path, length, false,
                     path == RUNTIME_CONFIG_PATH);
}

static void replyWithFileSize(Stream &port, const String &command) {
  // Lets Studio skip files the card already holds when preparing an SD
  // card over USB, instead of re-sending several megabytes every time.
  String path = command.substring(11);
  path.trim();
  if (!sdReady) sdReady = initSdStorage();
  if (!sdReady) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  bool exists = path.length() && SD.exists(path);
  uint32_t size = 0;
  if (exists) {
    File probe = SD.open(path, FILE_READ);
    if (probe) {
      size = (uint32_t)probe.size();
      probe.close();
    }
  }
  usbImportReply(port, String("{\"ok\":true,\"exists\":") + (exists ? "true" : "false") +
                       ",\"size\":" + String(size) + "}");
}

static void handleWebConfigCommand(Stream &port, const String &command) {
  if (command.endsWith(" URL")) {
    JsonDocument doc;
    doc["ok"] = true;
    doc["active"] = webConfigQrPageActive();
    doc["url"] = webConfigQrPageActive() ? webConfigUrl() : String("");
    doc["token"] = setupToken;
    doc["ip"] = WiFi.status() == WL_CONNECTED ? WiFi.localIP().toString()
                                              : WiFi.softAPIP().toString();
    String body;
    serializeJson(doc, body);
    usbImportReply(port, body);
    return;
  }
  bool on = command.endsWith(" ON");
  // Only flagged here. The loop opens or closes the page, because
  // openSettingsView() touches LVGL and that belongs to core 1.
  if (on) { usbWebConfigStartRequest = true; usbWebConfigStopRequest = false; }
  else { usbWebConfigStopRequest = true; usbWebConfigStartRequest = false; }
  usbImportReply(port, String("{\"ok\":true,\"requested\":\"") +
                 (on ? "on" : "off") + "\",\"token\":\"" + setupToken +
                 "\"}");
}

static void requestBrightnessPanel(Stream &port) {
  // Opens the brightness panel from the loop - for screenshots and tests.
  usbBrightnessPanelRequest = true;
  usbImportReply(port, "{\"ok\":true,\"requested\":\"brightness panel\"}");
}

static void requestOverlayDemo(Stream &port, const String &command) {
  // Shows the backup or restore overlay at a chosen percentage without
  // running a job, for screenshots: "backup 35", "restore 62" or "off".
  String args = command.substring(17);
  args.trim();
  int space = args.indexOf(' ');
  String mode = space >= 0 ? args.substring(0, space) : args;
  int percent = space >= 0 ? args.substring(space + 1).toInt() : 50;
  usbOverlayDemoMode = mode == "restore" ? 2 : (mode == "backup" ? 1 : 0);
  usbOverlayDemoPercent = (uint8_t)constrain(percent, 0, 100);
  usbOverlayDemoRequest = true;
  usbImportReply(port, String("{\"ok\":true,\"overlay\":\"") +
    (usbOverlayDemoMode == 2 ? "restore" : (usbOverlayDemoMode == 1 ? "backup" : "off")) +
    "\"}");
}

static void changeMenuStyle(Stream &port, const String &command) {
  // 0 OpenRemote, 1 OMOTE, 2 Stormy - saved exactly as the Menu Style
  // dropdown saves it.
  int style = command.substring(16).toInt();
  // 0 OpenRemote, 1 OMOTE; 2 (the old Stormy preview) is accepted as OpenRemote.
  if (style < 0 || style > 2) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Menu style must be 0 (OpenRemote) or 1 (OMOTE)\"}");
    return;
  }
  menuStyle = style == 1 ? 1 : 0;
  saveSettings();
  pendingUiRefresh = true;
  usbImportReply(port, String("{\"ok\":true,\"menuStyle\":") + String(style) + "}");
}

static void requestSettingsPage(Stream &port, const String &command) {
  String target = command.substring(15);
  target.trim();
  String pageTarget = target;
  if (pageTarget.endsWith("-bottom")) {
    pageTarget.remove(pageTarget.length() - 7);
  }
  // display-panel scrolls to the Panel card and opens Wake; display-bottom
  // scrolls there with every control closed.
  // "<page>-bottom" scrolls any page to its end once rendered.
  usbSettingsNavTarget = target == "display" ? 1
                       : target == "display-panel" ? 2
                       : target.endsWith("-bottom") ? 3 : 0;
  // Any settings page by name, so each one can be captured.
  SettingsView view = SETTINGS_HOME;
  if (pageTarget.startsWith("display")) view = SETTINGS_DISPLAY;
  else if (pageTarget == "wifi") view = SETTINGS_WIFI;
  else if (pageTarget == "bluetooth") view = SETTINGS_BLUETOOTH;
  else if (pageTarget == "clock") view = SETTINGS_CLOCK;
  else if (pageTarget == "buttons") view = SETTINGS_BUTTONS;
  else if (pageTarget == "battery") view = SETTINGS_BATTERY;
  else if (pageTarget == "backup") view = SETTINGS_BACKUP;
  else if (pageTarget.startsWith("about")) view = SETTINGS_ABOUT;
  else if (pageTarget == "debug") view = SETTINGS_DEBUG;
  usbSettingsNavView = (uint8_t)view;
  usbSettingsNavRequest = true;
  usbImportReply(port, String("{\"ok\":true,\"settings\":\"") + target + "\"}");
}

static void requestDevicePage(Stream &port, const String &command) {
  // Opens device <index>'s page the way the Devices picker does, for
  // screenshots; the loop builds the page once the UI is settled.
  int index = command.substring(13).toInt();
  if (index < 0 || index >= DEVICE_COUNT) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"No device at that index\"}");
    return;
  }
  pendingDeviceOpen = (int8_t)index;
  usbImportReply(port, String("{\"ok\":true,\"device\":\"") + devices[index].name + "\"}");
}

static void requestDevicePicker(Stream &port) {
  usbDevicePickerRequest = true;
  usbImportReply(port, "{\"ok\":true,\"requested\":\"device picker\"}");
}

static void simulateMedia(Stream &port, const String &command) {
  // Pretends something is (or is not) playing, so media widgets can be
  // captured in both states.
  bool on = command.endsWith(" ON");
  nowPlaying.valid = on;
  nowPlaying.playing = on;
  strlcpy(nowPlaying.title, on ? "Demo Title - Sample Track" : "", sizeof(nowPlaying.title));
  strlcpy(nowPlaying.subtitle, on ? "Demo Artist" : "", sizeof(nowPlaying.subtitle));
  strlcpy(nowPlaying.source, on ? "Demo App" : "", sizeof(nowPlaying.source));
  nowPlaying.position = on ? 42 : 0;
  nowPlaying.duration = on ? 213 : 0;
  nowPlaying.positionAtMs = millis();
  nowPlayingDirty = true;
  usbImportReply(port, String("{\"ok\":true,\"media\":\"") + (on ? "playing" : "idle") + "\"}");
}

static void requestWidgetOpen(Stream &port, const String &command) {
  int index = command.substring(17).toInt();
  if (index < 0 || index > 20) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Widget index must be 0 to 20\"}");
    return;
  }
  usbWidgetOpenRequest = (int8_t)index;
  usbImportReply(port, String("{\"ok\":true,\"widget\":") + String(index) + "}");
}

static void requestChargeDemo(Stream &port) {
  usbChargeDemoRequest = true;
  usbImportReply(port, "{\"ok\":true,\"requested\":\"charging overlay\"}");
}

static void requestScreenshot() {
  // Answered from the loop once the snapshot is on the card.
  usbScreenshotRequest = true;
}

static void requestDelayedScreenshot() {
  // The command itself makes the Activities page show its USB-connected
  // notice for USB_LINK_IDLE_MS. Capture after that notice has cleared, with
  // enough margin for the normal page repaint to complete.
  usbScreenshotAtMs = millis() + USB_LINK_IDLE_MS + 1000UL;
}

static void replyWithBackupStatus(Stream &port) {
  // The queued job's state, with the same fields as /api/backups/progress.
  bool busy = backupRequestPending || backupRequestRunning || restoreRequestPending;
  JsonDocument doc;
  doc["ok"] = true;
  doc["running"] = busy;
  doc["phase"] = busy ? lcdBackupPhase : "";
  doc["name"] = backupRequestName;
  doc["error"] = backupRequestError;
  doc["restarting"] = (bool)restoreNeedsRestart;
  String body;
  serializeJson(doc, body);
  usbImportReply(port, body);
}

static void queueBackup(Stream &port) {
  // Writes a full backup to /backups, queued like a restore below. Studio
  // follows it with ORUSB BACKUPSTATUS and reads the file it names.
  if (!sdReady) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  if (sdBusyWithBackupJob()) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"The remote is already busy with a backup\"}");
    return;
  }
  backupRequestName[0] = '\0';
  backupRequestError[0] = '\0';
  backupRequestOrigin = "Started from Studio";
  backupRequestPending = true;
  usbImportReply(port, "{\"ok\":true,\"started\":true}");
}

static void queueRestore(Stream &port, const String &command) {
  // Applies a backup already sitting in /backups, so Studio can copy a
  // backup over USB and have the remote install it straight away.
  //
  // Queued for the loop exactly like POST /api/backups/restore rather than
  // run here. Calling restoreLcdFullBackup() inline restored correctly but
  // drew nothing: the "Restoring backup" overlay, its progress bar and ring
  // are raised by serviceQueuedBackup(), so a Studio restore ran with the
  // LCD sitting on whatever page it was on. Studio follows this with
  // ORUSB BACKUPSTATUS until the job is finished.
  String name = command.substring(14);
  name.trim();
  if (!sdReady) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  String clean = sanitizeBackupFileName(name);
  if (!clean.length()) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Invalid backup filename\"}");
    return;
  }
  if (backupRequestPending || backupRequestRunning || restoreRequestPending) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"The remote is already busy with a backup\"}");
    return;
  }
  strlcpy(restoreRequestName, clean.c_str(), sizeof(restoreRequestName));
  backupRequestName[0] = '\0';
  backupRequestError[0] = '\0';
  backupRequestOrigin = "Started from Studio";
  restoreRequestPending = true;
  Serial.printf("USB restore: %s queued for the Arduino loop\n", clean.c_str());
  usbImportReply(port, String("{\"ok\":true,\"started\":true,\"name\":\"") + clean + "\"}");
}

static void resetToFactory(Stream &port) {
  // Recovery path for a remote that cannot be reached over Wi-Fi at all.
  if (!sdReady) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return;
  }
  bool ok = performFactoryReset();
  Serial.printf("USB factory reset: %s\n", ok ? "ok" : "failed");
  usbImportReply(port, ok
    ? "{\"ok\":true,\"restarting\":true}"
    : "{\"ok\":false,\"error\":\"Factory reset could not rebuild user folders\"}");
  if (ok) hardRestartPending = true;
}

static void startIrFileUpload(Stream &port, UsbSerialSession &session, const String &command) {
  // 13, not 14. "ORUSB IRFILE " is thirteen characters, so the filename
  // starts at index 13 - starting at 14 silently ate its first character and
  // every Studio import landed one letter short: Studio sent
  // Ir_Plus_S_SONY_STR_DB2000_2078c337.ir and the remote saved
  // r_Plus_S_SONY_STR_DB2000_2078c337.ir. Every other ORUSB command already
  // uses an offset equal to its own prefix length; this was the only one out
  // of step, which is why nothing else lost a character.
  static const size_t IRFILE_PREFIX_LENGTH = sizeof("ORUSB IRFILE ") - 1;
  int nameEnd = command.indexOf(' ', IRFILE_PREFIX_LENGTH);
  if (nameEnd < 0) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Missing .ir filename or length\"}");
    return;
  }
  String fileName = command.substring(IRFILE_PREFIX_LENGTH, nameEnd);
  size_t length = (size_t)command.substring(nameEnd + 1).toInt();
  clearUsbDownload(session);
  beginUsbIrUpload(port, session, fileName, length);
}

static void handleUsbCommand(Stream &port, UsbSerialSession &session, String command) {
  bool wasLinked = usbStudioLinkActive();
  lastUsbStudioActivityMs = millis();
  // Repaint the moment the link appears so the USB screen is up before any
  // long transfer starts, and again when it lapses back to normal.
  if (!wasLinked && pages[currentPage].kind == PAGE_ACTIVITIES) pendingUiRefresh = true;
  command.trim();
  if (command == "ORUSB PING") {
    replyToPing(port, session);
  } else if (command == "ORUSB STATUS") {
    usbImportReply(port, buildStatusJson());
  } else if (command == "ORUSB PREPARESD") {
    prepareSdCard(port);
  } else if (command == "ORUSB FORMATSD" || command == "ORUSB FORMATSD UNREADABLE") {
    formatSdCardAndRestart(port, command);
  } else if (command == "ORUSB NEXT") {
    serviceUsbDownload(port, session);
  } else if (command == "ORUSB CANCEL") {
    cancelUsbTransfer(port, session);
  } else if (command.startsWith("ORUSB READ ")) {
    beginUsbSdFileDownload(port, session, command.substring(11));
  } else if (command.startsWith("ORUSB WRITE ")) {
    startFileUpload(port, session, command);
  } else if (command.startsWith("ORUSB STAT ")) {
    replyWithFileSize(port, command);
  } else if (command == "ORUSB WEBCONFIG ON" || command == "ORUSB WEBCONFIG OFF" ||
             command == "ORUSB WEBCONFIG URL") {
    handleWebConfigCommand(port, command);
  } else if (command == "ORUSB BRIGHTNESSPANEL") {
    requestBrightnessPanel(port);
  } else if (command.startsWith("ORUSB OVERLAYDEMO")) {
    requestOverlayDemo(port, command);
  } else if (command.startsWith("ORUSB MENUSTYLE ")) {
    changeMenuStyle(port, command);
  } else if (command.startsWith("ORUSB SETTINGS ")) {
    requestSettingsPage(port, command);
  } else if (command.startsWith("ORUSB DEVICE ")) {
    requestDevicePage(port, command);
  } else if (command == "ORUSB DEVICEPICKER") {
    requestDevicePicker(port);
  } else if (command == "ORUSB MEDIADEMO ON" || command == "ORUSB MEDIADEMO OFF") {
    simulateMedia(port, command);
  } else if (command.startsWith("ORUSB WIDGETOPEN ")) {
    requestWidgetOpen(port, command);
  } else if (command == "ORUSB CHARGEDEMO") {
    requestChargeDemo(port);
  } else if (command == "ORUSB SCREENSHOT") {
    requestScreenshot();
  } else if (command == "ORUSB SCREENSHOTDELAY") {
    requestDelayedScreenshot();
  } else if (command == "ORUSB BACKUPSTATUS") {
    replyWithBackupStatus(port);
  } else if (command == "ORUSB BACKUP") {
    queueBackup(port);
  } else if (command.startsWith("ORUSB RESTORE ")) {
    queueRestore(port, command);
  } else if (command == "ORUSB FACTORYRESET") {
    resetToFactory(port);
  } else if (command.startsWith("ORUSB IRFILE ")) {
    startIrFileUpload(port, session, command);
  }
}

void serviceUsbSerialImport(Stream &port, UsbSerialSession &session) {
  // Bulk file data is consumed by serviceUsbUpload()/serviceUsbDownload()
  // and never reaches handleUsbCommand(), which was the only place stamping
  // activity. So during the very transfers this is meant to protect - a
  // multi-minute index.html copy - the link went "idle" after 12s, the USB
  // screen reverted to No Activities and the sleep guards lapsed. Stamp on
  // an in-flight transfer, or on incoming bytes once a link is established.
  if (session.uploadExpected > 0 || session.downloadTotal > 0 ||
      (lastUsbStudioActivityMs != 0 && port.available())) {
    lastUsbStudioActivityMs = millis();
  }
  if (serviceUsbUpload(port, session)) return;

  size_t budget = USB_IO_BUDGET_BYTES;
  while (budget-- && port.available()) {
    char c = (char)port.read();
    if (c == '\r') continue;
    if (c != '\n') {
      if (session.commandLine.length() < 180) session.commandLine += c;
      continue;
    }
    String command = session.commandLine;
    session.commandLine = "";
    handleUsbCommand(port, session, command);
    if (session.uploadExpected) break;
  }
  serviceUsbUpload(port, session);
}
