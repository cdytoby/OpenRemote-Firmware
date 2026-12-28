#include "usb/usb_download.h"

#include <Arduino.h>
#include <SD.h>

#include "backup/backup_list.h"
#include "bluetooth/bluetooth_records.h"
#include "display/screenshot.h"
#include "model/runtime_config.h"
#include "power/battery_log.h"
#include "settings/settings_store.h"
#include "storage/sd_card.h"
#include "usb/usb_serial.h"
#include "usb/usb_upload.h"
#include "web/webconfig_page.h"

// For backups, which are several megabytes: with small chunks the wait for each
// request takes far longer than the data. The most Studio accepts.
static const size_t USB_BACKUP_CHUNK_BYTES = 4096;

void clearUsbDownload(UsbSerialSession &session) {
  if (session.downloadFile) session.downloadFile.close();
  session.downloadTotal = 0;
  session.downloadSent = 0;
  session.downloadLastProgressMs = 0;
}

void beginUsbSdFileDownload(Stream &port, UsbSerialSession &session, const String &path) {
  clearUsbDownload(session);
  bool allowedPath = path == WEB_CONFIG_PATH || path == RUNTIME_CONFIG_PATH ||
                     path == SETTINGS_PATH || path == CREDENTIALS_PATH ||
                     path == BLUETOOTH_PATH || path == LCD_SCREENSHOT_PATH ||
                     path == BATTERY_LOG_PATH || path == BATTERY_LOG_OLD_PATH ||
                     (path.endsWith(".json") &&
                      path == String("/backups/") + sanitizeBackupFileName(path));
  if (!sdReady || !allowedPath || !SD.exists(path)) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Requested SD file is unavailable\"}");
    return;
  }
  if (path == RUNTIME_CONFIG_PATH && !exportRuntimeConfig()) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Could not read the configuration\"}");
    return;
  }
  session.downloadFile = SD.open(path == RUNTIME_CONFIG_PATH ? String(RUNTIME_EXPORT_PATH) : path,
                                 FILE_READ);
  if (!session.downloadFile) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"Could not open SD file\"}");
    return;
  }
  session.downloadTotal = session.downloadFile.size();
  session.downloadSent = 0;
  session.downloadChunk = path.startsWith("/backups/") ? USB_BACKUP_CHUNK_BYTES : USB_IO_CHUNK_BYTES;
  session.downloadLastProgressMs = millis();
  port.print("ORUSB FILE ");
  port.print((uint32_t)session.downloadTotal);
  port.println(" CHUNKED");
}

void serviceUsbDownload(Stream &port, UsbSerialSession &session) {
  if (!session.downloadFile) return;
  if (session.downloadSent >= session.downloadTotal) {
    clearUsbDownload(session);
    port.println("ORUSB DONE");
    return;
  }
  int writable = port.availableForWrite();
  if (writable <= 0) {
    if ((uint32_t)(millis() - session.downloadLastProgressMs) > USB_UPLOAD_IDLE_TIMEOUT_MS) {
      clearUsbDownload(session);
    }
    return;
  }

  static uint8_t buffer[USB_BACKUP_CHUNK_BYTES];   // too large for the stack
  size_t wanted = min(session.downloadChunk, session.downloadTotal - session.downloadSent);
  size_t got = session.downloadFile.read(buffer, wanted);
  if (!got) {
    clearUsbDownload(session);
    usbImportReply(port, "{\"ok\":false,\"error\":\"SD read failed during USB download\"}");
    return;
  }
  port.print("ORUSB DATA ");
  port.print((uint32_t)session.downloadSent);
  port.print(' ');
  port.println((uint16_t)got);
  port.write(buffer, got);
  port.write('\n');
  session.downloadSent += got;
  session.downloadLastProgressMs = millis();
  if (session.downloadSent >= session.downloadTotal) {
    clearUsbDownload(session);
    port.println("ORUSB DONE");
  }
}
