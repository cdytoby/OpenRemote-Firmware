#include "model/runtime_loader.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "bluetooth/bluetooth_demand.h"
#include "control/activity_sequence.h"
#include "display/lcd_panel.h"
#include "infrared/ir_device_files.h"
#include "input/physical_buttons.h"
#include "input/smart_bindings.h"
#include "model/activity.h"
#include "model/activity_loader.h"
#include "model/device.h"
#include "model/device_loader.h"
#include "model/device_lookup.h"
#include "model/macro.h"
#include "model/page_loader.h"
#include "model/physical_binding.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "model/runtime_theme.h"
#include "model/sequence_loader.h"
#include "model/tile.h"
#include "settings/settings_json.h"
#include "settings/user_settings.h"
#include "ui/activities_page.h"
#include "ui/navigation.h"
#include "ui/page_strip.h"
#include "ui/pages.h"
#include "util/display_text.h"
#include "weather/weather_service.h"
#include "widgets/widget_settings.h"

static void clearPhysicalBindings(PhysicalBinding *bindings) {
  for (uint8_t buttonIndex = 0; buttonIndex < PHYSICAL_BUTTON_COUNT; buttonIndex++) {
    bindings[buttonIndex].deviceIndex = 0xFF;
    bindings[buttonIndex].commandIndex = 0xFF;
    bindings[buttonIndex].macroIndex = 0xFF;
    bindings[buttonIndex].leavesActivity = false;
  }
}

static void resetRuntimeModel() {
  activitySequenceActive = false;
  // Runtime indexes point into arrays that are about to be rebuilt. Returning
  // transient activity/device pages to the Activities page prevents stale
  // indexes from being rendered after a WebConfig sync removes or reorders data.
  activeActivity = -1;
  activeDevice = -1;
  activeDeviceButton = -1;
  pendingDeviceOpen = -1;
  deviceReturnPage = 1;
  if (currentPage > 1) currentPage = 1;
  clearRuntimeCommands();
  DEVICE_COUNT = 0;
  devicesNotLoaded = 0;
  weatherWidgetPlaced = false;
  activitiesWidgetCount = 0;
  ACTIVITY_COUNT = 0;
  MACRO_COUNT = 0;
  memset(devices, 0, sizeof(Device) * MAX_RUNTIME_DEVICES);
  memset(activities, 0, sizeof(Activity) * MAX_RUNTIME_ACTIVITIES);
  memset(macros, 0, sizeof(Macro) * MAX_RUNTIME_MACROS);
  memset(activityTiles, 0, sizeof(Tile) * MAX_RUNTIME_ACTIVITIES * MAX_ACTIVITY_TILES);
  memset(activityTileCounts, 0, MAX_RUNTIME_ACTIVITIES);
  memset(runtimeThemes, 0, sizeof(runtimeThemes));
  runtimeThemeCount = 0;
  activeRuntimeThemeStyle = nullptr;
  activitiesThemePath[0] = '\0';
  for (uint8_t deviceIndex = 0; deviceIndex < MAX_RUNTIME_DEVICES; deviceIndex++) {
    devices[deviceIndex].powerOnCommandIndex = -1;
    devices[deviceIndex].powerOffCommandIndex = -1;
    devices[deviceIndex].powerTrackingConfigured = false;
    devices[deviceIndex].powerTrackingEnabled = false;
    clearPhysicalBindings(devices[deviceIndex].physicalBindings);
  }
  for (uint8_t activityIndex = 0; activityIndex < MAX_RUNTIME_ACTIVITIES; activityIndex++) {
    clearPhysicalBindings(activities[activityIndex].physicalBindings);
  }
}

static void loadRuntimeThemes(JsonArrayConst themes) {
  for (JsonObjectConst source : themes) {
    if (runtimeThemeCount >= MAX_RUNTIME_THEMES) break;
    const char *path = source["runtimePath"] | "";
    if (!path[0]) continue;
    RuntimeThemeStyle &theme = runtimeThemes[runtimeThemeCount++];
    strlcpy(theme.path, path, sizeof(theme.path));
    int configuredSplit = constrain((int)(source["split"] | 144), 0, LCD_H - 1);
    theme.rowCount = themeRowCountForSplit(configuredSplit);
    theme.split = debugRowPixels[theme.rowCount - 1];
    theme.glassEnabled = source["glassEnabled"] | true;
    theme.glassColour = parseThemeColour(source["glassColour"] | "#24384d", 0x24384D);
    int opacityPercent = constrain((int)(source["glassTransparency"] | 25), 0, 100);
    theme.glassOpacity = (uint8_t)((opacityPercent * 255L) / 100L);
  }
}

static void loadMacros(JsonDocument &doc) {
  for (JsonObjectConst source : doc["macros"].as<JsonArrayConst>()) {
    if (MACRO_COUNT >= MAX_RUNTIME_MACROS) break;
    Macro &macro = macros[MACRO_COUNT++];
    strlcpy(macro.id, source["id"] | "", sizeof(macro.id));
    copyDisplayTextAscii(source["name"] | "Unnamed macro", macro.name, sizeof(macro.name));
    for (JsonObjectConst step : source["steps"].as<JsonArrayConst>()) {
      appendRuntimeSequenceStep(macro.steps, macro.stepCount, nullptr, step, doc);
      if (macro.stepCount >= MAX_ACTIVITY_STEPS) break;
    }
  }
}

static void applyDeviceDefaults(const bool *smartBindingsApplied) {
  for (uint8_t deviceIndex = 0; deviceIndex < DEVICE_COUNT; deviceIndex++) {
    if (!smartBindingsApplied[deviceIndex]) applySmartRuntimeBindings(devices[deviceIndex]);
    if (!devices[deviceIndex].powerTrackingConfigured) {
      devices[deviceIndex].powerOnCommandIndex = inferPowerOnCommandIndex(devices[deviceIndex]);
      devices[deviceIndex].powerOffCommandIndex = inferPowerOffCommandIndex(devices[deviceIndex]);
      devices[deviceIndex].powerTrackingEnabled =
        devices[deviceIndex].powerOnCommandIndex >= 0 ||
        devices[deviceIndex].powerOffCommandIndex >= 0;
    }
  }
}

static void reportNonAsciiDeviceNames() {
  /*
    Names the model actually holds, and whether any byte in them is non-ASCII.

    The LCD fonts carry ASCII only, so a byte above 0x7F is a missing-glyph box
    on screen. copyDisplayTextAscii() is supposed to make that impossible, and
    tested in isolation against the exact bytes from this remote's Homebridge
    names it does - yet boxes persisted through 5.10 and 5.11. Rather than guess
    at a third explanation, this reports what is in the struct the renderer
    draws from, so the next screenshot can be checked against it instead of
    inferred from.
  */
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    bool nonAscii = false;
    for (const char *c = devices[i].name; *c; c++) {
      if ((uint8_t)*c > 0x7F) { nonAscii = true; break; }
    }
    if (!nonAscii) continue;
    Serial.printf("Runtime model: device %u name is NOT ascii: \"%s\" [", i, devices[i].name);
    for (const char *c = devices[i].name; *c; c++) Serial.printf("%02X ", (uint8_t)*c);
    Serial.println("]");
  }
}

void loadRuntimeModel(JsonDocument &doc, JsonVariantConst settings) {
  resetRuntimeModel();
  // Before the pages, which name custom widgets by id.
  applyCustomWidgetsJson(doc["customWidgets"].as<JsonArrayConst>(),
                         doc["widgetWallpapers"].as<JsonArrayConst>());
  loadRuntimeThemes(doc["themes"].as<JsonArrayConst>());

  // Reads and line-parses every .ir file in /devices via String-based
  // readStringUntil() calls - real, per-file SD I/O buried inside what looks
  // from the outside like pure in-memory struct population. Timed separately
  // because it is a plausible second large cost inside the "model" figure in
  // the "Runtime config timing" line, alongside applySettingsJson()'s
  // rebuildDisplayColourLut() call further down - but unlike that one, this
  // does correctness-critical parsing of the user's actual devices, so it is
  // measured here rather than rewritten blind.
  // Before the files, because loadIrDeviceFileIntoRuntime() consults it as it
  // names each device. applySettingsJson() runs later in this same function,
  // so the map is read straight from the document rather than waiting for it.
  loadIrDeviceNameOverrides(settings["irDeviceNames"].as<JsonObjectConst>());
  uint32_t irFilesStartMs = millis();
  loadIrDeviceFilesIntoRuntime(irFileDeviceLimit(doc["devices"].as<JsonArrayConst>()));
  uint32_t irFilesMs = millis() - irFilesStartMs;

  loadDevices(doc["devices"].as<JsonArrayConst>());
  loadExtraDeviceCommands(doc["devicePages"].as<JsonArrayConst>());
  loadMacros(doc);
  loadActivities(doc);
  loadActivitiesPage(doc["pages"].as<JsonArrayConst>());
  bool smartBindingsApplied[MAX_RUNTIME_DEVICES] = {};
  loadDevicePages(doc["devicePages"].as<JsonArrayConst>(), smartBindingsApplied);
  applyDeviceDefaults(smartBindingsApplied);

  findActivitiesUsingBluetooth();
  applySettingsJson(settings);
  applyWidgetSettingsJson(doc["widgets"], doc["widgetWallpapers"].as<JsonArrayConst>());
  applyRuntimeThemeRowCalibration();
  rebuildPages();
  requestPageStripRebuild();
  reportNonAsciiDeviceNames();
  Serial.printf("Runtime model: %u devices, %u activities (.ir file load: %lums)\n",
                DEVICE_COUNT, ACTIVITY_COUNT, (unsigned long)irFilesMs);
}
