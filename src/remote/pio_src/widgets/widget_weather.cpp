#include "widgets/widget_weather.h"

#include <Arduino.h>
#include <lvgl.h>
#include "ui/fonts.h"

#include "ui/basic_controls.h"
#include "weather/weather_service.h"
#include "widgets/weather_glyph.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_text.h"

/* -------------------------------------------------------------- weather */
void buildWidgetWeatherFace(WidgetInstance &instance, lv_obj_t *parent,
                            int width, int height, bool expanded) {
  int pad = expanded ? 16 : 10;
  bool haveReading = weatherReading.valid;

  char temperature[12];
  if (haveReading) {
    snprintf(temperature, sizeof(temperature), "%d",
             (int)lroundf(widgetDisplayTemperature(weatherReading.temperatureC)));
  } else {
    snprintf(temperature, sizeof(temperature), "--");
  }

  /* -1 means "no reading", which draws the unknown glyph. */
  instance.glyphCode = haveReading ? weatherReading.code : -1;
  instance.glyphSize = expanded ? 72 : 40;
  instance.glyph = makeWeatherGlyph(parent,
    (width - instance.glyphSize) / 2,
    expanded ? 10 : 3,
    instance.glyphSize, instance.glyphCode);

  // The number and its unit travel as one measured, centred group, so one,
  // two and negative digits and "--" all stay centred beneath the icon.
  lv_obj_t *temperatureRow = lv_obj_create(parent);
  lv_obj_remove_style_all(temperatureRow);
  lv_obj_set_size(temperatureRow, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
  lv_obj_set_flex_flow(temperatureRow, LV_FLEX_FLOW_ROW);
  lv_obj_set_flex_align(temperatureRow, LV_FLEX_ALIGN_START,
                        LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
  lv_obj_set_style_pad_column(temperatureRow, 3, 0);
  lv_obj_clear_flag(temperatureRow, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(temperatureRow, LV_OBJ_FLAG_SCROLLABLE);
  instance.primary = makeLabel(temperatureRow, temperature, 0, 0,
    expanded ? &lv_font_montserrat_48 : &lv_font_montserrat_24, textPrimary());
  instance.unit = makeLabel(temperatureRow, widgetTemperatureUnit(), 0, 0,
    expanded ? &lv_font_openremote_20 : &lv_font_openremote_16, widgetMutedColour());
  lv_obj_set_style_pad_top(instance.unit, expanded ? 8 : 3, 0);
  instance.unitFlexLayout = true;
  lv_obj_update_layout(temperatureRow);
  lv_obj_align(temperatureRow, LV_ALIGN_TOP_MID, 0, expanded ? 88 : 46);

  const char *condition = haveReading && weatherReading.condition[0]
    ? weatherReading.condition
    : (widgetSettings.weatherValidLocation ? "Waiting for Wi-Fi" : "No location set");

  if (expanded) {
    instance.secondary = makeWidgetLabel(parent, condition, pad, 156,
      &lv_font_montserrat_18, textPrimary(), width - pad * 2, LV_TEXT_ALIGN_CENTER);
    makeWidgetLabel(parent,
      widgetSettings.weatherLocation[0] ? widgetSettings.weatherLocation : "Set a location in WebConfig",
      pad, 182, &lv_font_montserrat_12, widgetMutedColour(), width - pad * 2,
      LV_TEXT_ALIGN_CENTER);
  } else {
    // The tile reads as one centred column: icon, temperature, condition.
    instance.secondary = makeWidgetLabel(parent, condition, pad, 74,
      &lv_font_montserrat_12, textPrimary(), width - pad * 2, LV_TEXT_ALIGN_CENTER);
  }

  if (!widgetSettings.weatherShowRange || !haveReading || !weatherReading.rangeValid) return;

  char range[28];
  snprintf(range, sizeof(range), "%d%s / %d%s",
           (int)lroundf(widgetDisplayTemperature(weatherReading.highC)), widgetTemperatureUnit(),
           (int)lroundf(widgetDisplayTemperature(weatherReading.lowC)), widgetTemperatureUnit());
  // The high/low range fits the expanded view; the tile keeps the three
  // centred lines above.
  if (expanded) {
    makeWidgetLabel(parent, range, pad, 210, &lv_font_openremote_20,
                    widgetMutedColour(), width - pad * 2, LV_TEXT_ALIGN_CENTER);
  }
}
