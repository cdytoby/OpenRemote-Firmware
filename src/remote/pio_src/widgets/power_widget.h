/*
  Power widget: an estimated-current graph with the remote's power states
  shaded behind it, plus the share of time and charge each state took.

  Plain LVGL 8.3 and C only, so the firmware and tools/widget_preview (which
  renders it on a desktop for design review) compile exactly the same
  drawing code. The firmware supplies the history through powerSeriesSource.

  Every figure here is an estimate. The MAX17048 measures no current; the
  firmware converts what it knows - screen, CPU clock, radio, how much of
  BLE idle the CPU spent light-sleeping - into milliamps with a fixed model.
*/
#pragma once

#include <lvgl.h>

enum PowerCategory : uint8_t {
  POWER_CAT_IN_USE = 0,      // awake: screen on, or screen off but not sleeping
  POWER_CAT_LIGHT = 1,       // light sleep, including BLE-connected idle
  POWER_CAT_DEEP = 2,
  POWER_CAT_COUNT = 3,
  POWER_CAT_NONE = 0xFF
};

// One step of the history. It holds from t until the next point's t.
// Eight bytes: the battery level fits beside the state by packing those two.
struct PowerPoint {
  uint32_t t;            // epoch seconds
  uint16_t mA10;         // estimated current, tenths of a milliamp
  uint8_t category : 2;  // PowerCategory
  uint8_t charging : 1;
  uint8_t percent;       // battery level then, 0-100; POWER_PERCENT_UNKNOWN
};

static const uint8_t POWER_PERCENT_UNKNOWN = 0xFF;
static_assert(sizeof(PowerPoint) == 8, "a week of history is sized for 8-byte points");

struct PowerSeries {
  uint32_t count;
  bool (*at)(uint32_t index, PowerPoint &out);   // 0 is the oldest
  uint32_t now;                                  // epoch seconds; 0 = unknown
  float nowPercent;                              // the level now; NAN = unknown
};

static const uint8_t POWER_RANGE_COUNT = 9;
static const uint8_t POWER_RANGE_DEFAULT = 3;
static const uint16_t POWER_GRAPH_MAX_COLUMNS = 220;

static const uint32_t POWER_DEFAULT_CHARGING_COLOUR = 0x30D158;
static const uint32_t POWER_DEFAULT_LINE_COLOUR = 0xFFFFFF;

struct PowerGraphModel {
  uint16_t columns;
  uint8_t range;
  float mA[POWER_GRAPH_MAX_COLUMNS];            // NAN where there is no data
  uint8_t category[POWER_GRAPH_MAX_COLUMNS];
  uint8_t charging[POWER_GRAPH_MAX_COLUMNS];
  float seconds[POWER_CAT_COUNT];               // time in each state, whole range
  float mAh[POWER_CAT_COUNT];                   // charge used in each state
  float coveredSeconds;
  float totalMah;
  float averageMa;                              // NAN with no data
  float startPercent;   // battery level where the graph starts, NAN unknown
  float endPercent;     // ... and where it ends (now)
  // How it is drawn.
  bool axisLabels;      // 1/10/100 mA labels and the time axis
  bool grid;
  uint8_t lineWidth;
};

// ------------------------------------------------------------------ faces
enum PowerWidgetLayout : uint8_t {
  POWER_LAYOUT_SLIM,      // a slim tile on its own, 224 x 44
  POWER_LAYOUT_LARGE,     // a large tile, 224 x 96
  POWER_LAYOUT_FULL,      // the full-screen view, with the range dropdown
  POWER_LAYOUT_COLUMN,    // one column of a large custom widget
  POWER_LAYOUT_SLIM_CELL, // one column of a slim custom widget
  POWER_LAYOUT_ROW        // one row of an expanded custom widget
};

struct PowerWidgetUi {
  PowerGraphModel model;
  lv_obj_t *graph;
  lv_obj_t *value;       // average current
  lv_obj_t *detail;      // mAh and range, or "avg" and range
  lv_obj_t *dropdown;
  lv_obj_t *levels;      // large tile: battery level at the start and end
  const lv_font_t *valueFont;   // the headline's size; it only ever steps down
  lv_obj_t *share[POWER_CAT_COUNT];    // "12%" per state
  lv_obj_t *shareMah[POWER_CAT_COUNT]; // full screen: [0] is "used in <range>"
  lv_obj_t *shareMahLabel[POWER_CAT_COUNT]; // full screen: mAh per state
  uint8_t layout;
  uint32_t refreshedMs;  // the firmware's refresh throttle
  uint8_t owner;         // the firmware's: which widget's setting this face shows
};

extern PowerSeries (*powerSeriesSource)();
extern const uint32_t POWER_RANGE_SECONDS[POWER_RANGE_COUNT];
extern const char *const POWER_RANGE_NAME[POWER_RANGE_COUNT];
extern const uint32_t POWER_DEFAULT_COLOURS[POWER_CAT_COUNT];
extern uint32_t powerColours[POWER_CAT_COUNT];
extern uint32_t powerChargingColour;
extern uint32_t powerLineColour;
extern void (*powerRangeChosenHook)(PowerWidgetUi *ui);

lv_obj_t *powerLabel(lv_obj_t *parent, const char *text, int x, int y,
                     const lv_font_t *font, lv_color_t colour, int width = 0,
                     lv_text_align_t align = LV_TEXT_ALIGN_LEFT);
lv_color_t powerMuted();
PowerWidgetUi *buildPowerWidget(lv_obj_t *parent, int width, int height,
                                uint8_t layout, uint8_t range);
void refreshPowerWidget(PowerWidgetUi *ui);
