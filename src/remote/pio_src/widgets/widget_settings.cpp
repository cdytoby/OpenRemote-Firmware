#include "widgets/widget_settings.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "util/display_text.h"
#include "weather/weather_service.h"
#include "widgets/power_widget.h"

/* Defaults must match defaultWidgetSettings() in WebConfig, so a remote that
   has never been synced draws the same thing WebConfig previews. */
WidgetSettings widgetSettings = {
  false, "", "", "", 0.0f, 0.0f, false, false, true, 6,
  false, "", "", true, false, 20, 0,
  false, "", "", false, "", true, true,
  false, "", "", POWER_RANGE_DEFAULT
};

WidgetContentPanelStyle widgetContentPanels[WIDGET_KIND_COUNT] = {};

static const uint8_t POWER_RANGE_INHERIT = 0xFF;
CustomWidget customWidgets[MAX_CUSTOM_WIDGETS] = {};
uint8_t customWidgetCount = 0;

static uint8_t widgetKindFromName(const char *name) {
  if (!name) return WIDGET_MEDIA;
  if (strcmp(name, "weather") == 0) return WIDGET_WEATHER;
  if (strcmp(name, "battery") == 0) return WIDGET_BATTERY;
  if (strcmp(name, "power") == 0) return WIDGET_POWER;
  return WIDGET_MEDIA;
}

// WebConfig's names for the power history lengths.
const char *const POWER_RANGE_KEYS[POWER_RANGE_COUNT] = {
  "1m", "5m", "10m", "60m", "6h", "12h", "1d", "3d", "7d"};

static uint8_t powerRangeFromName(const char *name, uint8_t fallback) {
  if (!name) return fallback;
  for (uint8_t i = 0; i < POWER_RANGE_COUNT; i++) {
    if (strcmp(name, POWER_RANGE_KEYS[i]) == 0) return i;
  }
  return fallback;
}

static uint8_t batteryStatisticFromName(const char *name) {
  if (!name) return BATTERY_STAT_DEFAULT;
  if (strcmp(name, "level") == 0) return BATTERY_STAT_LEVEL;
  if (strcmp(name, "voltage") == 0) return BATTERY_STAT_VOLTAGE;
  if (strcmp(name, "rate") == 0) return BATTERY_STAT_RATE;
  if (strcmp(name, "change1h") == 0) return BATTERY_STAT_CHANGE_1H;
  if (strcmp(name, "change24h") == 0) return BATTERY_STAT_CHANGE_24H;
  if (strcmp(name, "sinceFull") == 0) return BATTERY_STAT_SINCE_FULL;
  if (strcmp(name, "estimate") == 0) return BATTERY_STAT_ESTIMATE;
  return BATTERY_STAT_DEFAULT;
}

// A custom widget's element names, as WebConfig writes them.
static uint8_t widgetElementFromName(const char *name) {
  if (!name) return 0xFF;
  if (strcmp(name, "time") == 0) return WIDGET_CLOCK;
  if (strcmp(name, "weather") == 0) return WIDGET_WEATHER;
  if (strcmp(name, "battery") == 0) return WIDGET_BATTERY;
  if (strcmp(name, "media") == 0) return WIDGET_MEDIA;
  if (strcmp(name, "power") == 0) return WIDGET_POWER;
  return 0xFF;
}

uint8_t findCustomWidgetIndex(const char *id) {
  if (!id || !id[0]) return WIDGET_NO_CUSTOM;
  for (uint8_t i = 0; i < customWidgetCount; i++) {
    if (strcmp(customWidgets[i].id, id) == 0) return i;
  }
  return WIDGET_NO_CUSTOM;
}

/*
  Reads a widget page item. A custom widget whose definition has gone -
  deleted from WebConfig on another computer, say - comes back as
  WIDGET_NO_CUSTOM and is left off the page rather than drawn empty.
*/
void parseWidgetItem(JsonObjectConst item, uint8_t &kind, uint8_t &custom, bool &slim) {
  slim = strcmp(item["size"] | "large", "slim") == 0;
  custom = WIDGET_NO_CUSTOM;
  const char *name = item["widget"] | "media";
  if (strcmp(name, "custom") == 0) {
    kind = WIDGET_CUSTOM;
    custom = findCustomWidgetIndex(item["customId"] | "");
  } else {
    kind = widgetKindFromName(name);
  }
}

// Element numbers match the library kinds, so a library widget "shows" itself.
bool widgetShowsElement(uint8_t kind, uint8_t custom, uint8_t element) {
  if (kind != WIDGET_CUSTOM) return kind == element;
  if (custom >= customWidgetCount) return false;
  for (uint8_t i = 0; i < customWidgets[custom].elementCount; i++) {
    if (customWidgets[custom].elements[i] == element) return true;
  }
  return false;
}

/*
  Absent on a config written by a WebConfig older than 2.61, in which case
  every field keeps its compiled default rather than being zeroed - a remote
  that has not been re-synced should still draw sensible widgets.
*/
static uint32_t widgetWallpaperHexColour(const char *value, uint32_t fallback) {
  if (!value || value[0] != '#' || strlen(value) != 7) return fallback;
  char *end = nullptr;
  unsigned long parsed = strtoul(value + 1, &end, 16);
  return end && *end == '\0' ? (uint32_t)(parsed & 0xFFFFFFUL) : fallback;
}

static void resolveWidgetWallpaperPaths(const char *backgroundId,
                                        JsonArrayConst wallpapers,
                                        char *compactPath, size_t compactSize,
                                        char *expandedPath, size_t expandedSize,
                                        WidgetContentPanelStyle &panel) {
  compactPath[0] = '\0';
  expandedPath[0] = '\0';
  panel = {false, 0x303844, 128};
  if (!backgroundId || !backgroundId[0] || strcmp(backgroundId, "theme") == 0 ||
      strcmp(backgroundId, "solid") == 0 || wallpapers.isNull()) return;
  for (JsonObjectConst wallpaper : wallpapers) {
    if (strcmp(wallpaper["id"] | "", backgroundId) != 0) continue;
    const char *compact = wallpaper["runtimePath"] | "";
    const char *expanded = wallpaper["expandedPath"] | "";
    if (strncmp(compact, "/widgets/Wallpapers/", 20) == 0) {
      strlcpy(compactPath, compact, compactSize);
    }
    if (strncmp(expanded, "/widgets/Wallpapers/", 20) == 0) {
      strlcpy(expandedPath, expanded, expandedSize);
    }
    panel.enabled = wallpaper["contentBox"] | false;
    panel.colour = widgetWallpaperHexColour(
      wallpaper["contentBoxColour"] | "#303844", 0x303844);
    int transparency = constrain((int)(wallpaper["contentBoxTransparency"] | 50), 0, 100);
    panel.opacity = (uint8_t)(((100 - transparency) * 255 + 50) / 100);
    return;
  }
}

void applyCustomWidgetsJson(JsonArrayConst rows, JsonArrayConst wallpapers) {
  customWidgetCount = 0;
  memset(customWidgets, 0, sizeof(customWidgets));
  for (JsonObjectConst row : rows) {
    if (customWidgetCount >= MAX_CUSTOM_WIDGETS) break;
    const char *id = row["id"] | "";
    if (!id[0]) continue;
    CustomWidget &widget = customWidgets[customWidgetCount];
    widget.elementCount = 0;
    for (JsonVariantConst element : row["elements"].as<JsonArrayConst>()) {
      uint8_t parsed = widgetElementFromName(element | "");
      if (parsed == 0xFF || widget.elementCount >= CUSTOM_WIDGET_MAX_ELEMENTS) continue;
      widget.elements[widget.elementCount++] = parsed;
    }
    if (!widget.elementCount) continue;
    widget.mediaWhenPlaying = row["mediaWhenPlaying"] | false;
    widget.mediaTakeover = row["mediaTakeover"] | false;
    widget.dateFirst = row["dateFirst"] | false;
    widget.batteryStatistic = batteryStatisticFromName(row["batteryStatistic"] | "");
    widget.powerRange = powerRangeFromName(row["powerRange"] | "", POWER_RANGE_INHERIT);
    strlcpy(widget.id, id, sizeof(widget.id));
    copyDisplayTextAscii(row["name"] | "Widget", widget.name, sizeof(widget.name));
    resolveWidgetWallpaperPaths(row["background"] | "theme", wallpapers,
      widget.wallpaper, sizeof(widget.wallpaper),
      widget.expandedWallpaper, sizeof(widget.expandedWallpaper), widget.panel);
    customWidgetCount++;
  }
}

void applyWidgetSettingsJson(JsonObjectConst widgets, JsonArrayConst wallpapers) {
  if (widgets.isNull()) return;

  JsonObjectConst weather = widgets["weather"].as<JsonObjectConst>();
  if (!weather.isNull()) {
    widgetSettings.weatherSolidBackground = false;
    resolveWidgetWallpaperPaths(weather["background"] | "theme", wallpapers,
      widgetSettings.weatherWallpaper, sizeof(widgetSettings.weatherWallpaper),
      widgetSettings.weatherExpandedWallpaper, sizeof(widgetSettings.weatherExpandedWallpaper),
      widgetContentPanels[WIDGET_WEATHER]);
    strlcpy(widgetSettings.weatherLocation, weather["location"] | "",
            sizeof(widgetSettings.weatherLocation));
    bool hasLatitude = weather["latitude"].is<float>();
    bool hasLongitude = weather["longitude"].is<float>();
    float latitude = hasLatitude ? (float)(weather["latitude"] | 0.0f) : 0.0f;
    float longitude = hasLongitude ? (float)(weather["longitude"] | 0.0f) : 0.0f;
    /*
      Only a genuine move invalidates the cached forecast. This runs on every
      runtime reload - which is every sync, whatever the user actually
      changed - so discarding unconditionally would refetch the weather
      because somebody renamed a button, and would clear the retry backoff
      each time Open-Meteo was unreachable.
    */
    bool moved = latitude != widgetSettings.weatherLatitude ||
                 longitude != widgetSettings.weatherLongitude;
    widgetSettings.weatherLatitude = latitude;
    widgetSettings.weatherLongitude = longitude;
    widgetSettings.weatherValidLocation = hasLatitude && hasLongitude;
    widgetSettings.weatherFahrenheit = strcmp(weather["units"] | "c", "f") == 0;
    widgetSettings.weatherShowRange = weather["showRange"] | true;
    int interval = weather["intervalHours"] | 6;
    // Only values that divide 24, so the schedule lands on the same clock
    // times every day rather than drifting.
    widgetSettings.weatherIntervalHours =
      (interval == 1 || interval == 2 || interval == 4 || interval == 6 ||
       interval == 12 || interval == 24) ? (uint8_t)interval : 6;
    if (moved) {
      weatherReading.valid = false;
      weatherNextAttemptMs = 0;
    }
  }

  JsonObjectConst battery = widgets["battery"].as<JsonObjectConst>();
  if (!battery.isNull()) {
    widgetSettings.batterySolidBackground = false;
    resolveWidgetWallpaperPaths(battery["background"] | "theme", wallpapers,
      widgetSettings.batteryWallpaper, sizeof(widgetSettings.batteryWallpaper),
      widgetSettings.batteryExpandedWallpaper, sizeof(widgetSettings.batteryExpandedWallpaper),
      widgetContentPanels[WIDGET_BATTERY]);
    widgetSettings.batteryShowPercent = battery["showPercent"] | true;
    widgetSettings.batteryShowVoltage = battery["showVoltage"] | false;
    widgetSettings.batteryWarnBelow =
      (uint8_t)constrain((int)(battery["warnBelow"] | 20), 5, 50);
    widgetSettings.batteryStatistic = batteryStatisticFromName(battery["statistic"] | "");
    widgetSettings.batteryPercentInIcon = battery["percentInIcon"] | false;
  }

  JsonObjectConst power = widgets["power"].as<JsonObjectConst>();
  if (!power.isNull()) {
    resolveWidgetWallpaperPaths(power["background"] | "theme", wallpapers,
      widgetSettings.powerWallpaper, sizeof(widgetSettings.powerWallpaper),
      widgetSettings.powerExpandedWallpaper, sizeof(widgetSettings.powerExpandedWallpaper),
      widgetContentPanels[WIDGET_POWER]);
    widgetSettings.powerRange = powerRangeFromName(power["range"] | "", POWER_RANGE_DEFAULT);
    // Colours chosen in WebConfig; an absent or malformed one is the default.
    JsonObjectConst colours = power["colours"].as<JsonObjectConst>();
    const char *stateKeys[POWER_CAT_COUNT] = {"inUse", "light", "deep"};
    for (uint8_t c = 0; c < POWER_CAT_COUNT; c++) {
      powerColours[c] = widgetWallpaperHexColour(colours[stateKeys[c]] | "",
                                                 POWER_DEFAULT_COLOURS[c]);
    }
    powerChargingColour = widgetWallpaperHexColour(colours["charging"] | "",
                                                   POWER_DEFAULT_CHARGING_COLOUR);
    powerLineColour = widgetWallpaperHexColour(colours["line"] | "",
                                               POWER_DEFAULT_LINE_COLOUR);
  }

  JsonObjectConst media = widgets["media"].as<JsonObjectConst>();
  if (!media.isNull()) {
    widgetSettings.mediaSolidBackground = false;
    resolveWidgetWallpaperPaths(media["background"] | "theme", wallpapers,
      widgetSettings.mediaWallpaper, sizeof(widgetSettings.mediaWallpaper),
      widgetSettings.mediaExpandedWallpaper, sizeof(widgetSettings.mediaExpandedWallpaper),
      widgetContentPanels[WIDGET_MEDIA]);
    widgetSettings.mediaUseNamedDevice = strcmp(media["source"] | "auto", "device") == 0;
    strlcpy(widgetSettings.mediaDeviceId, media["deviceId"] | "",
            sizeof(widgetSettings.mediaDeviceId));
    widgetSettings.mediaAutoExpand = media["autoExpand"] | true;
    widgetSettings.mediaArtwork = media["artwork"] | true;
  }

  /*
    Restore the stored forecast before deciding whether one is needed, and
    only ask for a fetch when there is genuinely nothing to show.

    This line used to set weatherFetchWanted unconditionally, so every config
    load - which means every boot, every wake that reloads, and every
    WebConfig sync - forced a trip to the network for a forecast the remote
    very often already had. Together with the reading living only in RAM,
    that is what made the remote turn Wi-Fi on almost every time it woke.

    With a stored reading in hand the slot schedule in serviceWeatherWidget()
    decides when the next fetch is due, which is what it was always meant to
    do. Only re-read from storage when nothing is held, so a sync partway
    through a session does not discard a fresher reading for an identical one.
  */
  if (!weatherReading.valid) loadWeatherReading();
  if (weatherWidgetPlaced && widgetSettings.weatherValidLocation &&
      !weatherReading.valid) {
    weatherFetchWanted = true;
  }

  Serial.printf("Widgets: weather=%s battery(warn %u%%) media(%s)\n",
                widgetSettings.weatherValidLocation ? widgetSettings.weatherLocation : "no location",
                widgetSettings.batteryWarnBelow,
                widgetSettings.mediaUseNamedDevice ? "named device" : "follows the page");
}
