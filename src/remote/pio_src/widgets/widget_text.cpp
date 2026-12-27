#include "widgets/widget_text.h"

#include <Arduino.h>
#include <lvgl.h>

#include "ui/basic_controls.h"
#include "widgets/widget_settings.h"

lv_color_t widgetMutedColour() {
  return lvRgb(150, 165, 182);
}

void setWidgetLabelText(lv_obj_t *label, const char *text) {
  if (!label || !lv_obj_is_valid(label)) return;
  const char *current = lv_label_get_text(label);
  if (!current || strcmp(current, text ? text : "") != 0) {
    lv_label_set_text(label, text ? text : "");
  }
}

lv_obj_t *makeWidgetLabel(lv_obj_t *parent, const char *text, int x, int y,
                          const lv_font_t *font, lv_color_t colour, int width,
                          lv_text_align_t align) {
  lv_obj_t *label = makeLabel(parent, text, x, y, font, colour);
  if (width > 0) {
    lv_obj_set_width(label, width);
    // Height as well as width: LV_LABEL_LONG_DOT shortens text that does not
    // fit the label's size, and a label with no fixed height simply grows to
    // fit instead, wrapping over whatever is underneath.
    lv_obj_set_height(label, lv_font_get_line_height(font));
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(label, align, 0);
  }
  return label;
}

/*
  A chosen battery statistic's value. Two things a plain makeLabel() gets
  wrong here: with no width it auto-sizes and simply runs outside its cell
  (a 20pt "Collecting data" ran clear across the tile), and with a width it
  would be cut short with dots instead. This is bounded to the cell AND
  scrolls when the text is longer than the space, the same treatment the
  media title gets in these cells. setWidgetLabelText() only writes when the
  text actually changes, so the per-second refresh never restarts the scroll.
*/
lv_obj_t *makeWidgetStatisticLabel(lv_obj_t *parent, const lv_font_t *font, int width,
                                   lv_color_t colour,
                                   lv_text_align_t align) {
  lv_obj_t *label = makeWidgetLabel(parent, "--", 0, 0, font, colour, width, align);
  lv_label_set_long_mode(label, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_anim_speed(label, 22, 0);
  return label;
}

void formatWidgetClock(char *out, size_t size, uint32_t seconds, bool negative) {
  uint32_t hours = seconds / 3600U;
  uint32_t minutes = (seconds / 60U) % 60U;
  uint32_t remainder = seconds % 60U;
  const char *sign = negative ? "-" : "";
  if (hours) snprintf(out, size, "%s%lu:%02lu:%02lu", sign, (unsigned long)hours,
                      (unsigned long)minutes, (unsigned long)remainder);
  else snprintf(out, size, "%s%lu:%02lu", sign, (unsigned long)minutes,
                (unsigned long)remainder);
}

float widgetDisplayTemperature(float celsius) {
  return widgetSettings.weatherFahrenheit ? (celsius * 9.0f / 5.0f) + 32.0f : celsius;
}

const char *widgetTemperatureUnit() {
  return widgetSettings.weatherFahrenheit ? "\xC2\xB0" "F" : "\xC2\xB0" "C";
}
