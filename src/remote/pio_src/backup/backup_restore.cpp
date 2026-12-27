#include "backup/backup_restore.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "backup/backup_conversion.h"
#include "backup/backup_files.h"
#include "backup/backup_list.h"
#include "backup/embedded_files.h"
#include "backup/remote_records.h"
#include "model/runtime_config.h"
#include "settings/settings_cache.h"
#include "storage/buffered_sd_json_stream.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_files.h"
#include "storage/sd_tree.h"
#include "ui/backup_progress.h"
#include "web/webconfig_page.h"

// WebConfig can export one category on its own ("Your Devices", "Learned",
// "Activities", "Macros", "Icons", "Themes") and one learned device at a time
// as a .ir file that is really an OpenRemote JSON document. Studio would copy
// those to /backups quite happily but nothing could ever apply them: every
// restore path insisted on category == "full-backup", so restoring a single
// learned IR device meant restoring a whole backup over the top of the
// current configuration - or, if you had no full backup, not at all.
bool backupCategoryIsRestorable(const char *category) {
  if (!category || !category[0]) return false;
  return strcmp(category, "devices") == 0 ||
         strcmp(category, "learned") == 0 ||
         strcmp(category, "learned-device") == 0 ||
         // WebConfig 3.26's "Backup Device" writes one device under
         // category "device" - the same shape as a learned-device export but
         // for any kind of device, not only a learned IR one. Studio routes
         // such a file into /backups, so the remote has to be able to apply
         // it or the round trip stops here.
         strcmp(category, "device") == 0 ||
         strcmp(category, "activities") == 0 ||
         strcmp(category, "macros") == 0 ||
         strcmp(category, "icons") == 0 ||
         strcmp(category, "themes") == 0 ||
         strcmp(category, "widgets") == 0;
}

// Merges exported items into a runtime array by id: an id already present is
// replaced in place, a new one is appended. Restoring one category must not
// disturb the others, and re-importing the same export twice must not produce
// duplicates, which is why this matches on id rather than appending blindly.
static size_t mergeRuntimeItemsById(JsonArray target, JsonArrayConst items) {
  size_t merged = 0;
  for (JsonObjectConst candidate : items) {
    const char *id = candidate["id"] | "";
    bool replaced = false;
    if (id[0]) {
      for (JsonVariant existing : target) {
        if (strcmp(existing["id"] | "", id) == 0) {
          existing.set(candidate);
          replaced = true;
          break;
        }
      }
    }
    if (!replaced && !target.add(candidate)) {
      return merged;
    }
    merged++;
  }
  return merged;
}

// Applies a single-category export on top of the configuration already on the
// card. Unlike the full-backup path this is a merge, not a replacement - the
// categories the file does not mention are left exactly as they are.
static bool restoreCategoryBackup(JsonDocument &backup, String &error) {
  String category = backup["category"] | "";
  if (!backupCategoryIsRestorable(category.c_str())) {
    error = "This backup category cannot be restored";
    return false;
  }

  // A learned-device export holds one device under "device"; every other
  // category holds an array under "items". Normalise to an array so the
  // merge below has a single shape to deal with.
  JsonDocument singleItem(&psramJsonAllocator);
  JsonArrayConst items;
  if (category == "learned-device" || category == "device") {
    if (!backup["device"].is<JsonObjectConst>()) {
      error = "This .ir file has no device in it";
      return false;
    }
    JsonArray wrapper = singleItem.to<JsonArray>();
    if (!wrapper.add(backup["device"])) {
      error = "Out of memory reading that device";
      return false;
    }
    items = wrapper;
  } else {
    if (!backup["items"].is<JsonArrayConst>()) {
      error = "This backup has no items in it";
      return false;
    }
    items = backup["items"].as<JsonArrayConst>();
  }

  // "No configuration to merge into" is two very different situations and
  // they must not share an outcome. A card with no runtime.json has nothing
  // to lose, so importing into an empty one is exactly what was asked for.
  // A runtime.json that exists but will not parse still holds the user's
  // devices, and starting fresh there would merge one device on top of
  // nothing and write that over everything they had - so that case refuses,
  // and says what actually went wrong rather than blaming a missing file.
  JsonDocument runtime(&psramJsonAllocator);
  if (SD.exists(RUNTIME_CONFIG_PATH)) {
    File current = SD.open(RUNTIME_CONFIG_PATH, FILE_READ);
    if (!current) {
      error = "This remote's configuration could not be opened; nothing was changed";
      return false;
    }
    size_t rawSize = 0;
    uint8_t *raw = readSdFileToPsramBuffer(current, rawSize);
    current.close();
    if (!raw) {
      error = "This remote's configuration could not be read into memory; nothing was changed";
      return false;
    }
    DeserializationError parseError = deserializeJson(runtime, raw, rawSize);
    free(raw);
    if (parseError || !runtime.is<JsonObject>()) {
      error = String("This remote's configuration could not be parsed (") +
        (parseError ? parseError.c_str() : "not an object") + "); nothing was changed";
      return false;
    }
  } else {
    runtime.to<JsonObject>();
    runtime["schemaVersion"] = 1;
    runtime["webConfigVersion"] = installedWebConfigVersion();
    // Create the standard arrays up front so the saved document has the same
    // shape as one WebConfig writes, whichever single category is imported.
    runtime["devices"].to<JsonArray>();
    runtime["activities"].to<JsonArray>();
    runtime["macros"].to<JsonArray>();
    runtime["themes"].to<JsonArray>();
  }

  // The system page themes live in runtime.json, not in a category export, so
  // read them before rebuildRuntimeDerivedPages() rewrites the pages array.
  String settingsTheme = "simple";
  String activitiesTheme = "simple";
  for (JsonObjectConst page : runtime["pages"].as<JsonArrayConst>()) {
    const char *pageType = page["pageType"] | "";
    if (strcmp(pageType, "settings") == 0) settingsTheme = page["theme"] | "simple";
    else if (strcmp(pageType, "activities") == 0) activitiesTheme = page["theme"] | "simple";
  }

  const char *targetKey = nullptr;
  if (category == "devices" || category == "learned" ||
      category == "learned-device" || category == "device") {
    targetKey = "devices";
  } else if (category == "activities") {
    targetKey = "activities";
  } else if (category == "macros") {
    targetKey = "macros";
  } else if (category == "themes") {
    targetKey = "themes";
  }

  size_t merged = 0;
  if (category == "icons") {
    // Icons are pure files - they have no runtime.json representation, so
    // writing them back into /icons/Custom is the whole job.
    if (!restoreEmbeddedFiles(items, error, 0.30f, 0.95f)) return false;
    merged = items.size();
  } else if (category == "widgets") {
    // What the backup does not have stays as it is.
    if (!runtime["widgets"].is<JsonObject>()) runtime["widgets"].to<JsonObject>();
    if (!runtime["widgetWallpapers"].is<JsonArray>()) runtime["widgetWallpapers"].to<JsonArray>();
    JsonObject settings = runtime["widgets"].as<JsonObject>();
    JsonArray wallpapers = runtime["widgetWallpapers"].as<JsonArray>();
    bool restoredCustomWidgets = false;
    for (JsonObjectConst item : items) {
      const char *kind = item["kind"] | "";
      if (strcmp(kind, "wallpaper") == 0) {
        const char *id = item["id"] | "";
        JsonObject destination;
        for (JsonObject candidate : wallpapers) {
          if (id[0] && strcmp(candidate["id"] | "", id) == 0) {
            destination = candidate;
            break;
          }
        }
        if (destination.isNull()) destination = wallpapers.add<JsonObject>();
        destination.set(item);
        destination.remove("kind");
        merged++;
      } else if (strcmp(kind, "custom") == 0) {
        // Replaced as a set, not one by one like the wallpapers above.
        if (!restoredCustomWidgets) {
          runtime["customWidgets"].to<JsonArray>();
          restoredCustomWidgets = true;
        }
        JsonObject destination = runtime["customWidgets"].as<JsonArray>().add<JsonObject>();
        destination.set(item);
        destination.remove("kind");
        merged++;
      } else if (strcmp(kind, "weather") == 0 || strcmp(kind, "battery") == 0 ||
                 strcmp(kind, "media") == 0 || strcmp(kind, "power") == 0) {
        JsonObject destination = settings[kind].to<JsonObject>();
        destination.set(item);
        destination.remove("kind");
        merged++;
      }
    }
  } else {
    if (!runtime[targetKey].is<JsonArray>()) runtime[targetKey].to<JsonArray>();
    merged = mergeRuntimeItemsById(runtime[targetKey].as<JsonArray>(), items);
    if (merged != items.size()) {
      error = "Ran out of memory merging that backup; nothing was changed";
      return false;
    }
  }

  rebuildRuntimeDerivedPages(runtime, settingsTheme.c_str(), activitiesTheme.c_str());
  if (!saveRuntimeConfigDocument(runtime, error)) return false;
  Serial.printf("Category restore: %s, %u item(s) merged\n",
                category.c_str(), (unsigned)merged);
  return true;
}

static bool restoreNativeBackupAssets(const String &assetsPath, String &error) {
  if (!assetsPath.startsWith("/backups/") || !assetsPath.endsWith("_assets") ||
      !SD.exists(assetsPath + "/config/runtime.json")) {
    error = "Native backup assets are incomplete";
    return false;
  }
  // Not the whole of /config: it has the settings and pairings files, which
  // these old backups do not know. Their settings are in runtime.json.
  SD.remove(RUNTIME_CONFIG_PATH);
  if (!copySdFile(assetsPath + RUNTIME_CONFIG_PATH, RUNTIME_CONFIG_PATH)) {
    error = "Could not restore the configuration";
    return false;
  }
  const char *targets[] = {
    "/devices", "/activities", "/macros",
    "/themes/Default", "/themes/Custom", "/widgets/Wallpapers", "/icons/Custom"
  };
  for (const char *target : targets) {
    String source = assetsPath + target;
    if (!SD.exists(source)) continue;
    deleteSdTree(target);
    int slash = String(target).lastIndexOf('/');
    String parent = String(target).substring(0, slash);
    if (parent.length() && !SD.exists(parent)) SD.mkdir(parent);
    if (!copySdTree(source, target)) {
      error = String("Could not restore ") + target;
      return false;
    }
  }
  return true;
}

// reloadNow=false is used by the WebConfig-triggered restore: rebuilding the
// runtime model touches structures LVGL references from core 1, so the HTTP
// worker on core 0 must not do it inline - it schedules the reload for the
// main loop instead, exactly as the runtime-config upload path does.
bool restoreLcdFullBackup(const char *name, String &error, bool reloadNow) {
  String clean = sanitizeBackupFileName(name ? name : "");
  // WebConfig names its per-device learned export "<Device>.ir" even though
  // the contents are OpenRemote JSON, so .ir has to be accepted here as well
  // or that file could be copied to /backups and never applied.
  if (!clean.endsWith(".json") && !clean.endsWith(".ir")) {
    error = "Invalid backup filename";
    return false;
  }
  File file = SD.open(String("/backups/") + clean, FILE_READ);
  if (!file) {
    error = "Backup file not found";
    return false;
  }
  // Streamed rather than read into one PSRAM buffer first. A full backup
  // carrying embedded icons, themes and .ir files runs to well over a
  // megabyte, and readSdFileToPsramBuffer() has to find that many *contiguous*
  // bytes - which fails on a fragmented heap long before ESP.getFreePsram()
  // looks anywhere near exhausted, and reported it as a file that "could not
  // be parsed". The document tree still grows with the backup, but it is built
  // from many small allocations that fit around the LVGL buffers and theme
  // wallpapers instead of one block that has to fit whole.
  const size_t rawSize = file.size();
  JsonDocument backup(&psramJsonAllocator);
  BufferedSdJsonStream backupStream(file);
  // First 30% of the single restore bar; the parse of a 7 MB backup is seconds.
  backupStream.reportProgress(rawSize, 0.0f, 0.30f);
  DeserializationError parseError = deserializeJson(backup, backupStream);
  const size_t consumed = backupStream.consumed();
  file.close();
  if (parseError) {
    // Name the actual failure. "could not be read" described a truncated
    // upload, a corrupt file and an out-of-memory parse identically, which is
    // no basis for deciding whether to re-copy the file, shrink it, or look
    // somewhere else entirely. IncompleteInput means the bytes on the card
    // stop early; NoMemory means the file is fine and PSRAM was not.
    error = String("This backup could not be parsed (") + parseError.c_str() +
      " at byte " + String((uint32_t)consumed) + " of " +
      String((uint32_t)rawSize) + " on the card, " +
      String((uint32_t)ESP.getFreePsram()) + " PSRAM free, largest block " +
      String((uint32_t)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM)) + ")";
    Serial.printf("Backup restore parse failed: %s (%s) at %u of %u byte(s); "
                  "largest free PSRAM block %u\n",
                  clean.c_str(), parseError.c_str(), (unsigned)consumed,
                  (unsigned)rawSize,
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM));
    return false;
  }
  setLcdBackupPhaseFraction("Reading backup", 1.0f, 0.0f, 0.30f);
  const char *category = backup["category"] | "";
  // Single-category exports merge on top of the current configuration instead
  // of replacing it. Dispatching here rather than at each caller means the LCD
  // Backup/Restore menu, WebConfig's restore and ORUSB RESTORE all gained this
  // at once - they already all funnel through this one function.
  if (backupCategoryIsRestorable(category)) {
    if (!restoreCategoryBackup(backup, error)) return false;
    if (reloadNow && !loadRuntimeConfig()) {
      error = "Backup restored, but runtime reload failed";
      return false;
    }
    saveSettings();
    return true;
  }
  if (strcmp(category, "full-backup") != 0) {
    error = "This is not a valid OpenRemote backup";
    return false;
  }

  // nativeAssets being non-empty only means *this backup's own device* had
  // that folder when it was created - it says nothing about whether it
  // still exists on the SD card doing the restoring right now (a different
  // remote, or this remote with a fresh card, never will). Check for real
  // rather than trusting the string was ever going to resolve here; the
  // portable path below restores from the embedded base64 data instead.
  if (!restoreRemoteRecords(backup, error)) return false;
  String assetsPath = backup["nativeAssets"] | "";
  bool nativeAssetsPresent = assetsPath.length() &&
    SD.exists(assetsPath + "/config/runtime.json");
  bool restored = nativeAssetsPresent
    ? restoreNativeBackupAssets(assetsPath, error)
    : convertWebBackupToRuntime(backup, error);
  if (!restored) return false;
  if (reloadNow && !loadRuntimeConfig()) {
    error = "Backup restored, but runtime reload failed";
    return false;
  }
  saveSettings();
  return true;
}
