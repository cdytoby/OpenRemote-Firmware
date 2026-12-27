#include "widgets/widget_refresh.h"

#include <Arduino.h>
#include <lvgl.h>

#include "model/device.h"
#include "power/battery_gauge.h"
#include "power/charging_state.h"
#include "ui/basic_controls.h"
#include "ui/battery_text.h"
#include "weather/weather_service.h"
#include "widgets/media_art.h"
#include "widgets/power_widget.h"
#include "widgets/weather_glyph.h"
#include "widgets/widget_auto_hide.h"
#include "widgets/widget_cells.h"
#include "widgets/widget_fullscreen.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_media.h"
#include "widgets/widget_media_takeover.h"
#include "widgets/widget_motion.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_text.h"

static uint32_t widgetLastServiceMs = 0;

/*
  Refreshes the values inside an already-built widget rather than rebuilding
  it. A widget that rebuilt itself once a second would re-run layout and
  re-decode its artwork every time, which on a 240x320 panel behind one SPI
  bus is plainly visible.
*/
void refreshWidgetInstance(WidgetInstance &instance) {
  if (!instance.card || !lv_obj_is_valid(instance.card)) return;

  if (instance.kind == WIDGET_POWER) {
    // Short ranges move every second; hours of history every five.
    PowerWidgetUi *ui = instance.power;
    if (!ui) return;
    uint32_t now = millis();
    uint32_t every = ui->model.range <= 2 ? 1000UL : ui->model.range <= 5 ? 5000UL : 30000UL;
    if (ui->refreshedMs && now - ui->refreshedMs < every) return;
    ui->refreshedMs = now;
    refreshPowerWidget(ui);
    return;
  }

  if (instance.kind == WIDGET_CLOCK) {
    char timeText[8];
    char ampm[4];
    char dateText[32];
    formatWidgetClockText(timeText, sizeof(timeText), ampm, sizeof(ampm),
                          dateText, sizeof(dateText),
                          instance.faceWidth >= 180 && instance.faceHeight >= 70);
    setWidgetLabelText(instance.primary, timeText);
    setWidgetLabelText(instance.unit, ampm);
    setWidgetLabelText(instance.secondary, dateText);
    return;
  }

  if (instance.kind == WIDGET_BATTERY) {
    float percent = readBatteryPercent();
    if (percent < 0.0f) return;
    int level = (int)lroundf(percent);
    bool low = level < (int)widgetSettings.batteryWarnBelow;
    if (instance.fill && lv_obj_is_valid(instance.fill)) {
      lv_obj_set_width(instance.fill, (instance.fillTrackWidth * level) / 100);
      lv_obj_set_style_bg_color(instance.fill,
        low ? lvRgb(255, 69, 58) : lvRgb(48, 209, 88), 0);
    }
    if (instance.iconPercent && lv_obj_is_valid(instance.iconPercent)) {
      char inside[8];
      snprintf(inside, sizeof(inside), "%d%%", level);
      setWidgetLabelText(instance.iconPercent, inside);
    }
    // The glyph above always follows the level, whichever statistic is
    // chosen - a single statistic replaces only the text.
    if (instance.batteryStatistic != BATTERY_STAT_DEFAULT) {
      char statValue[24];
      char statLabel[24];
      formatBatteryWidgetStatistic(instance.batteryStatistic, statValue, sizeof(statValue),
                                   statLabel, sizeof(statLabel));
      setWidgetLabelText(instance.primary, statValue);
      setWidgetLabelText(instance.secondary, statLabel);
      return;
    }
    if (instance.primary && lv_obj_is_valid(instance.primary) &&
        (widgetSettings.batteryShowPercent || instance.cell)) {
      char headline[16];
      snprintf(headline, sizeof(headline), "%d%%", level);
      lv_label_set_text(instance.primary, headline);
    }
    if (instance.secondary && lv_obj_is_valid(instance.secondary)) {
      char meta[48];
      float voltage = readBatteryVoltage();
      const char *state = chargingState ? "Charging" : "Discharging";
      if (widgetSettings.batteryShowVoltage && voltage >= 0.0f) {
        snprintf(meta, sizeof(meta), "%.2f V \xE2\x80\xA2 %s", voltage, state);
      } else {
        snprintf(meta, sizeof(meta), "%s", state);
      }
      lv_label_set_text(instance.secondary, meta);
    }
    return;
  }

  if (instance.kind == WIDGET_MEDIA) {
    bool haveMedia = nowPlaying.valid;
    if (instance.primary && lv_obj_is_valid(instance.primary)) {
      setWidgetLabelText(instance.primary,
        haveMedia && nowPlaying.title[0] ? nowPlaying.title : "Nothing playing");
    }
    if (instance.secondary && lv_obj_is_valid(instance.secondary)) {
      Device *player = widgetMediaDevice();
      char idle[64];
      if (player) snprintf(idle, sizeof(idle), "Waiting for %s", player->name);
      else snprintf(idle, sizeof(idle), "No media device on this page");
      const char *secondary = idle;
      if (haveMedia && nowPlaying.subtitle[0]) secondary = nowPlaying.subtitle;
      else if (haveMedia && nowPlaying.source[0]) secondary = nowPlaying.source;
      setWidgetLabelText(instance.secondary, secondary);
    }
    const void *artSource = mediaArtSource();
    bool showArt = widgetSettings.mediaArtwork && haveMedia && artSource;
    bool showYoutube = widgetSettings.mediaArtwork && haveMedia && !artSource &&
                       widgetMediaIsYoutube();
    if (instance.mediaArt && lv_obj_is_valid(instance.mediaArt)) {
      if (showArt) {
        lv_img_set_src(instance.mediaArt, artSource);
        lv_obj_clear_flag(instance.mediaArt, LV_OBJ_FLAG_HIDDEN);
      } else {
        lv_obj_add_flag(instance.mediaArt, LV_OBJ_FLAG_HIDDEN);
      }
    }
    if (instance.mediaPlaceholder && lv_obj_is_valid(instance.mediaPlaceholder)) {
      if (showArt || showYoutube) lv_obj_add_flag(instance.mediaPlaceholder, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_clear_flag(instance.mediaPlaceholder, LV_OBJ_FLAG_HIDDEN);
    }
    if (instance.mediaYoutubeLogo && lv_obj_is_valid(instance.mediaYoutubeLogo)) {
      if (showYoutube) lv_obj_clear_flag(instance.mediaYoutubeLogo, LV_OBJ_FLAG_HIDDEN);
      else lv_obj_add_flag(instance.mediaYoutubeLogo, LV_OBJ_FLAG_HIDDEN);
    }
    bool showVisual = showArt || showYoutube;
    if (!instance.cell && instance.mediaVisualLayout != showVisual) {
      applyWidgetMediaLayout(instance, showVisual);
    }
    uint32_t position = widgetMediaPosition();
    uint32_t duration = nowPlaying.duration;
    if (instance.fill && lv_obj_is_valid(instance.fill)) {
      int filled = duration ? (int)((uint64_t)instance.fillTrackWidth * position / duration) : 0;
      lv_obj_set_width(instance.fill, filled);
    }
    char text[16];
    if (instance.left && lv_obj_is_valid(instance.left)) {
      formatWidgetClock(text, sizeof(text), position, false);
      lv_label_set_text(instance.left, nowPlaying.valid ? text : "0:00");
    }
    if (instance.right && lv_obj_is_valid(instance.right)) {
      uint32_t remaining = duration > position ? duration - position : 0;
      formatWidgetClock(text, sizeof(text), remaining, true);
      lv_label_set_text(instance.right, nowPlaying.valid && duration ? text : "0:00");
    }
    lv_obj_invalidate(instance.card);
    return;
  }

  if (instance.kind == WIDGET_WEATHER && weatherReading.valid) {
    /*
      Redrawn only when the reported weather actually changes - which after
      a cold boot means once, as the first forecast replaces the unknown
      glyph. Rebuilding it every second would churn a dozen objects for a
      value that moves a few times a day.
    */
    if (instance.glyph && lv_obj_is_valid(instance.glyph) &&
        instance.glyphCode != weatherReading.code) {
      instance.glyphCode = weatherReading.code;
      buildWeatherGlyph(instance.glyph, instance.glyphSize, instance.glyphCode);
    }
    if (instance.primary && lv_obj_is_valid(instance.primary)) {
      char temperature[12];
      snprintf(temperature, sizeof(temperature), "%d",
               (int)lroundf(widgetDisplayTemperature(weatherReading.temperatureC)));
      lv_label_set_text(instance.primary, temperature);
      if (instance.unit && lv_obj_is_valid(instance.unit) && !instance.unitFlexLayout) {
        lv_obj_align_to(instance.unit, instance.primary, LV_ALIGN_OUT_RIGHT_TOP, 3,
                        instance.unitOffsetY);
      }
    }
    if (instance.secondary && lv_obj_is_valid(instance.secondary) &&
        weatherReading.condition[0]) {
      lv_label_set_text(instance.secondary, weatherReading.condition);
    }
  }
}

void serviceWidgets(uint32_t now) {
  // A fresh now-playing frame repaints immediately rather than waiting for the
  // one second tick, so a play, pause or track change appears at once.
  if (nowPlayingDirty) {
    nowPlayingDirty = false;
    for (uint8_t i = 0; i < widgetInstanceCount; i++) refreshWidgetInstance(widgetInstances[i]);
    refreshExpandedWidgetInstances();
    updateWidgetMotions();
    updateAutoHideWidgets();
    autoExpandPlayingMedia();
  }
  if (now - widgetLastServiceMs < 1000UL) return;
  widgetLastServiceMs = now;
  for (uint8_t i = 0; i < widgetInstanceCount; i++) refreshWidgetInstance(widgetInstances[i]);
  refreshExpandedWidgetInstances();
  updateWidgetMotions();
  updateAutoHideWidgets();
}
