#include "widgets/widget_cells.h"

#include <Arduino.h>
#include <lvgl.h>
#include "ui/fonts.h"

#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "weather/weather_service.h"
#include "widgets/power_widget.h"
#include "widgets/weather_glyph.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_text.h"

// Whether the widget being built puts its date before its time. Set by
// buildWidgetContents() for the one widget it is building.
bool widgetBuildDateFirst = false;

// And the power history length it starts on.
uint8_t widgetBuildPowerRange = POWER_RANGE_DEFAULT;

/*
  The time as "10:51" with "PM" kept apart, or "22:51" in 24-hour mode, and
  the date - "Tue 16 Sep", or spelt out where there is room. This always
  matches the status bar clock.
*/
void formatWidgetClockText(char *timeText, size_t timeSize, char *ampm, size_t ampmSize,
                           char *dateText, size_t dateSize, bool longDate) {
  struct tm timeInfo;
  if (!getLocalTime(&timeInfo, 5)) {
    snprintf(timeText, timeSize, "--:--");
    if (ampmSize) ampm[0] = '\0';
    snprintf(dateText, dateSize, "Clock not set");
    return;
  }
  strftime(timeText, timeSize, clock24Hour ? "%H:%M" : "%l:%M", &timeInfo);
  if (!clock24Hour && timeText[0] == ' ') {
    memmove(timeText, timeText + 1, strlen(timeText));
  }
  if (clock24Hour) {
    if (ampmSize) ampm[0] = '\0';
  } else {
    strftime(ampm, ampmSize, "%p", &timeInfo);
  }
  strftime(dateText, dateSize, longDate ? "%A %e %B" : "%a %e %b", &timeInfo);
  // %e pads a single-digit day with a space, leaving "Tue  6 Sep".
  char *gap = strstr(dateText, "  ");
  if (gap) memmove(gap, gap + 1, strlen(gap));
}

// A transparent box that sizes itself to its children and lays them out.
lv_obj_t *makeWidgetFlex(lv_obj_t *parent, lv_flex_flow_t flow, lv_flex_align_t main,
                         lv_flex_align_t cross, int gap) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(box, flow);
  lv_obj_set_flex_align(box, main, cross, cross);
  lv_obj_set_style_pad_row(box, gap, 0);
  lv_obj_set_style_pad_column(box, gap, 0);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  return box;
}

// "10:51" with a smaller "PM" sitting on the same baseline.
lv_obj_t *makeWidgetTime(WidgetInstance &instance, lv_obj_t *parent,
                         const lv_font_t *font, const lv_font_t *ampmFont) {
  lv_obj_t *row = makeWidgetFlex(parent, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START,
                                 LV_FLEX_ALIGN_END, 3);
  instance.primary = makeLabel(row, "--:--", 0, 0, font, textPrimary());
  instance.unit = makeLabel(row, "", 0, 0, ampmFont, widgetMutedColour());
  lv_obj_set_style_pad_bottom(instance.unit,
    max(0, (int)font->base_line - (int)ampmFont->base_line), 0);
  return row;
}

/*
  "24" with its degree sign. The sign is left out of the instance, so the
  refresh changes the number without trying to re-align what the flex row
  already places.
*/
static lv_obj_t *makeWidgetTemperature(WidgetInstance &instance, lv_obj_t *parent,
                                       const lv_font_t *font, const lv_font_t *unitFont) {
  lv_obj_t *row = makeWidgetFlex(parent, LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START,
                                 LV_FLEX_ALIGN_START, 2);
  instance.primary = makeLabel(row, "--", 0, 0, font, textPrimary());
  makeLabel(row, widgetTemperatureUnit(), 0, 0, unitFont, widgetMutedColour());
  return row;
}

// A small battery - outline, fill and nub - whose fill the refresh keeps level.
static lv_obj_t *makeWidgetBatteryGlyph(WidgetInstance &instance, lv_obj_t *parent,
                                        int width, int height) {
  int nub = max(3, height / 5);
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_size(box, width + nub, height);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);

  int border = height >= 24 ? 2 : 1;
  int inset = border + (height >= 24 ? 2 : 1);
  lv_obj_t *outline = lv_obj_create(box);
  lv_obj_remove_style_all(outline);
  lv_obj_set_pos(outline, 0, 0);
  lv_obj_set_size(outline, width, height);
  lv_obj_set_style_radius(outline, max(3, height / 4), 0);
  lv_obj_set_style_border_color(outline, lv_color_white(), 0);
  lv_obj_set_style_border_opa(outline, LV_OPA_40, 0);
  lv_obj_set_style_border_width(outline, border, 0);
  lv_obj_clear_flag(outline, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(outline, LV_OBJ_FLAG_SCROLLABLE);

  instance.fillTrackWidth = width - inset * 2;
  instance.fill = lv_obj_create(box);
  lv_obj_remove_style_all(instance.fill);
  lv_obj_set_pos(instance.fill, inset, inset);
  lv_obj_set_size(instance.fill, 0, height - inset * 2);
  lv_obj_set_style_radius(instance.fill, max(2, height / 6), 0);
  lv_obj_set_style_bg_color(instance.fill, lvRgb(48, 209, 88), 0);
  lv_obj_set_style_bg_opa(instance.fill, LV_OPA_COVER, 0);
  lv_obj_clear_flag(instance.fill, LV_OBJ_FLAG_CLICKABLE);

  lv_obj_t *tip = lv_obj_create(box);
  lv_obj_remove_style_all(tip);
  lv_obj_set_pos(tip, width, height / 4);
  lv_obj_set_size(tip, nub, height / 2);
  lv_obj_set_style_radius(tip, 2, 0);
  lv_obj_set_style_bg_color(tip, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(tip, LV_OPA_40, 0);
  lv_obj_clear_flag(tip, LV_OBJ_FLAG_CLICKABLE);
  return box;
}

// A playback progress bar whose fill the refresh advances.
static void makeWidgetTrack(WidgetInstance &instance, lv_obj_t *parent, int width, int height) {
  lv_obj_t *track = lv_obj_create(parent);
  instance.mediaTrack = track;
  lv_obj_remove_style_all(track);
  lv_obj_set_size(track, width, height);
  lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(track, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(track, LV_OPA_20, 0);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_SCROLLABLE);
  instance.fill = lv_obj_create(track);
  lv_obj_remove_style_all(instance.fill);
  lv_obj_set_pos(instance.fill, 0, 0);
  lv_obj_set_size(instance.fill, 0, height);
  lv_obj_set_style_radius(instance.fill, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(instance.fill, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(instance.fill, LV_OPA_COVER, 0);
  lv_obj_clear_flag(instance.fill, LV_OBJ_FLAG_CLICKABLE);
  instance.fillTrackWidth = width;
}

/*
  One element drawn compactly into `cell`, a box of width x height. Details
  are dropped as the cell shrinks: a narrow column keeps the headline value
  and one line under it, and a slim column keeps only the headline.
*/
void buildWidgetCell(WidgetInstance &instance, lv_obj_t *cell, uint8_t element,
                     int width, int height, WidgetCellStyle style,
                     uint8_t batteryStatistic) {
  initWidgetInstance(instance, cell, element, width, height, style == CELL_ROW);
  instance.batteryStatistic = batteryStatistic;
  instance.cell = true;
  bool roomy = height >= 110;       // an expanded widget with only two rows
  bool wideColumn = width >= 100;   // two columns rather than three
  bool slim = style == CELL_SLIM || style == CELL_SLIM_SINGLE;
  const lv_font_t *small = style == CELL_ROW ? &lv_font_montserrat_16
                         : style == CELL_SLIM ? &lv_font_montserrat_10
                         : &lv_font_montserrat_12;
  int sidePad = style == CELL_SLIM_SINGLE ? 12 : (wideColumn ? 6 : 2);
  lv_obj_set_style_pad_left(cell, sidePad, 0);
  lv_obj_set_style_pad_right(cell, sidePad, 0);
  lv_obj_set_style_pad_row(cell, style == CELL_ROW ? 4 : 2, 0);
  lv_obj_set_style_pad_column(cell, style == CELL_ROW ? 14 : 6, 0);
  int textWidth = width - sidePad * 2;

  auto setFlow = [cell](lv_flex_flow_t flow, lv_flex_align_t main, lv_flex_align_t cross) {
    lv_obj_set_flex_flow(cell, flow);
    lv_obj_set_flex_align(cell, main, cross, cross);
  };

  if (element == WIDGET_CLOCK) {
    if (style == CELL_SLIM_SINGLE) {
      setFlow(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER);
      makeWidgetTime(instance, cell, &lv_font_montserrat_24, &lv_font_montserrat_12);
      instance.secondary = makeWidgetLabel(cell, "", 0, 0, &lv_font_montserrat_12,
        widgetMutedColour(), 96, widgetBuildDateFirst ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_RIGHT);
      if (widgetBuildDateFirst) lv_obj_move_to_index(instance.secondary, 0);
    } else if (style == CELL_SLIM) {
      setFlow(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      makeWidgetTime(instance, cell,
        wideColumn ? &lv_font_montserrat_20 : &lv_font_montserrat_16, &lv_font_montserrat_10);
    } else {
      setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      makeWidgetTime(instance, cell,
        style == CELL_ROW ? (roomy ? &lv_font_montserrat_48 : &lv_font_montserrat_24)
                          : (wideColumn ? &lv_font_montserrat_24 : &lv_font_montserrat_18),
        style == CELL_ROW ? &lv_font_montserrat_16 : &lv_font_montserrat_10);
      instance.secondary = makeWidgetLabel(cell, "", 0, 0, small, widgetMutedColour(),
        textWidth, LV_TEXT_ALIGN_CENTER);
      if (widgetBuildDateFirst) lv_obj_move_to_index(instance.secondary, 0);
    }
    return;
  }

  if (element == WIDGET_POWER) {
    // Laid out absolutely by power_widget.h, edge to edge in its cell.
    lv_obj_set_style_pad_all(cell, 0, 0);
    uint8_t layout = style == CELL_COLUMN ? POWER_LAYOUT_COLUMN
                   : style == CELL_SLIM ? POWER_LAYOUT_SLIM_CELL
                   : style == CELL_SLIM_SINGLE ? POWER_LAYOUT_SLIM
                   : POWER_LAYOUT_ROW;
    instance.power = buildPowerWidget(cell, width, height, layout, widgetBuildPowerRange);
    return;
  }

  if (element == WIDGET_WEATHER) {
    // A large tile or an expanded row stacks the icon above the reading; a
    // slim weather element stays side by side, icon left and reading right.
    int glyphSize = style == CELL_ROW ? (roomy ? 48 : 36)
                  : style == CELL_COLUMN ? (wideColumn ? 34 : 28)
                  : style == CELL_SLIM_SINGLE ? 30 : 20;
    instance.glyphSize = glyphSize;
    instance.glyphCode = weatherReading.valid ? weatherReading.code : -1;
    const lv_font_t *tempFont = style == CELL_ROW
      ? (roomy ? &lv_font_montserrat_24 : &lv_font_montserrat_20)
      : (style == CELL_SLIM ? &lv_font_montserrat_16 : &lv_font_montserrat_20);
    const lv_font_t *unitFont = style == CELL_ROW
      ? &lv_font_openremote_16
      : (style == CELL_SLIM ? &lv_font_openremote_12 : &lv_font_openremote_16);
    // What the library face says until the first forecast; a reading replaces it.
    const char *waiting = weatherReading.valid && weatherReading.condition[0]
      ? weatherReading.condition
      : (widgetSettings.weatherValidLocation ? "Waiting for Wi-Fi" : "No location set");
    if (style == CELL_COLUMN) {
      setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      instance.glyph = makeWeatherGlyph(cell, 0, 0, glyphSize, instance.glyphCode);
      makeWidgetTemperature(instance, cell, tempFont, unitFont);
      instance.secondary = makeWidgetLabel(cell, waiting, 0, 0, &lv_font_montserrat_10,
        widgetMutedColour(), textWidth, LV_TEXT_ALIGN_CENTER);
    } else if (style == CELL_SLIM) {
      setFlow(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      instance.glyph = makeWeatherGlyph(cell, 0, 0, glyphSize, instance.glyphCode);
      makeWidgetTemperature(instance, cell, tempFont, unitFont);
    } else if (style == CELL_SLIM_SINGLE) {
      setFlow(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER);
      instance.glyph = makeWeatherGlyph(cell, 0, 0, glyphSize, instance.glyphCode);
      lv_obj_t *text = makeWidgetFlex(cell, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER,
                                      LV_FLEX_ALIGN_START, 0);
      makeWidgetTemperature(instance, text, tempFont, unitFont);
      instance.secondary = makeWidgetLabel(text, waiting, 0, 0, &lv_font_montserrat_12,
        widgetMutedColour(), max(60, textWidth - glyphSize - 34), LV_TEXT_ALIGN_LEFT);
    } else {
      setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      instance.glyph = makeWeatherGlyph(cell, 0, 0, glyphSize, instance.glyphCode);
      makeWidgetTemperature(instance, cell, tempFont, unitFont);
      instance.secondary = makeWidgetLabel(cell, waiting, 0, 0, &lv_font_montserrat_12,
        widgetMutedColour(), textWidth, LV_TEXT_ALIGN_CENTER);
    }
    return;
  }

  if (element == WIDGET_BATTERY) {
    // A chosen statistic (voltage, rate, ...) is shown smaller and under the
    // glyph; the percentage stays large beside it on a slim tile.
    bool percentage = batteryStatistic == BATTERY_STAT_DEFAULT;
    const lv_font_t *percentFont = style == CELL_ROW
      ? (roomy ? &lv_font_montserrat_24 : &lv_font_montserrat_20)
      : (style == CELL_SLIM ? (wideColumn ? &lv_font_montserrat_16 : &lv_font_montserrat_14)
                            : style == CELL_SLIM_SINGLE ? &lv_font_montserrat_14
                            : &lv_font_montserrat_20);
    if (style == CELL_COLUMN) {
      setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      makeWidgetBatteryGlyph(instance, cell, wideColumn ? 46 : 40, wideColumn ? 22 : 19);
      if (percentage) {
        instance.primary = makeLabel(cell, "--%", 0, 0, percentFont, textPrimary());
      } else {
        // Words, not a two-character percentage: smaller, bounded to the cell
        // and scrolling if it still does not fit.
        instance.primary = makeWidgetStatisticLabel(cell,
          wideColumn ? &lv_font_montserrat_14 : &lv_font_montserrat_12,
          textWidth, textPrimary());
      }
      // A statistic's caption names it ("Estimated until empty"), which is
      // longer than "Discharging" and was being cut to "Estimated until...",
      // so it scrolls too rather than being shortened into something vaguer.
      instance.secondary = percentage
        ? makeWidgetLabel(cell, "", 0, 0, &lv_font_montserrat_10,
            widgetMutedColour(), textWidth, LV_TEXT_ALIGN_CENTER)
        : makeWidgetStatisticLabel(cell, &lv_font_montserrat_10, textWidth,
            widgetMutedColour());
    } else if (style == CELL_SLIM) {
      if (percentage) {
        setFlow(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        makeWidgetBatteryGlyph(instance, cell, 24, 12);
        instance.primary = makeLabel(cell, "--%", 0, 0, percentFont, textPrimary());
      } else {
        setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(cell, 1, 0);
        makeWidgetBatteryGlyph(instance, cell, 24, 12);
        instance.primary = makeWidgetStatisticLabel(cell, &lv_font_montserrat_10,
          textWidth, textPrimary());
      }
    } else if (style == CELL_SLIM_SINGLE) {
      if (percentage) {
        // The percentage is the one value shown large, beside the glyph.
        setFlow(LV_FLEX_FLOW_ROW, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        makeWidgetBatteryGlyph(instance, cell, 40, 19);
        instance.primary = makeLabel(cell, "--%", 0, 0, &lv_font_montserrat_24, textPrimary());
      } else {
        // Every other statistic is smaller and centred under the glyph.
        setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_row(cell, 2, 0);
        makeWidgetBatteryGlyph(instance, cell, 40, 19);
        instance.primary = makeWidgetStatisticLabel(cell, &lv_font_montserrat_14,
          textWidth, textPrimary());
      }
    } else {
      // An expanded custom row stacks the glyph above the value, matching the
      // library's own expanded battery face.
      setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
      makeWidgetBatteryGlyph(instance, cell, roomy ? 48 : 36, roomy ? 22 : 16);
      if (percentage) {
        instance.primary = makeLabel(cell, "--%", 0, 0, percentFont, textPrimary());
      } else {
        instance.primary = makeWidgetStatisticLabel(cell,
          roomy ? &lv_font_montserrat_16 : &lv_font_montserrat_14,
          textWidth, textPrimary());
      }
      instance.secondary = percentage
        ? makeWidgetLabel(cell, "", 0, 0, &lv_font_montserrat_12,
            widgetMutedColour(), textWidth, LV_TEXT_ALIGN_CENTER)
        : makeWidgetStatisticLabel(cell, &lv_font_montserrat_12, textWidth,
            widgetMutedColour());
    }
    return;
  }

  // Media: the title and a progress bar. Never artwork - there is no room.
  setFlow(LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER,
          style == CELL_SLIM_SINGLE ? LV_FLEX_ALIGN_START : LV_FLEX_ALIGN_CENTER);
  lv_obj_set_style_pad_row(cell, slim ? 4 : (style == CELL_ROW ? 6 : 4), 0);
  const lv_font_t *titleFont = style == CELL_ROW ? &lv_font_montserrat_20
                             : style == CELL_SLIM ? &lv_font_montserrat_12
                             : style == CELL_SLIM_SINGLE ? &lv_font_montserrat_16
                             : &lv_font_montserrat_14;
  lv_text_align_t align = style == CELL_SLIM_SINGLE ? LV_TEXT_ALIGN_LEFT : LV_TEXT_ALIGN_CENTER;
  instance.primary = makeWidgetLabel(cell, "Nothing playing", 0, 0, titleFont,
                                     textPrimary(), textWidth, align);
  lv_label_set_long_mode(instance.primary, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_anim_speed(instance.primary, 22, 0);
  if (!slim) {
    instance.secondary = makeWidgetLabel(cell, "", 0, 0, small, widgetMutedColour(),
                                         textWidth, align);
  }
  makeWidgetTrack(instance, cell, style == CELL_SLIM_SINGLE ? textWidth : textWidth - 8,
                  style == CELL_ROW ? 6 : (style == CELL_SLIM ? 3 : 4));
}

// Which elements a widget draws: its own kind, or a custom widget's list.
uint8_t widgetElementsFor(uint8_t kind, uint8_t custom, uint8_t *elements) {
  if (kind == WIDGET_CUSTOM) {
    if (custom >= customWidgetCount) return 0;
    const CustomWidget &widget = customWidgets[custom];
    for (uint8_t i = 0; i < widget.elementCount; i++) elements[i] = widget.elements[i];
    return widget.elementCount;
  }
  elements[0] = kind;
  return 1;
}

lv_obj_t *makeWidgetCellBox(lv_obj_t *parent, int x, int y, int width, int height) {
  lv_obj_t *cell = lv_obj_create(parent);
  lv_obj_remove_style_all(cell);
  lv_obj_set_pos(cell, x, y);
  lv_obj_set_size(cell, width, height);
  lv_obj_clear_flag(cell, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
  return cell;
}

void makeWidgetDivider(lv_obj_t *parent, int x, int y, int width, int height) {
  lv_obj_t *line = glyphBar(parent, x, y, width, height, 0, lv_color_white());
  lv_obj_set_style_bg_opa(line, LV_OPA_20, 0);
}
