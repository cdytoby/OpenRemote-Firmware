#include "settings/config_file.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "settings/config_file_lock.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_files.h"

/*
  Settings on the SD card.

  The card is where settings live. Internal flash only keeps a copy, renewed
  from the card at every start, for what is needed before the card can be read
  (the display) and for a start without a card.

    /config/settings.json     everything that is not secret
    /config/credentials.json  Wi-Fi networks and logins, in readable form
    /config/bluetooth.json    Bluetooth pairings, per remote
    /config/*.previous.json   the version before, used if a file is damaged

  runtime.json holds what is set up: devices, activities, macros, pages. A
  "settings" block in it is something that has just arrived, from a WebConfig
  sync, a restored backup or a card used with firmware before 7.1.
  loadRuntimeConfig() moves it into the files above. WebConfig, Studio and
  backups still see one document: composeSettings() puts the block back in.
*/
bool readConfigFile(const char *path, JsonDocument &doc) {
  if (!SD.exists(path)) return false;
  File file = SD.open(path, FILE_READ);
  if (!file) return false;
  size_t rawSize = 0;
  uint8_t *raw = readSdFileToPsramBuffer(file, rawSize);
  file.close();
  if (!raw) return false;
  DeserializationError error = deserializeJson(doc, raw, rawSize);
  free(raw);
  if (!error && doc.is<JsonObject>()) return true;
  Serial.printf("Config: %s is damaged (%s)\n", path, error.c_str());
  doc.clear();
  return false;
}

static String previousConfigPath(const char *path) {
  String previous(path);
  previous.replace(".json", ".previous.json");
  return previous;
}

// Leaves an empty object when neither the file nor the version before can be read.
bool loadConfigFile(const char *path, JsonDocument &doc) {
  ConfigFileLock lock;
  if (readConfigFile(path, doc)) return true;
  if (readConfigFile(previousConfigPath(path).c_str(), doc)) {
    Serial.printf("Config: using the previous version of %s\n", path);
    return true;
  }
  doc.to<JsonObject>();
  return false;
}

// Writes only when the content differs, and never leaves the card without a
// complete version of the file.
bool saveConfigFile(const char *path, JsonDocument &doc) {
  ConfigFileLock lock;
  size_t size = measureJsonPretty(doc);
  char *text = static_cast<char *>(psramFound() ? ps_malloc(size + 1) : malloc(size + 1));
  if (!text) return false;
  bool ok = serializeJsonPretty(doc, text, size + 1) == size;
  if (ok && SD.exists(path)) {
    File current = SD.open(path, FILE_READ);
    if (current && current.size() == size) {
      size_t rawSize = 0;
      uint8_t *raw = readSdFileToPsramBuffer(current, rawSize);
      bool same = raw && rawSize == size && memcmp(raw, text, size) == 0;
      free(raw);
      if (same) {
        current.close();
        free(text);
        return true;
      }
    }
    if (current) current.close();
  }
  static const char *temporaryPath = "/tmp/config.part";
  if (ok) {
    if (!SD.exists("/tmp")) SD.mkdir("/tmp");
    if (!SD.exists("/config")) SD.mkdir("/config");
    File file = SD.open(temporaryPath, FILE_WRITE);
    ok = file && file.write(reinterpret_cast<const uint8_t *>(text), size) == size;
    if (file) file.close();
  }
  free(text);
  if (ok) {
    File check = SD.open(temporaryPath, FILE_READ);
    ok = check && check.size() == size;
    if (check) check.close();
  }
  if (ok) {
    String previous = previousConfigPath(path);
    // A damaged file must not replace the good version before it.
    JsonDocument current(&psramJsonAllocator);
    bool hadCurrent = readConfigFile(path, current);
    if (!hadCurrent) SD.remove(path);
    if (hadCurrent) {
      SD.remove(previous);
      ok = SD.rename(path, previous);
    }
    if (ok && !SD.rename(temporaryPath, path)) {
      if (hadCurrent) SD.rename(previous, path);
      ok = false;
    }
  }
  if (!ok) SD.remove(temporaryPath);
  Serial.printf("Config: %s %s\n", path, ok ? "saved" : "could not be saved");
  return ok;
}
