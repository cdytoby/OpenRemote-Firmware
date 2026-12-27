#include "widgets/widget_contents.h"

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/power_widget.h"
#include "widgets/weather_glyph.h"
#include "widgets/widget_battery.h"
#include "widgets/widget_cells.h"
#include "widgets/widget_clock.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_media.h"
#include "widgets/widget_motion.h"
#include "widgets/widget_power.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_weather.h"

static void buildWidgetFace(WidgetInstance &instance, lv_obj_t *parent, uint8_t kind,
                            int width, int height, bool expanded,
                            uint8_t batteryStatistic);

// The media element's index in a custom widget whose media animates, or -1.
static int8_t animatedMediaIndex(uint8_t kind, uint8_t custom) {
  if (kind != WIDGET_CUSTOM || custom >= customWidgetCount) return -1;
  const CustomWidget &widget = customWidgets[custom];
  if (widget.elementCount < 2 || !(widget.mediaWhenPlaying || widget.mediaTakeover)) return -1;
  for (uint8_t i = 0; i < widget.elementCount; i++) {
    if (widget.elements[i] == WIDGET_MEDIA) return (int8_t)i;
  }
  return -1;
}

uint8_t widgetInstancesNeeded(uint8_t kind, uint8_t custom) {
  uint8_t elements[CUSTOM_WIDGET_MAX_ELEMENTS];
  uint8_t count = widgetElementsFor(kind, custom, elements);
  if (count && animatedMediaIndex(kind, custom) >= 0 && customWidgets[custom].mediaTakeover) {
    count++;
  }
  return count;
}

/*
  Builds a custom widget whose media element animates, or returns 0 to leave
  the widget to the ordinary layout. Every cell is built at its narrowest
  share, so it only ever grows; a flex cell re-centres its content as it
  widens, and anything wider than a shrinking cell is clipped by it.
*/
static uint8_t buildAnimatedWidgetContents(lv_obj_t *card, uint8_t kind, uint8_t custom,
                                           int width, int height, bool expanded, bool slim,
                                           WidgetInstance *instances, uint8_t capacity) {
  int8_t mediaIndex = animatedMediaIndex(kind, custom);
  if (mediaIndex < 0) return 0;
  const CustomWidget &widget = customWidgets[custom];
  uint8_t needed = widget.elementCount + (widget.mediaTakeover ? 1 : 0);
  if (needed > capacity) return 0;
  WidgetMotion *motion = nullptr;
  if (expanded) {
    clearWidgetMotion(widgetExpandedMotion);
    motion = &widgetExpandedMotion;
  } else if (widgetMotionCount < MAX_WIDGET_MOTIONS) {
    motion = &widgetMotions[widgetMotionCount];
    clearWidgetMotion(*motion);
  }
  if (!motion) return 0;

  motion->card = card;
  motion->count = widget.elementCount;
  motion->mediaIndex = (uint8_t)mediaIndex;
  motion->custom = custom;
  motion->expanded = expanded;
  motion->width = (int16_t)width;
  motion->height = (int16_t)height;
  motion->top = expanded ? 6 : 0;
  motion->length = (int16_t)(expanded ? height - 6 - 28 : width);
  uint8_t batteryStatistic = resolvedBatteryStatistic(kind, custom);

  motion->stage = makeWidgetCellBox(card, 0, 0, width, height);
  int equal = motion->length / motion->count;
  WidgetCellStyle style = expanded ? CELL_ROW : (slim ? CELL_SLIM : CELL_COLUMN);
  for (uint8_t i = 0; i < motion->count; i++) {
    if (i) {
      motion->dividers[i] = expanded
        ? glyphBar(motion->stage, 18, 0, width - 36, 1, 0, lv_color_white())
        : glyphBar(motion->stage, 0, slim ? 9 : 14, 1, height - (slim ? 18 : 28), 0,
                   lv_color_white());
      lv_obj_set_style_bg_opa(motion->dividers[i], LV_OPA_20, 0);
    }
    int cellWidth = expanded ? width : equal;
    int cellHeight = expanded ? equal : height;
    motion->cells[i] = makeWidgetCellBox(motion->stage, 0, 0, cellWidth, cellHeight);
    buildWidgetCell(instances[i], motion->cells[i], widget.elements[i],
                    cellWidth, cellHeight, style, batteryStatistic);
  }

  uint8_t used = motion->count;
  if (widget.mediaTakeover) {
    // The whole widget's worth of media - artwork and all on a large tile.
    motion->takeover = makeWidgetCellBox(card, width, 0, width, height);
    if (slim && !expanded) {
      buildWidgetCell(instances[used], motion->takeover, WIDGET_MEDIA, width, height,
                      CELL_SLIM_SINGLE, batteryStatistic);
    } else {
      buildWidgetFace(instances[used], motion->takeover, WIDGET_MEDIA, width, height, expanded,
                      batteryStatistic);
    }
    used++;
  }

  // Drawn straight in its current state; only later changes animate.
  bool data = widgetMediaHasData();
  motion->mediaShown = !widget.mediaWhenPlaying || data;
  motion->share = motion->mediaShown ? 256 : 0;
  motion->takenOver = widget.mediaTakeover && data;
  motion->push = motion->takenOver ? 256 : 0;
  layoutWidgetMotion(motion);
  positionWidgetTakeover(motion);
  for (uint8_t i = 0; i < used; i++) {
    instances[i].tile = card;
    instances[i].ownerKind = kind;
    instances[i].custom = custom;
    if (instances[i].power) instances[i].power->owner = custom;
  }
  if (!expanded) widgetMotionCount++;
  return used;
}

/*
  Builds a widget's contents into `card` and records every live instance in
  `instances`, returning how many it used. The card is already styled.
*/
uint8_t buildWidgetContents(lv_obj_t *card, uint8_t kind, uint8_t custom, int width,
                            int height, bool expanded, bool slim,
                            WidgetInstance *instances, uint8_t capacity) {
  uint8_t elements[CUSTOM_WIDGET_MAX_ELEMENTS];
  uint8_t count = widgetElementsFor(kind, custom, elements);
  if (count > capacity) count = capacity;
  if (!count) return 0;

  widgetBuildDateFirst = kind == WIDGET_CUSTOM && custom < customWidgetCount &&
                         customWidgets[custom].dateFirst;
  widgetBuildPowerRange = resolvedPowerRange(kind, custom);
  uint8_t batteryStatistic = resolvedBatteryStatistic(kind, custom);
  uint8_t animated = buildAnimatedWidgetContents(card, kind, custom, width, height,
                                                 expanded, slim, instances, capacity);
  if (animated) return animated;

  if (count == 1 && (!slim || expanded)) {
    buildWidgetFace(instances[0], card, elements[0], width, height, expanded,
                    batteryStatistic);
  } else if (expanded) {
    // Rows down the screen, above the "Tap to close" line.
    const int top = 6;
    int rowHeight = (height - top - 28) / count;
    for (uint8_t i = 0; i < count; i++) {
      int y = top + rowHeight * i;
      if (i) makeWidgetDivider(card, 18, y, width - 36, 1);
      lv_obj_t *cell = makeWidgetCellBox(card, 0, y, width, rowHeight);
      buildWidgetCell(instances[i], cell, elements[i], width, rowHeight, CELL_ROW,
                      batteryStatistic);
    }
  } else {
    int cellWidth = width / count;
    WidgetCellStyle style = slim ? (count == 1 ? CELL_SLIM_SINGLE : CELL_SLIM) : CELL_COLUMN;
    for (uint8_t i = 0; i < count; i++) {
      int x = cellWidth * i;
      int cellW = i == count - 1 ? width - x : cellWidth;
      if (i) makeWidgetDivider(card, x, slim ? 9 : 14, 1, height - (slim ? 18 : 28));
      lv_obj_t *cell = makeWidgetCellBox(card, x, 0, cellW, height);
      buildWidgetCell(instances[i], cell, elements[i], cellW, height, style,
                      batteryStatistic);
    }
  }
  for (uint8_t i = 0; i < count; i++) {
    instances[i].tile = card;
    instances[i].ownerKind = kind;
    instances[i].custom = custom;
    if (instances[i].power) instances[i].power->owner = custom;
  }
  return count;
}

static void buildWidgetFace(WidgetInstance &instance, lv_obj_t *parent, uint8_t kind,
                            int width, int height, bool expanded,
                            uint8_t batteryStatistic) {
  initWidgetInstance(instance, parent, kind, width, height, expanded);
  if (kind == WIDGET_WEATHER) buildWidgetWeatherFace(instance, parent, width, height, expanded);
  else if (kind == WIDGET_BATTERY) {
    buildWidgetBatteryFace(instance, parent, width, height, expanded, batteryStatistic);
  }
  else if (kind == WIDGET_CLOCK) buildWidgetClockFace(instance, parent, width, height, expanded);
  else if (kind == WIDGET_POWER) {
    instance.power = buildPowerWidget(parent, width, height,
      expanded ? POWER_LAYOUT_FULL : POWER_LAYOUT_LARGE, widgetBuildPowerRange);
  }
  else buildWidgetMediaFace(instance, parent, width, height, expanded);
}
