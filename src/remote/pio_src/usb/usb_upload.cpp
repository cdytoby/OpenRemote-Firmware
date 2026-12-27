#include "usb/usb_upload.h"

#include <Arduino.h>
#include <SD.h>

#include "core/version.h"
#include "infrared/ir_device_index.h"
#include "irdb/irdb_metadata.h"
#include "model/runtime_config.h"
#include "storage/file_validation.h"
#include "storage/sd_card.h"
#include "usb/usb_serial.h"
#include "web/web_transfer.h"
#include "web/webconfig_page.h"

static const size_t USB_IMPORT_MAX_BYTES = 4UL * 1024UL * 1024UL;

// The IR database is the one thing that legitimately dwarfs everything else
// this link carries. 4MB is the right ceiling for a WebConfig page or a .ir
// device file - it is a sanity check against a mis-picked file, not a capacity
// limit - but a real database is over a hundred megabytes, so it needs its own.
// Still bounded: this refuses a file larger than any database Studio builds,
// rather than trusting whatever length arrives.
static const size_t USB_IRDB_MAX_BYTES = 512UL * 1024UL * 1024UL;

// A full backup embeds every theme, wallpaper and icon as base64 and is
// routinely 7MB or more, so the 4MB sanity cap refused Studio's Load Backup
// before a byte moved. 64MB is well past any backup the remote or WebConfig
// writes while still refusing a mis-picked file.
static const size_t USB_BACKUP_MAX_BYTES = 64UL * 1024UL * 1024UL;

static String sanitizeUsbFileName(const String &input) {
  String output;
  output.reserve(64);
  for (size_t i = 0; i < input.length() && output.length() < 56; i++) {
    char c = input[i];
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '-' || c == '_') {
      output += c;
    } else if (c == '.' && output.length() > 0) {
      output += c;
    } else if (output.length() && output[output.length() - 1] != '_') {
      output += '_';
    }
  }
  output.trim();
  while (output.endsWith("_")) output.remove(output.length() - 1);
  if (!output.length()) output = "ir_device";
  if (!output.endsWith(".ir") && !output.endsWith(".IR")) output += ".ir";
  return output;
}

void clearUsbUpload(UsbSerialSession &session, bool removePartial) {
  if (session.uploadFile) session.uploadFile.close();
  if (removePartial && session.uploadTempPath.length()) SD.remove(session.uploadTempPath);
  session.uploadTempPath = "";
  session.uploadFinalPath = "";
  session.uploadExpected = 0;
  session.uploadReceived = 0;
  session.uploadNextAck = 0;
  session.uploadLastDataMs = 0;
  session.uploadIsIrFile = false;
  session.uploadIsRuntimeConfig = false;
}

static void failUsbUpload(Stream &port, UsbSerialSession &session, const String &error) {
  clearUsbUpload(session, true);
  usbImportReply(port, String("{\"ok\":false,\"error\":\"") + error + "\"}");
}

bool beginUsbFileUpload(Stream &port, UsbSerialSession &session,
                        const String &finalPath, size_t length,
                        bool isIrFile, bool isRuntimeConfig) {
  if (!sdReady) {
    usbImportReply(port, "{\"ok\":false,\"error\":\"SD card unavailable\"}");
    return false;
  }
  size_t limit = (finalPath == IRDB_PATH) ? USB_IRDB_MAX_BYTES
               : finalPath.startsWith("/backups/") ? USB_BACKUP_MAX_BYTES
               : USB_IMPORT_MAX_BYTES;
  if (length == 0 || length > limit) {
    // Says which limit and what was offered, because "too large" alone sent
    // someone hunting through Studio for a fault that was a constant here.
    usbImportReply(port, String("{\"ok\":false,\"error\":\"USB payload is empty or "
                               "too large - ") + String((unsigned long)length) +
                         " bytes offered, limit " + String((unsigned long)limit) + "\"}");
    return false;
  }

  clearUsbUpload(session, true);
  session.uploadFinalPath = finalPath;
  session.uploadTempPath = session.uploadFinalPath + ".part";
  SD.remove(session.uploadTempPath);
  session.uploadFile = SD.open(session.uploadTempPath, FILE_WRITE);
  if (!session.uploadFile) {
    clearUsbUpload(session, false);
    usbImportReply(port, "{\"ok\":false,\"error\":\"Could not open temporary SD file\"}");
    return false;
  }
  session.uploadExpected = length;
  session.uploadReceived = 0;
  session.uploadNextAck = min(length, USB_UPLOAD_WINDOW_BYTES);
  session.uploadLastDataMs = millis();
  session.uploadOverflowBaseline = usbSerialRxOverflows;
  session.uploadIsIrFile = isIrFile;
  session.uploadIsRuntimeConfig = isRuntimeConfig;
  usbImportReply(port, String("READY ") + String(USB_UPLOAD_WINDOW_BYTES));
  return true;
}

bool beginUsbIrUpload(Stream &port, UsbSerialSession &session,
                      const String &fileName, size_t length) {
  return beginUsbFileUpload(port, session,
    String("/devices/") + sanitizeUsbFileName(fileName), length, true, false);
}

bool uploadedIrFileLooksValid(const String &path) {
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  String header;
  header.reserve(96);
  while (file.available() && header.length() < 96) header += (char)file.read();
  file.close();
  return header.indexOf("Filetype: IR signals file") >= 0;
}

bool usbWritableSdPath(const String &path) {
  if (!path.startsWith("/") || path.indexOf("..") >= 0 ||
      path.indexOf('\\') >= 0 || path.indexOf(' ') >= 0) return false;
  if (path == RUNTIME_CONFIG_PATH || path == WEB_CONFIG_PATH ||
      path == "/config/version.json") return true;
  // The infrared database, so OpenRemote Studio can install it over USB on a
  // remote that is not on Wi-Fi. Exactly one path, not a prefix: this is the
  // largest file the card ever holds and there is no reason to allow anything
  // else under /irdb, which the remote otherwise treats as read-only content
  // it did not write.
  if (path == IRDB_PATH) return true;
  if (path.startsWith("/icons/Default/") &&
      (path.endsWith(".png") || path.endsWith(".jpg") ||
       path.endsWith(".jpeg") || path.endsWith(".html"))) return true;
  // Default theme assets. /icons/Default was allowed but this was not, so
  // Studio could install the Default icons onto a blank card over USB and
  // then be refused on the very next file with "USB writes are not allowed
  // for this path" - which looked like a corrupt or wrongly formatted card
  // rather than a missing permission. Same read-only factory content as the
  // icons above: the wallpaper the LCD renders, its preview, and themes.json.
  if (path.startsWith("/themes/Default/") &&
      (path.endsWith(".rgb565") || path.endsWith(".png") ||
       path.endsWith(".jpg") || path.endsWith(".jpeg") ||
       path.endsWith(".json"))) return true;
  if (path.startsWith("/widgets/Wallpapers/") &&
      (path.endsWith(".rgb565") || path.endsWith(".png") ||
       path.endsWith(".jpg") || path.endsWith(".jpeg") ||
       path.endsWith(".json"))) return true;
  // Backup files, so Studio can restore a saved configuration onto a remote
  // whose web UI is unreachable. Content is validated by Studio before it is
  // sent and by the restore path before it is applied; this only decides
  // where a USB write may land. (Flipper .ir device files have their own
  // dedicated ORUSB IRFILE command and do not go through here.)
  //
  // .ir is allowed alongside .json because WebConfig names its per-device
  // learned export "<Device>.ir" while the contents are OpenRemote JSON, not
  // a Flipper signals file. Restoring one has to land in /backups - it is
  // configuration, not something the IR sender reads from /devices - and
  // allowing only .json here refused it with "USB writes are not allowed for
  // this path" after the restore path itself had already been taught to
  // accept it.
  if (path.startsWith("/backups/") &&
      (path.endsWith(".json") || path.endsWith(".ir"))) return true;
  return false;
}

static void finishUsbFileUpload(Stream &port, UsbSerialSession &session) {
  if (session.uploadFile) session.uploadFile.close();
  String tempPath = session.uploadTempPath;
  String finalPath = session.uploadFinalPath;
  size_t received = session.uploadReceived;
  bool isIrFile = session.uploadIsIrFile;
  bool isRuntimeConfig = session.uploadIsRuntimeConfig;

  if (isIrFile && !uploadedIrFileLooksValid(tempPath)) {
    failUsbUpload(port, session, "USB payload is not a valid .ir file");
    return;
  }
  String parseReason;
  if (isRuntimeConfig && !jsonFileParsesCompletely(tempPath, parseReason)) {
    failUsbUpload(port, session,
      "USB payload is not valid runtime JSON: " + parseReason);
    return;
  }
  if (finalPath == WEB_CONFIG_PATH && !uploadedWebConfigLooksValid(tempPath)) {
    failUsbUpload(port, session, "USB payload is not a valid OpenRemote WebConfig");
    return;
  }
  /*
    The IR database, which arrived with no arrival check at all.

    Every other category here is verified, and the HTTP upload path checks this
    one - but the USB route did not, so a mis-picked file could be renamed over
    a working database and only be discovered when the search stopped finding
    anything. Sixteen bytes is the whole test: a SQLite file begins with a fixed
    seventeen byte string, and a database that does not is not one.

    Deliberately not a whole-file checksum. This file is over 200MB, and reading
    all of it here would hold the USB task long enough to trip the task watchdog
    - which is exactly the fault that cost three firmware revisions on the HTTP
    side. The transfer protocol already acknowledges every window, so truncation
    is caught on the wire rather than by re-reading the card.
  */
  if (finalPath == IRDB_PATH) {
    File probe = SD.open(tempPath, FILE_READ);
    char header[16] = {0};
    if (probe) { probe.read((uint8_t *)header, sizeof(header)); probe.close(); }
    if (received < 65536UL || memcmp(header, "SQLite format 3", 15) != 0) {
      failUsbUpload(port, session,
        "USB payload is not an OpenRemote.irdb database");
      return;
    }
  }
  // Backups were the one upload category with no arrival check at all. A file
  // that landed truncated or corrupt was renamed into /backups as if it were
  // sound, and only failed much later at restore - by which point the good
  // copy on the computer had been overwritten. Every other category is
  // verified here; this one now is too. The parse is the whole test: a
  // backup that does not deserialize cannot be restored by anything.
  // Says which of the two it was. "Did not arrive" was an assumption, and a
  // wrong one whenever the transfer had in fact completed byte for byte.
  if (finalPath.startsWith("/backups/") && !jsonFileParsesCompletely(tempPath, parseReason)) {
    failUsbUpload(port, session,
      "The backup would not parse on the remote and was not saved: " + parseReason);
    return;
  }
  SD.remove(finalPath);
  if (!SD.rename(tempPath, finalPath)) {
    failUsbUpload(port, session, "Could not finish writing SD file");
    return;
  }

  clearUsbUpload(session, false);
  if (isIrFile) {
    rememberSavedIrDeviceFile(finalPath);
    loadRuntimeConfig();
  }
  if (isRuntimeConfig) loadRuntimeConfig();
  Serial.printf("USB file import: %s (%u byte(s))\n",
                finalPath.c_str(), (unsigned)received);
  String response = String("{\"ok\":true,\"firmwareVersion\":\"") +
    OPENREMOTE_VERSION_TEXT + "\",\"path\":\"" + finalPath + "\"";
  if (isIrFile) response += ",\"deviceFileCount\":" + String(countSavedIrDeviceFiles());
  response += "}";
  usbImportReply(port, response);
}

bool serviceUsbUpload(Stream &port, UsbSerialSession &session) {
  if (session.uploadExpected == 0) return false;
  if ((uint32_t)(millis() - session.uploadLastDataMs) > USB_UPLOAD_IDLE_TIMEOUT_MS) {
    // Report how far the file got and whether the UART driver dropped bytes.
    // A stall with a non-zero overflow count is lost data on the wire, not a
    // sleeping remote or a failed SD write.
    failUsbUpload(port, session,
      String("USB payload timed out after ") + String((uint32_t)session.uploadReceived) +
      " of " + String((uint32_t)session.uploadExpected) + " byte(s); " +
      String((uint32_t)(usbSerialRxOverflows - session.uploadOverflowBaseline)) +
      " UART receive overflow(s) during this transfer");
    return false;
  }

  uint8_t buffer[USB_IO_CHUNK_BYTES];
  size_t budget = USB_IO_BUDGET_BYTES;
  while (budget && session.uploadReceived < session.uploadExpected && port.available()) {
    size_t wanted = min((size_t)port.available(), sizeof(buffer));
    wanted = min(wanted, session.uploadExpected - session.uploadReceived);
    wanted = min(wanted, budget);
    size_t got = 0;
    while (got < wanted) {
      int value = port.read();
      if (value < 0) break;
      buffer[got++] = (uint8_t)value;
    }
    if (!got) break;
    // Guarded like every HTTP upload: the card glitches about once per 800KB
    // and FatFs then refuses every later write on that handle, so a plain
    // write() failed a multi-megabyte backup or database part way through.
    if (!writeUploadChunkToSd(session.uploadFile, session.uploadReceived, buffer, got)) {
      failUsbUpload(port, session, "SD write failed during USB upload");
      return false;
    }
    session.uploadReceived += got;
    session.uploadLastDataMs = millis();
    budget -= got;
  }

  if (session.uploadReceived == session.uploadExpected) {
    finishUsbFileUpload(port, session);
    return false;
  }
  if (session.uploadReceived >= session.uploadNextAck) {
    usbImportReply(port, String("ACK ") + String(session.uploadReceived));
    session.uploadNextAck = min(session.uploadExpected,
      session.uploadReceived + USB_UPLOAD_WINDOW_BYTES);
  }
  return true;
}
