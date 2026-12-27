#include "backup/backup_create.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "backup/backup_files.h"
#include "backup/backup_progress_writer.h"
#include "backup/embedded_files.h"
#include "backup/remote_records.h"
#include "clock/wall_clock.h"
#include "core/version.h"
#include "infrared/ir_device_files.h"
#include "model/runtime_config.h"
#include "model/runtime_storage.h"
#include "settings/settings_store.h"
#include "settings/user_settings.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_card.h"
#include "storage/sd_files.h"
#include "ui/backup_progress.h"
#include "web/webconfig_page.h"

// Backups need *some* date even if the system clock somehow still isn't
// valid. applyClockMode() now seeds the real clock with the same ladder
// (manual time, else defaultClockSeedEpoch()), so this is normally just
// time(nullptr) - it stays as a belt-and-braces guard so a backup can never
// be stamped "Date unavailable".
static time_t backupTimestampNow() {
  time_t now = time(nullptr);
  if (now >= 1700000000) return now;
  if (manualClockEpoch > 0) return (time_t)manualClockEpoch;
  return defaultClockSeedEpoch();
}

static void backupDateStrings(char *fileStamp, size_t fileStampSize,
                              char *exportedAt, size_t exportedAtSize) {
  time_t now = backupTimestampNow();
  tm local = {};
  if (localtime_r(&now, &local)) {
    strftime(fileStamp, fileStampSize, "%Y-%m-%d_%H-%M-%S", &local);
    strftime(exportedAt, exportedAtSize, "%Y-%m-%dT%H:%M:%S", &local);
  } else {
    snprintf(fileStamp, fileStampSize, "uptime_%010lu", (unsigned long)(millis() / 1000UL));
    snprintf(exportedAt, exportedAtSize, "Uptime %lu seconds", (unsigned long)(millis() / 1000UL));
  }
}

bool createLcdFullBackup(String &createdName, String &error) {
  if (!sdReady || !SD.exists(RUNTIME_CONFIG_PATH)) {
    error = "Runtime configuration is unavailable";
    return false;
  }
  File runtimeFile = SD.open(RUNTIME_CONFIG_PATH, FILE_READ);
  size_t rawSize = 0;
  uint8_t *raw = readSdFileToPsramBuffer(runtimeFile, rawSize);
  runtimeFile.close();
  if (!raw) {
    error = "Could not read runtime configuration";
    return false;
  }
  JsonDocument runtime(&psramJsonAllocator);
  DeserializationError parseError = deserializeJson(runtime, raw, rawSize);
  free(raw);
  if (parseError) {
    error = String("Runtime parse failed: ") + parseError.c_str();
    return false;
  }

  composeSettings(runtime, true);

  char stamp[32];
  char exportedAt[32];
  backupDateStrings(stamp, sizeof(stamp), exportedAt, sizeof(exportedAt));
  createdName = String("OpenRemote_Backup_") + stamp + ".json";
  String backupPath = String("/backups/") + createdName;
  /*
    No _assets folder. The backup is one self-contained JSON, like WebConfig's.

    Every backup used to copy /config, /devices, /activities, /macros, both
    theme folders, the widget wallpapers and the custom icons into a sibling
    _assets folder - and then embed the same files again as base64 inside the
    JSON. Two copies of everything, so a 6.8MB backup actually cost 13.8MB and
    took twice as long to write.

    The copy only ever served restoring onto the same card: restoreLcdFullBackup()
    uses it when present and falls back to the embedded data otherwise, which is
    the path every WebConfig backup has always taken. Checked before removing
    it, the copy preserved exactly one thing the embed does not - /config/
    version.json, a hundred bytes the SD bootstrap writes at startup anyway.
    /activities and /macros are empty, and runtime.json travels as runtimeConfig.

    Backups that already have an _assets folder still restore through it;
    restoreNativeBackupAssets() is untouched and checks the folder is really
    there. New ones simply do not make one.
  */
  /*
    Count everything before anything starts, so one bar spans the whole job.

    A backup has two file-heavy phases: this copy of the SD folders into
    _assets, and the base64 embed further down. Counting only the embed left
    the copy running against a zero total, which fell back to the old bounce -
    so the first thing seen was still the sliding block, and the real bar only
    appeared part way through. countSdFiles() walks directory entries without
    reading any file, which is nothing beside copying and encoding them.
  */
  uint32_t plannedFiles = countSdFiles("/icons/Custom") + countSdFiles("/themes/Default") +
                          countSdFiles("/themes/Custom") + countSdFiles("/widgets/Wallpapers") +
                          countSdFiles("/devices");
  beginLcdBackupPhase("Reading files",
                      (uint16_t)(plannedFiles > 65535UL ? 65535UL : plannedFiles),
                      0.0f, 0.70f);

  JsonDocument backup(&psramJsonAllocator);
  backup["format"] = "OpenRemote Full Backup";
  backup["version"] = 2;
  backup["appVersion"] = installedWebConfigVersion();
  backup["firmwareVersion"] = OPENREMOTE_VERSION_TEXT;
  backup["category"] = "full-backup";
  backup["exportedAt"] = exportedAt;
  // Deliberately absent: there is no sibling folder to point at any more, and
  // restoreLcdFullBackup() checks the folder really exists before trusting it.
  JsonObject counts = backup["counts"].to<JsonObject>();
  counts["devices"] = DEVICE_COUNT;
  counts["learned"] = 0;
  counts["activities"] = ACTIVITY_COUNT;
  counts["macros"] = runtime["macros"].as<JsonArrayConst>().size();
  counts["icons"] = countSdFiles("/icons/Custom");
  counts["themes"] = runtime["themes"].as<JsonArrayConst>().size();
  // An LCD backup embeds the widget wallpapers but never counted them, so it
  // reported "0 widgets" beside a WebConfig backup of the same card saying 3.
  // The files were always in there; only the tally was missing.
  counts["widgets"] = countSdFiles("/widgets/Wallpapers");

  JsonObject data = backup["data"].to<JsonObject>();
  data["devices"].set(runtime["devices"]);
  // runtime["devices"] (and therefore this array so far) only ever holds
  // devices WebConfig has synced into runtime.json - buildRuntimePayload()
  // deliberately filters out fileBacked devices (OpenRemote Studio/IRDB
  // imports living purely as /devices/*.ir files) since GET /api/config
  // merges those back in for live display instead. A restore driven purely
  // by this JSON (WebConfig's SD/computer restore, unlike the LCD's own
  // restore which also copies the whole /devices folder) would otherwise
  // silently never see them at all. Append the same file-backed summaries
  // GET /api/config already builds, so every device is actually present in
  // the backup JSON itself.
  JsonArray devicesArray = data["devices"].as<JsonArray>();
  appendIrDeviceFileSummaries(devicesArray);
  counts["devices"] = devicesArray.size();
  data["activities"].set(runtime["activities"]);
  data["macros"].set(runtime["macros"]);
  data["themes"].set(runtime["themes"]);
  JsonArray widgetRows = data["widgets"].to<JsonArray>();
  JsonObjectConst runtimeWidgets = runtime["widgets"].as<JsonObjectConst>();
  const char *widgetKinds[] = {"weather", "battery", "media", "power"};
  for (const char *kind : widgetKinds) {
    JsonObject row = widgetRows.add<JsonObject>();
    row.set(runtimeWidgets[kind]);
    row["kind"] = kind;
  }
  for (JsonObjectConst wallpaper : runtime["widgetWallpapers"].as<JsonArrayConst>()) {
    JsonObject row = widgetRows.add<JsonObject>();
    row.set(wallpaper);
    row["kind"] = "wallpaper";
  }
  for (JsonObjectConst customWidget : runtime["customWidgets"].as<JsonArrayConst>()) {
    JsonObject row = widgetRows.add<JsonObject>();
    row.set(customWidget);
    row["kind"] = "custom";
  }
  JsonArray learned = data["learned"].to<JsonArray>();
  for (JsonObjectConst device : runtime["devices"].as<JsonArrayConst>()) {
    String source = device["source"] | "";
    source.toLowerCase();
    if ((device["learned"] | false) || source == "learned") learned.add(device);
  }
  counts["learned"] = learned.size();
  // Embed the actual custom icon/theme files (base64), not just the
  // physical _assets folder copy below - nativeAssets only helps restoring
  // onto *this* SD card; a copy saved to a computer needs everything inline
  // to restore onto a different remote or a fresh card.
  // The embed half. Its files are already in the total counted at the top -
  // starting a second count here would reset the bar to zero mid-backup.
  JsonArray icons = data["icons"].to<JsonArray>();
  bool complete = embedSdFilesAsBase64(icons, "/icons/Custom");
  JsonArray themeAssets = backup["themeAssets"].to<JsonArray>();
  complete = embedSdFilesAsBase64(themeAssets, "/themes/Default") && complete;
  complete = embedSdFilesAsBase64(themeAssets, "/themes/Custom") && complete;
  JsonArray widgetWallpaperAssets = backup["widgetWallpaperAssets"].to<JsonArray>();
  complete = embedSdFilesAsBase64(widgetWallpaperAssets, "/widgets/Wallpapers") && complete;
  // File-backed devices (OpenRemote Studio / IRDB imports) exist only as
  // /devices/*.ir files - appendIrDeviceFileSummaries() above puts their
  // *metadata* in data.devices so a restore can list them, but the summary
  // alone can't recreate the file, and POST /api/config deliberately never
  // writes /devices. Embed the real file bytes too so both restore paths
  // (the LCD's own, and WebConfig uploading them back via POST
  // /api/devices/file) can put the actual devices back.
  JsonArray deviceFiles = backup["deviceFiles"].to<JsonArray>();
  complete = embedSdFilesAsBase64(deviceFiles, "/devices") && complete;
  backup["runtimeConfig"].set(runtime.as<JsonVariantConst>());
  addRemoteRecordsToBackup(backup);
  // Better no backup than one that turns out incomplete when it is needed.
  if (!complete) {
    error = "Not every file on the SD card could be read. Restart the remote and try again";
    return false;
  }

  for (JsonObjectConst page : runtime["pages"].as<JsonArrayConst>()) {
    const char *pageType = page["pageType"] | "";
    if (strcmp(pageType, "settings") == 0) {
      backup["systemPageThemes"]["settings"] = page["theme"] | "simple";
    } else if (strcmp(pageType, "activities") == 0) {
      backup["systemPageThemes"]["activities"] = page["theme"] | "simple";
    }
  }

  if (backup.overflowed()) {
    error = "Not enough memory for the backup. Restart the remote and try again";
    return false;
  }

  String temporaryPath = "/tmp/lcd-full-backup.json";
  SD.remove(temporaryPath);
  /*
    The write is the last 30% of the bar, and it used to be none of it.

    Everything above counts files, so the bar reached the end of the embed and
    then sat at about 97% with no text while the whole multi-megabyte document
    was serialised to the card - the single longest step in a backup, and the
    one reporting nothing. measureJsonPretty() gives the exact output size
    beforehand, so a Print that counts what passes through it can report real
    progress rather than a guess.
  */
  size_t expected = measureJsonPretty(backup);
  setLcdBackupPhaseFraction("Writing backup", 0.0f, 0.70f, 1.0f);
  size_t written = 0;
  /*
    Every byte has to arrive, and the write is retried until it does.

    The old test was `if (!written)`, so only a completely empty file counted
    as a failure. A short write passed as success and produced a backup that
    looked fine in the list and could never be restored: one came out at
    exactly 204800 bytes of a 7.5 MB document and failed on the way back in
    with "IncompleteInput at byte 204800 of 204800".

    Short writes happen because nothing locks the SD card between the HTTP
    worker - where /api/backups/create runs - and the Arduino loop, and the
    yield this needs to keep the task watchdog alive is exactly the window the
    loop uses to touch the card. Same cause as the restore failures in 5.18,
    and the same remedy: compare against measureJsonPretty(), and start over
    with a fresh handle, since FatFs latches the error on the file object and
    only f_open clears it.
  */
  for (uint8_t attempt = 0; attempt < 3 && written != expected; attempt++) {
    if (attempt) {
      Serial.printf("Backup: rewriting after a short write (%u of %u, attempt %u)\n",
                    (unsigned)written, (unsigned)expected, attempt + 1);
      vTaskDelay(pdMS_TO_TICKS(40));
    }
    written = 0;
    SD.remove(temporaryPath);
    File output = SD.open(temporaryPath, FILE_WRITE);
    if (!output) continue;
    BackupProgressWriter writer(output, expected);
    serializeJsonPretty(backup, writer);
    /*
      Flushed explicitly, then measured from the card rather than trusted from
      the serialiser's return value.

      serializeJsonPretty() reported 7376864 of 7377434 bytes every single
      time - short by 570, stopping exactly on a 512-byte sector boundary
      (14408 sectors). A repeatable shortfall ending mid-sector is a tail
      sitting in the card's write buffer, not a race, so what matters is what
      the file holds once it is closed.
    */
    output.flush();
    output.close();
    File check = SD.open(temporaryPath, FILE_READ);
    if (check) {
      written = check.size();
      check.close();
    }
  }
  setLcdBackupPhaseFraction("Writing backup", 1.0f, 0.70f, 1.0f);
  if (written != expected) {
    SD.remove(temporaryPath);
    error = String("Backup was written short (") + String((uint32_t)written) +
            " of " + String((uint32_t)expected) + " bytes) after 3 attempts";
    return false;
  }
  SD.remove(backupPath);
  if (!SD.rename(temporaryPath, backupPath)) {
    SD.remove(temporaryPath);
    error = "Could not finalise backup file";
    return false;
  }
  return true;
}
