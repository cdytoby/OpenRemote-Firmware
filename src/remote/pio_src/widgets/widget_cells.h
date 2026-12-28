#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_instance.h"

/* ------------------------------------------------------ custom widgets *
   A custom widget is up to three elements sharing one tile. One element on
   a large tile draws exactly the face its library widget draws. Otherwise
   the tile is split into equal cells - columns across a tile, rows down the
   expanded view - and each element draws a compact version of itself sized
   to its cell. Every cell is a WidgetInstance of its element's kind, so
   refreshWidgetInstance() keeps it live exactly as it does a library widget.
   A slim tile is one grid row, and never has room for media artwork.
 * ---------------------------------------------------------------------- */
enum WidgetCellStyle : uint8_t {
  CELL_COLUMN,       // one of two or three columns on a large tile
  CELL_SLIM,         // one of two or three columns on a slim tile
  CELL_SLIM_SINGLE,  // the only element on a slim tile
  CELL_ROW           // one of the rows of an expanded custom widget
};

extern bool widgetBuildDateFirst;
extern uint8_t widgetBuildPowerRange;

void formatWidgetClockText(char *timeText, size_t timeSize, char *ampm, size_t ampmSize,
                           char *dateText, size_t dateSize, bool longDate);
lv_obj_t *makeWidgetFlex(lv_obj_t *parent, lv_flex_flow_t flow, lv_flex_align_t main,
                         lv_flex_align_t cross, int gap);
lv_obj_t *makeWidgetTime(WidgetInstance &instance, lv_obj_t *parent,
                         const lv_font_t *font, const lv_font_t *ampmFont);
void buildWidgetCell(WidgetInstance &instance, lv_obj_t *cell, uint8_t element,
                     int width, int height, WidgetCellStyle style,
                     uint8_t batteryStatistic);
uint8_t widgetElementsFor(uint8_t kind, uint8_t custom, uint8_t *elements);
lv_obj_t *makeWidgetCellBox(lv_obj_t *parent, int x, int y, int width, int height);
void makeWidgetDivider(lv_obj_t *parent, int x, int y, int width, int height);
