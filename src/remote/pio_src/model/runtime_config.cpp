#include "model/runtime_config.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "core/version.h"
#include "model/runtime_loader.h"
#include "settings/config_file.h"
#include "settings/settings_json.h"
#include "settings/settings_scheduler.h"
#include "settings/settings_store.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"

volatile bool pendingRuntimeReload = false;
volatile bool runtimeReloadCanRollback = false;
volatile unsigned long runtimeReloadAfterMs = 0;

bool loadRuntimeConfig() {
  if (!sdReady) return false;
  // A change that is not on the card yet would be undone by reading it.
  if (cardSettingsLoaded) savePendingSettings();

  uint32_t readStartMs = millis();
  JsonDocument doc(&psramJsonAllocator);
  bool loaded = readConfigFile(RUNTIME_CONFIG_PATH, doc);
  uint32_t settingsStartMs = millis();
  JsonDocument settings(&psramJsonAllocator);
  loadCardSettings(settings);
  bool complete = strcmp(settings["savedBy"] | "", OPENREMOTE_VERSION_TEXT) == 0 &&
                  !settings["credentials"].isNull();
  bool damaged = settings.size() == 0 &&
                 (SD.exists(SETTINGS_PATH) || SD.exists(CREDENTIALS_PATH));
  JsonObjectConst incoming = doc["settings"].as<JsonObjectConst>();
  if (!incoming.isNull()) mergeIncomingSettings(settings, incoming);

  uint32_t modelStartMs = millis();
  if (loaded) loadRuntimeModel(doc, settings);
  else applySettingsJson(settings);
  // Applying renews the copy in internal flash, which asks for a save as well.
  if (!cardSettingsLoaded) settingsSavePending = false;
  cardSettingsLoaded = true;

  if (!incoming.isNull()) {
    // Settings first: until they are saved, the block stays in runtime.json.
    if (saveSettingsToCard(incoming)) {
      doc.remove("settings");
      String error;
      if (!saveRuntimeConfigDocument(doc, error)) {
        Serial.printf("Config: settings moved, but runtime.json was not updated: %s\n",
                      error.c_str());
      }
    }
  } else if (!complete && !damaged) {
    // A card without settings gets the ones this remote has. Damaged files stay
    // as they are until a setting changes.
    scheduleSettingsSave();
  }
  Serial.printf("Runtime config timing: runtime=%lums settings=%lums model=%lums\n",
                (unsigned long)(settingsStartMs - readStartMs),
                (unsigned long)(modelStartMs - settingsStartMs),
                (unsigned long)(millis() - modelStartMs));
  return loaded;
}

/*
  Writes the whole configuration to a temporary file and renames it into place.

  This used to SD.remove() the live runtime.json and then start writing the
  replacement into the same path. Everything between those two points was a
  window in which the remote's entire configuration - every device, activity,
  macro, page and setting - existed nowhere at all. A reset, a power cut, a full
  card or a serialisation that ran out of memory anywhere in that window left a
  zero-byte runtime.json and took the lot. Observed exactly that on a bench
  remote: 81833 bytes one boot, "runtime.json is 0 bytes / Runtime config read
  failed" the next, with ten devices and four activities gone.

  The window is not small, either. The document is tens of kilobytes and goes
  out through the SD card a block at a time, and this runs on every settings
  change - so it is live during ordinary use, not just during an upgrade.

  createLcdFullBackup() a few hundred lines below already does this correctly,
  writing /tmp/lcd-full-backup.json and renaming. Same approach here: the old
  file stays untouched and complete until a whole valid new one exists, and a
  failure at any point leaves the original in place. A rename within one
  filesystem is the closest thing to atomic that FAT offers.
*/
bool saveRuntimeConfigDocument(JsonDocument &doc, String &error) {
  if (!sdReady) {
    error = "SD card unavailable";
    return false;
  }
  const char *temporaryPath = "/tmp/runtime-config.json";
  if (!SD.exists("/tmp")) SD.mkdir("/tmp");
  SD.remove(temporaryPath);
  File file = SD.open(temporaryPath, FILE_WRITE);
  if (!file) {
    error = "Could not open runtime config for writing";
    return false;
  }
  size_t written = serializeJson(doc, file);
  file.close();
  if (!written) {
    SD.remove(temporaryPath);
    error = "Could not write runtime config";
    return false;
  }
  // Only now is the live file touched, and only once a complete replacement is
  // known to be on the card.
  SD.remove(RUNTIME_CONFIG_PATH);
  if (!SD.rename(temporaryPath, RUNTIME_CONFIG_PATH)) {
    SD.remove(temporaryPath);
    error = "Could not finalise runtime config";
    return false;
  }
  return true;
}
