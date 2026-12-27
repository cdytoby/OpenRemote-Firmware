#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

#include "ui/page_ui.h"
#include "widgets/power_widget.h"

/* ---------------------------------------------------------------------- *
   Widgets

   A widget is a page item that occupies six grid slots - three columns wide
   and two rows deep - or, when slim, three slots in a single row, and draws
   its own face from live data instead of an
   icon and a label. Tapping one expands it to the whole screen.

   Configuration is global per widget kind rather than per placement: two
   Media widgets on two different pages are the same widget reporting two
   different players, and which player that is comes from the page each one
   sits on, not from settings copied into every instance.
 * ---------------------------------------------------------------------- */
enum WidgetKind : uint8_t {
  WIDGET_MEDIA = 0,
  WIDGET_WEATHER = 1,
  WIDGET_BATTERY = 2,
  // Estimated current over time (power_widget.h). Added in 6.03; kinds are
  // only ever stored by name, so the numbers after it could move up.
  WIDGET_POWER = 3,
  WIDGET_KIND_COUNT = 4,
  // The time and date. Not a library widget of its own - it only appears as
  // an element of a custom widget.
  WIDGET_CLOCK = 4,
  // A widget the user built; which one travels beside it as a custom index.
  WIDGET_CUSTOM = 5
};

static const uint8_t WIDGET_NO_CUSTOM = 0xFF;

enum BatteryWidgetStatistic : uint8_t {
  BATTERY_STAT_DEFAULT = 0,
  BATTERY_STAT_LEVEL = 1,
  BATTERY_STAT_VOLTAGE = 2,
  BATTERY_STAT_RATE = 3,
  BATTERY_STAT_CHANGE_1H = 4,
  BATTERY_STAT_CHANGE_24H = 5,
  BATTERY_STAT_SINCE_FULL = 6,
  BATTERY_STAT_ESTIMATE = 7
};

struct WidgetSettings {
  bool weatherSolidBackground;
  char weatherWallpaper[96];
  char weatherExpandedWallpaper[96];
  char weatherLocation[48];
  float weatherLatitude;
  float weatherLongitude;
  bool weatherValidLocation;
  bool weatherFahrenheit;
  bool weatherShowRange;
  uint8_t weatherIntervalHours;

  bool batterySolidBackground;
  char batteryWallpaper[96];
  char batteryExpandedWallpaper[96];
  bool batteryShowPercent;
  bool batteryShowVoltage;
  uint8_t batteryWarnBelow;
  // A single Battery-information-page statistic to show instead of the
  // percentage above - BATTERY_STAT_DEFAULT keeps the toggles' own display.
  uint8_t batteryStatistic;

  bool mediaSolidBackground;
  char mediaWallpaper[96];
  char mediaExpandedWallpaper[96];
  bool mediaUseNamedDevice;
  char mediaDeviceId[48];
  bool mediaAutoExpand;
  bool mediaArtwork;

  // The level drawn inside the battery cell, so a statistic such as "Until
  // empty" can take the headline without losing the percentage.
  bool batteryPercentInIcon;
  char powerWallpaper[96];
  char powerExpandedWallpaper[96];
  uint8_t powerRange;   // index into POWER_RANGE_SECONDS
};

struct WidgetContentPanelStyle {
  bool enabled;
  uint32_t colour;
  uint8_t opacity;
};

/*
  Custom widgets: up to three elements - time and date, weather, battery and
  media - chosen, named and given a background in WebConfig. The elements
  share the library widgets' settings (units, warn level, media source), so a
  custom widget only records which elements it shows and what it sits on.
*/
static const uint8_t MAX_CUSTOM_WIDGETS = 16;
static const uint8_t CUSTOM_WIDGET_MAX_ELEMENTS = 3;

struct CustomWidget {
  char id[40];
  char name[32];
  uint8_t elements[CUSTOM_WIDGET_MAX_ELEMENTS];
  uint8_t elementCount;
  char wallpaper[96];
  char expandedWallpaper[96];
  WidgetContentPanelStyle panel;
  // A custom battery element may choose its own single statistic. DEFAULT
  // inherits the Battery library widget's selection.
  uint8_t batteryStatistic;
  // With media beside other elements: media shows only while something is
  // playing, and/or takes over the whole widget while playing.
  bool mediaWhenPlaying;
  bool mediaTakeover;
  // The time element puts its date first: left of the time on a slim widget,
  // above it on a large one.
  bool dateFirst;
  // A custom power element's own history length, or POWER_RANGE_INHERIT.
  uint8_t powerRange;
};

extern WidgetSettings widgetSettings;
extern WidgetContentPanelStyle widgetContentPanels[WIDGET_KIND_COUNT];
extern CustomWidget customWidgets[MAX_CUSTOM_WIDGETS];
extern uint8_t customWidgetCount;
extern const char *const POWER_RANGE_KEYS[POWER_RANGE_COUNT];

uint8_t findCustomWidgetIndex(const char *id);
void parseWidgetItem(JsonObjectConst item, uint8_t &kind, uint8_t &custom, bool &slim);
bool widgetShowsElement(uint8_t kind, uint8_t custom, uint8_t element);
void applyCustomWidgetsJson(JsonArrayConst rows, JsonArrayConst wallpapers);
void applyWidgetSettingsJson(JsonObjectConst widgets, JsonArrayConst wallpapers);
