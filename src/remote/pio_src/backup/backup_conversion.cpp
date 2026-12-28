#include "backup/backup_conversion.h"

#include <Arduino.h>
#include <ArduinoJson.h>
#include <SD.h>

#include "backup/embedded_files.h"
#include "model/runtime_config.h"
#include "storage/psram_json_allocator.h"
#include "storage/sd_files.h"
#include "ui/backup_progress.h"
#include "web/webconfig_page.h"

static String runtimeAssetPath(const char *source, const char *folder) {
  String value = source ? source : "";
  int start = value.indexOf(folder);
  if (start < 0) return "";
  value = value.substring(start);
  int query = value.indexOf('?');
  if (query >= 0) value.remove(query);
  return value;
}

static String runtimeThemePathForId(JsonArrayConst themes, const char *themeId) {
  if (!themeId || !themeId[0]) return "";
  for (JsonObjectConst theme : themes) {
    if (strcmp(theme["id"] | "", themeId) == 0) {
      return String((const char *)(theme["runtimePath"] | ""));
    }
  }
  return "";
}

static void normaliseRuntimeItemIcons(JsonArray items) {
  for (JsonObject item : items) {
    String path = runtimeAssetPath(item["iconSrc"] | "", "/icons/");
    item["iconSrc"] = path;
  }
}

// Rebuilds everything in runtime.json that is *derived* from devices,
// activities and themes: the per-device pages, the resolved theme/icon paths
// and the Settings/Activities system pages. Both restore paths need this and
// they used to be the same forty lines written twice, so a category restore
// that merged devices correctly could still leave devicePages describing the
// old set. Anything that changes devices/activities/themes must call this
// before saving.
void rebuildRuntimeDerivedPages(JsonDocument &runtime,
                                const char *settingsTheme,
                                const char *activitiesTheme) {
  // Only devices from a WebConfig export carry their page with them. In
  // runtime.json the layout, button assignments and power tracking are in
  // devicePages alone, and the widgets on the Activities page in pages.
  JsonDocument before(&psramJsonAllocator);
  before["devicePages"].set(runtime["devicePages"]);
  before["pages"].set(runtime["pages"]);
  JsonArray devicesJson = runtime["devices"].as<JsonArray>();
  JsonArrayConst themes = runtime["themes"].as<JsonArrayConst>();
  JsonArray devicePages = runtime["devicePages"].to<JsonArray>();
  for (JsonObjectConst known : before["devicePages"].as<JsonArrayConst>()) {
    bool replaced = false;
    for (JsonObjectConst device : devicesJson) {
      if (device["pageItems"].isNull() || strcmp(device["id"] | "", known["deviceId"] | "") != 0) continue;
      replaced = true;
      break;
    }
    if (!replaced) devicePages.add(known);
  }
  for (JsonObjectConst device : devicesJson) {
    if (device["pageItems"].isNull()) {
      bool known = false;
      for (JsonObjectConst page : devicePages) {
        if (strcmp(page["deviceId"] | "", device["id"] | "") == 0) known = true;
      }
      if (known) continue;
    }
    JsonObject page = devicePages.add<JsonObject>();
    page["deviceId"] = device["id"] | "";
    page["name"] = device["name"] | "Unnamed device";
    page["filePath"] = device["filePath"] | "";
    const char *pageTheme = device["pageTheme"] | "simple";
    page["pageTheme"] = pageTheme;
    page["themePath"] = runtimeThemePathForId(themes, pageTheme);
    page["items"].set(device["pageItems"]);
    normaliseRuntimeItemIcons(page["items"].as<JsonArray>());
    page["physicalBindings"].set(device["physicalBindings"]);
    page["powerTracking"].set(device["powerTracking"]);
  }

  JsonArray activitiesJson = runtime["activities"].as<JsonArray>();
  for (JsonObject activity : activitiesJson) {
    const char *pageTheme = activity["pageTheme"] | "simple";
    activity["pageThemePath"] = runtimeThemePathForId(themes, pageTheme);
    String iconPath = runtimeAssetPath(activity["iconSrc"] | "", "/icons/");
    activity["iconSrc"] = iconPath;
    normaliseRuntimeItemIcons(activity["pageItems"].as<JsonArray>());
  }

  JsonArray pageRecords = runtime["pages"].to<JsonArray>();
  JsonObject settingsPage = pageRecords.add<JsonObject>();
  settingsPage["name"] = "Remote Settings";
  settingsPage["pageType"] = "settings";
  settingsPage["theme"] = settingsTheme;
  settingsPage["themePath"] = runtimeThemePathForId(themes, settingsTheme);
  settingsPage["items"].to<JsonArray>();

  JsonObject activitiesPage = pageRecords.add<JsonObject>();
  activitiesPage["name"] = "Activities";
  activitiesPage["pageType"] = "activities";
  activitiesPage["theme"] = activitiesTheme;
  activitiesPage["themePath"] = runtimeThemePathForId(themes, activitiesTheme);
  JsonArray landingItems = activitiesPage["items"].to<JsonArray>();
  for (JsonObjectConst page : before["pages"].as<JsonArrayConst>()) {
    if (strcmp(page["pageType"] | "", "activities") != 0) continue;
    for (JsonObjectConst item : page["items"].as<JsonArrayConst>()) {
      bool keep = strcmp(item["type"] | "", "activity") != 0;
      for (JsonObjectConst activity : activitiesJson) {
        if (strcmp(activity["id"] | "", item["refId"] | "") == 0) keep = true;
      }
      if (keep) landingItems.add(item);
    }
  }
  for (JsonObjectConst activity : activitiesJson) {
    JsonObject item;
    for (JsonObject known : landingItems) {
      if (strcmp(known["type"] | "", "activity") == 0 &&
          strcmp(known["refId"] | "", activity["id"] | "") == 0) item = known;
    }
    if (item.isNull()) item = landingItems.add<JsonObject>();
    item["id"] = String("item_") + String((const char *)(activity["id"] | ""));
    item["type"] = "activity";
    item["name"] = activity["name"] | "Activity";
    item["refId"] = activity["id"] | "";
    item["iconSrc"] = activity["iconSrc"] | "";
    item["iconName"] = activity["iconName"] | "";
    item["showText"] = true;
    item["boxMode"] = activity["boxMode"] | "global";
  }
}

bool convertWebBackupToRuntime(JsonDocument &backup, String &error) {
  JsonObjectConst data = backup["data"].as<JsonObjectConst>();
  if (data.isNull() || !data["devices"].is<JsonArrayConst>() ||
      !data["activities"].is<JsonArrayConst>() ||
      !data["macros"].is<JsonArrayConst>() ||
      !data["themes"].is<JsonArrayConst>()) {
    error = "Backup categories are incomplete";
    return false;
  }

  // This is the "portable" restore path - used whenever the sibling
  // nativeAssets folder isn't physically present on this SD card (a
  // different remote, or this remote with a fresh card). Write back any
  // embedded custom icons/theme wallpapers before rebuilding runtime.json,
  // since normaliseRuntimeItemIcons()/runtimeThemePathForId() below just
  // reference their paths and expect the actual files to already exist.
  //
  // One bar for the whole restore. Reading the file took 0-30%; these four
  // arrays share 30-95% by size, so the bar moves at the pace of the real work
  // and never restarts; rebuilding and saving runtime.json takes the rest.
  JsonArrayConst restoreArrays[] = {
    data["icons"].as<JsonArrayConst>(),
    backup["themeAssets"].as<JsonArrayConst>(),
    backup["widgetWallpaperAssets"].as<JsonArrayConst>(),
    // /devices/*.ir (and its index.txt) for file-backed Studio/IRDB devices,
    // which have no representation in runtime.json at all.
    backup["deviceFiles"].as<JsonArrayConst>(),
  };
  const uint8_t restoreArrayCount = sizeof(restoreArrays) / sizeof(restoreArrays[0]);
  size_t restoreBytes[4] = {0};
  size_t restoreTotal = 0;
  for (uint8_t i = 0; i < restoreArrayCount; i++) {
    if (!restoreArrays[i].isNull()) restoreBytes[i] = embeddedFilesBytes(restoreArrays[i]);
    restoreTotal += restoreBytes[i];
  }
  float bandStart = 0.30f;
  size_t bytesBefore = 0;
  for (uint8_t i = 0; i < restoreArrayCount; i++) {
    if (restoreArrays[i].isNull()) continue;
    bytesBefore += restoreBytes[i];
    float bandEnd = restoreTotal
      ? 0.30f + 0.65f * (float)bytesBefore / (float)restoreTotal : 0.95f;
    if (!restoreEmbeddedFiles(restoreArrays[i], error, bandStart, bandEnd)) return false;
    bandStart = bandEnd;
  }
  setLcdBackupPhaseFraction("Saving configuration", 0.0f, 0.95f, 1.0f);

  JsonDocument runtime(&psramJsonAllocator);
  /*
    A backup made by the remote, or by WebConfig since 3.x, has the whole of
    runtime.json with it, so that is what goes back. Rebuilding it from "data"
    below lost every device page - layout, button assignments, theme and power
    tracking - and the widgets on the Activities page, as "data" has none of
    them. loadRuntimeConfig() moves its settings block into the settings files.
  */
  JsonObjectConst whole = backup["runtimeConfig"].as<JsonObjectConst>();
  if (whole["devices"].is<JsonArrayConst>() && whole["devicePages"].is<JsonArrayConst>() &&
      whole["activities"].is<JsonArrayConst>() && whole["macros"].is<JsonArrayConst>() &&
      whole["themes"].is<JsonArrayConst>() && whole["pages"].is<JsonArrayConst>()) {
    if (!runtime.set(whole) || runtime.overflowed()) {
      error = "Out of memory restoring the configuration";
      return false;
    }
    bool saved = saveRuntimeConfigDocument(runtime, error);
    if (saved) setLcdBackupPhaseFraction("Saving configuration", 1.0f, 0.95f, 1.0f);
    return saved;
  }
  if (SD.exists(RUNTIME_CONFIG_PATH)) {
    File current = SD.open(RUNTIME_CONFIG_PATH, FILE_READ);
    if (current) {
      size_t rawSize = 0;
      uint8_t *raw = readSdFileToPsramBuffer(current, rawSize);
      current.close();
      if (raw) {
        deserializeJson(runtime, raw, rawSize);
        free(raw);
      }
    }
  }
  runtime["schemaVersion"] = 1;
  runtime["webConfigVersion"] = backup["appVersion"] | installedWebConfigVersion();
  runtime["savedAt"] = backup["exportedAt"] | "";
  /*
    Settings.

    Every backup has always CARRIED these - createLcdFullBackup() embeds the
    whole of runtime.json as runtimeConfig - but nothing ever read them back.
    This function starts from the runtime.json already on the card and
    overwrites devices, activities, macros, themes and widgets, so settings{}
    simply kept whatever this remote already had. Brightness, sleep timers,
    clock, Wi-Fi, MQTT, Home Assistant, the whole display configuration: all
    present in the file, none of it restored.

    A native same-card restore hid the fault completely, because
    restoreNativeBackupAssets() copies the entire /config folder back and that
    includes runtime.json. Only the portable path was affected - a backup
    carried to a different remote or onto a fresh card, which is the case
    backups exist for in the first place.

    Merged key by key rather than assigning the whole object, so a backup
    written by an older firmware that predates a setting leaves this remote's
    current value alone instead of erasing it.
  */
  JsonObjectConst backupSettings =
    backup["runtimeConfig"]["settings"].as<JsonObjectConst>();
  if (!backupSettings.isNull()) {
    JsonObject restoredSettings = runtime["settings"].as<JsonObject>();
    if (restoredSettings.isNull()) restoredSettings = runtime["settings"].to<JsonObject>();
    uint16_t restoredCount = 0;
    for (JsonPairConst entry : backupSettings) {
      restoredSettings[entry.key()] = entry.value();
      restoredCount++;
    }
    Serial.printf("Restore: %u setting(s) restored from the backup\n",
                  (unsigned)restoredCount);
  } else {
    // Says so rather than leaving it ambiguous. A backup from a firmware older
    // than this change has no runtimeConfig block, and the settings genuinely
    // cannot be recovered from it - which the user should hear about now, not
    // discover later.
    Serial.println("Restore: this backup carries no settings block - "
                   "device data restored, settings left as they are");
  }
  runtime["devices"].set(data["devices"]);
  runtime["activities"].set(data["activities"]);
  runtime["macros"].set(data["macros"]);
  runtime["themes"].set(data["themes"]);
  if (data["widgets"].is<JsonArrayConst>()) {
    JsonObject runtimeWidgets = runtime["widgets"].to<JsonObject>();
    JsonArray runtimeWallpapers = runtime["widgetWallpapers"].to<JsonArray>();
    JsonArray runtimeCustomWidgets = runtime["customWidgets"].to<JsonArray>();
    for (JsonObjectConst row : data["widgets"].as<JsonArrayConst>()) {
      const char *kind = row["kind"] | "";
      if (strcmp(kind, "wallpaper") == 0) {
        JsonObject target = runtimeWallpapers.add<JsonObject>();
        target.set(row);
        target.remove("kind");
      } else if (strcmp(kind, "custom") == 0) {
        JsonObject target = runtimeCustomWidgets.add<JsonObject>();
        target.set(row);
        target.remove("kind");
      } else if (strcmp(kind, "weather") == 0 || strcmp(kind, "battery") == 0 ||
                 strcmp(kind, "media") == 0 || strcmp(kind, "power") == 0) {
        JsonObject target = runtimeWidgets[kind].to<JsonObject>();
        target.set(row);
        target.remove("kind");
      }
    }
  }

  JsonArray devicesJson = runtime["devices"].as<JsonArray>();
  JsonArrayConst learned = data["learned"].as<JsonArrayConst>();
  for (JsonObjectConst candidate : learned) {
    const char *candidateId = candidate["id"] | "";
    bool found = false;
    for (JsonObjectConst existing : devicesJson) {
      if (candidateId[0] && strcmp(existing["id"] | "", candidateId) == 0) {
        found = true;
        break;
      }
    }
    if (!found) devicesJson.add(candidate);
  }

  JsonObjectConst systemThemes = backup["systemPageThemes"].as<JsonObjectConst>();
  rebuildRuntimeDerivedPages(runtime,
                             systemThemes["settings"] | "simple",
                             systemThemes["activities"] | "simple");

  bool saved = saveRuntimeConfigDocument(runtime, error);
  if (saved) setLcdBackupPhaseFraction("Saving configuration", 1.0f, 0.95f, 1.0f);
  return saved;
}
