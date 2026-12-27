#include "widgets/widget_battery.h"

#include <Arduino.h>
#include <lvgl.h>

#include "power/battery_gauge.h"
#include "power/charging_state.h"
#include "ui/basic_controls.h"
#include "ui/battery_text.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_text.h"

/* -------------------------------------------------------------- battery */
void buildWidgetBatteryFace(WidgetInstance &instance, lv_obj_t *parent,
                            int width, int height, bool expanded,
                            uint8_t batteryStatistic) {
  int pad = expanded ? 16 : 10;
  float percent = readBatteryPercent();
  float voltage = readBatteryVoltage();
  int level = percent >= 0.0f ? (int)lroundf(percent) : 0;
  bool low = percent >= 0.0f && level < (int)widgetSettings.batteryWarnBelow;

  int cellWidth = expanded ? 140 : 58;
  int cellHeight = expanded ? 62 : 28;
  int cellX = (width - cellWidth) / 2;
  int cellY = expanded ? 34 : 12;

  lv_obj_t *cell = lv_obj_create(parent);
  lv_obj_remove_style_all(cell);
  lv_obj_set_pos(cell, cellX, cellY);
  lv_obj_set_size(cell, cellWidth, cellHeight);
  lv_obj_set_style_radius(cell, expanded ? 12 : 7, 0);
  lv_obj_set_style_border_color(cell, lv_color_white(), 0);
  lv_obj_set_style_border_opa(cell, LV_OPA_40, 0);
  lv_obj_set_style_border_width(cell, 2, 0);
  lv_obj_set_style_pad_all(cell, 3, 0);
  lv_obj_clear_flag(cell, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);

  int innerWidth = cellWidth - 10;
  int innerHeight = cellHeight - 10;
  instance.fill = lv_obj_create(cell);
  lv_obj_remove_style_all(instance.fill);
  lv_obj_set_pos(instance.fill, 0, 0);
  lv_obj_set_size(instance.fill, (innerWidth * level) / 100, innerHeight);
  lv_obj_set_style_radius(instance.fill, expanded ? 8 : 4, 0);
  lv_obj_set_style_bg_color(instance.fill, low ? lvRgb(255, 69, 58) : lvRgb(48, 209, 88), 0);
  lv_obj_set_style_bg_opa(instance.fill, LV_OPA_COVER, 0);
  lv_obj_clear_flag(instance.fill, LV_OBJ_FLAG_CLICKABLE);
  instance.fillTrackWidth = innerWidth;
  if (widgetSettings.batteryPercentInIcon && percent >= 0.0f) {
    // White over a dimmed fill reads across both the filled and the empty
    // part of the cell (approved from the 6.03 design screenshots).
    lv_obj_set_style_bg_opa(instance.fill, (lv_opa_t)150, 0);
    char inside[8];
    snprintf(inside, sizeof(inside), "%d%%", level);
    instance.iconPercent = makeLabel(cell, inside, 0, 0,
      expanded ? &lv_font_montserrat_24 : &lv_font_montserrat_14, textPrimary());
    lv_obj_center(instance.iconPercent);
  }

  // The nub on the end of the cell, drawn as its own object so the outline
  // above stays a plain rounded rectangle.
  lv_obj_t *nub = lv_obj_create(parent);
  lv_obj_remove_style_all(nub);
  lv_obj_set_pos(nub, cellX + cellWidth, cellY + cellHeight / 2 - (expanded ? 10 : 5));
  lv_obj_set_size(nub, expanded ? 6 : 4, expanded ? 20 : 10);
  lv_obj_set_style_radius(nub, 3, 0);
  lv_obj_set_style_bg_color(nub, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(nub, LV_OPA_40, 0);
  lv_obj_clear_flag(nub, LV_OBJ_FLAG_CLICKABLE);

  instance.batteryStatistic = batteryStatistic;
  bool singleStat = batteryStatistic != BATTERY_STAT_DEFAULT;
  char statValue[24];
  char statLabel[24];
  if (singleStat) {
    formatBatteryWidgetStatistic(batteryStatistic, statValue, sizeof(statValue),
                                 statLabel, sizeof(statLabel));
  }

  char headline[24];
  if (singleStat) {
    strlcpy(headline, statValue, sizeof(headline));
  } else if (widgetSettings.batteryShowPercent && percent >= 0.0f) {
    snprintf(headline, sizeof(headline), "%d%%", level);
  } else {
    snprintf(headline, sizeof(headline), "%s", percent >= 0.0f ? "Battery" : "No gauge");
  }

  // The headline sits centred beneath the cell on a large tile, matching the
  // expanded view's column rather than running beside the glyph.
  int textX = pad;
  int textWidth = width - pad * 2;
  lv_text_align_t align = LV_TEXT_ALIGN_CENTER;
  // A statistic is words rather than a two-character percentage, so it takes
  // a smaller size and scrolls if it is still too long, instead of being cut
  // short with dots at 48pt.
  const lv_font_t *headlineFont = singleStat
    ? (expanded ? &lv_font_montserrat_24 : &lv_font_montserrat_20)
    : (expanded ? &lv_font_montserrat_48 : &lv_font_montserrat_24);
  instance.primary = makeWidgetLabel(parent, headline, textX,
    expanded ? 118 : cellY + cellHeight + 4,
    headlineFont, textPrimary(), textWidth, align);
  if (singleStat) {
    lv_label_set_long_mode(instance.primary, LV_LABEL_LONG_SCROLL_CIRCULAR);
    lv_obj_set_style_anim_speed(instance.primary, 22, 0);
  }

  char meta[48];
  if (singleStat) {
    strlcpy(meta, statLabel, sizeof(meta));
  } else {
    const char *state = chargingState ? "Charging" : "Discharging";
    if (widgetSettings.batteryShowVoltage && voltage >= 0.0f) {
      snprintf(meta, sizeof(meta), "%.2f V \xE2\x80\xA2 %s", voltage, state);
    } else {
      snprintf(meta, sizeof(meta), "%s", state);
    }
  }
  instance.secondary = makeWidgetLabel(parent, meta, textX,
    expanded ? 186 : cellY + cellHeight + 32, &lv_font_montserrat_12, widgetMutedColour(),
    textWidth, align);
}

uint8_t resolvedBatteryStatistic(uint8_t kind, uint8_t custom) {
  if (kind == WIDGET_CUSTOM && custom < customWidgetCount &&
      customWidgets[custom].batteryStatistic != BATTERY_STAT_DEFAULT) {
    return customWidgets[custom].batteryStatistic;
  }
  return widgetSettings.batteryStatistic;
}
