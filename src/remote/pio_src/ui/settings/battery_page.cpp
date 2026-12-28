#include "ui/settings/battery_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "power/battery_statistics.h"
#include "power/display_sleep.h"
#include "ui/basic_controls.h"
#include "ui/battery_text.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/setting_row.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

static lv_obj_t *batteryLearningResetConfirmBox = nullptr;
lv_obj_t *batteryMetricNameLabels[8] = {};
lv_obj_t *batteryMetricValueLabels[8] = {};
unsigned long nextBatteryPageRefreshMs = 0;

void updateBatteryMetricLabels(BatteryMetrics metrics) {
  char voltage[20];
  char level[20];
  snprintf(voltage, sizeof(voltage), metrics.voltage >= 0.0f ? "%.2f V" : "Unavailable",
           metrics.voltage);
  snprintf(level, sizeof(level), metrics.percent >= 0.0f ? "%.2f%%" : "Unavailable",
           metrics.percent);
  String values[8] = {
    voltage,
    level,
    signedBatteryValue(metrics.ratePerHour, " per hour"),
    signedBatteryValue(metrics.change1h, " in last hour"),
    signedBatteryValue(metrics.change24h, " in last 24 hours"),
    batteryLearnedAverageText(metrics),
    batteryEstimateText(metrics),
    batterySinceFullText(metrics)
  };
  const char *names[8] = {
    "Voltage", "Battery Level", "Rate", "Last hour", "Last 24 hours",
    "Learned average", batteryEstimateLabel(metrics), "Time since last full charge"
  };
  for (uint8_t i = 0; i < 8; i++) {
    if (batteryMetricNameLabels[i]) lv_label_set_text(batteryMetricNameLabels[i], names[i]);
    if (batteryMetricValueLabels[i]) lv_label_set_text(batteryMetricValueLabels[i], values[i].c_str());
  }
}

static void makeBatteryMetricRows(int firstY, bool omoteStyle = false) {
  BatteryMetrics metrics = currentBatteryMetrics();

  char voltage[20];
  char level[20];
  snprintf(voltage, sizeof(voltage), metrics.voltage >= 0.0f ? "%.2f V" : "Unavailable",
           metrics.voltage);
  snprintf(level, sizeof(level), metrics.percent >= 0.0f ? "%.2f%%" : "Unavailable",
           metrics.percent);
  String values[8] = {
    voltage,
    level,
    signedBatteryValue(metrics.ratePerHour, " per hour"),
    signedBatteryValue(metrics.change1h, " in last hour"),
    signedBatteryValue(metrics.change24h, " in last 24 hours"),
    batteryLearnedAverageText(metrics),
    batteryEstimateText(metrics),
    batterySinceFullText(metrics)
  };
  const char *names[8] = {
    "Voltage", "Battery Level", "Rate", "Last hour", "Last 24 hours",
    "Learned average", batteryEstimateLabel(metrics), "Time since last full charge"
  };
  if (omoteStyle) {
    const int rowH = 48;
    lv_obj_t *card = makeOmoteCard(content, firstY, 8 * rowH + 7);
    for (uint8_t i = 0; i < 8; i++) {
      makeOmoteRow(card, names[i], values[i].c_str(), i * (rowH + 1), rowH, nullptr, nullptr,
                   &batteryMetricNameLabels[i], &batteryMetricValueLabels[i]);
      if (i < 7) makeOmoteDivider(card, (i + 1) * (rowH + 1) - 1);
    }
  } else {
    for (uint8_t i = 0; i < 8; i++) {
      makeSettingRow(names[i], values[i].c_str(), firstY + i * 50, nullptr, nullptr,
                     &batteryMetricNameLabels[i], &batteryMetricValueLabels[i]);
    }
  }
  nextBatteryPageRefreshMs = millis() + 1000UL;
}

static void confirmBatteryLearningReset(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_VALUE_CHANGED ||
      !batteryLearningResetConfirmBox) return;
  const char *choice = lv_msgbox_get_active_btn_text(batteryLearningResetConfirmBox);
  bool confirmed = choice && strcmp(choice, "Reset") == 0;
  lv_msgbox_close(batteryLearningResetConfirmBox);
  batteryLearningResetConfirmBox = nullptr;
  if (physicalNavInputDevice && physicalNavGroup) {
    lv_indev_set_group(physicalNavInputDevice, physicalNavGroup);
  }
  if (!confirmed) return;

  resetBatteryDischargeLearning();
  updateBatteryMetricLabels(currentBatteryMetrics());
  lastWakeMs = millis();
}

static void showBatteryLearningResetConfirmation() {
  if (batteryLearningResetConfirmBox) return;
  static const char *buttons[] = {"Reset", "Cancel", ""};
  batteryLearningResetConfirmBox = lv_msgbox_create(
    lv_scr_act(), "Reset battery learning?",
    "This clears the saved discharge average. A new time estimate will build from future battery use.",
    buttons, false);
  lv_obj_set_width(batteryLearningResetConfirmBox, 220);
  lv_obj_center(batteryLearningResetConfirmBox);
  lv_obj_add_event_cb(batteryLearningResetConfirmBox,
                      confirmBatteryLearningReset,
                      LV_EVENT_VALUE_CHANGED, nullptr);
  if (physicalNavModalGroup) {
    lv_group_remove_all_objs(physicalNavModalGroup);
    lv_obj_t *buttonMatrix = findMsgboxButtonMatrix(batteryLearningResetConfirmBox);
    if (buttonMatrix) lv_group_add_obj(physicalNavModalGroup, buttonMatrix);
    if (physicalNavInputDevice) {
      lv_indev_set_group(physicalNavInputDevice, physicalNavModalGroup);
    }
  }
}

static void batteryLearningResetButtonEvent(lv_event_t *e) {
  if (lv_event_get_code(e) == LV_EVENT_CLICKED) {
    showBatteryLearningResetConfirmation();
  }
}

void renderBatteryPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  renderTopBar("Battery", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  // y=44, not 4: the card at 4 was drawn over the back button's (8,6)-(50,36)
  // footprint and hid it, leaving no way back from this page.
  makeBatteryMetricRows(44, true);
  makeLabel(content, "Battery estimate", 10, 453,
            &lv_font_montserrat_12, textPrimary());
  lv_obj_t *description = makeLabel(
    content,
    "Clears the learned discharge average. The time estimate will rebuild as you use the remote.",
    10, 475, &lv_font_montserrat_10, textPrimary());
  lv_obj_set_width(description, 220);
  lv_label_set_long_mode(description, LV_LABEL_LONG_WRAP);
  lv_obj_set_style_text_opa(description, LV_OPA_60, 0);
  lv_obj_t *reset = makeOmoteButton(content, "Reset Battery Learning",
                                    8, 515, 224, 40, lvRgb(115, 38, 45));
  lv_obj_add_event_cb(reset, batteryLearningResetButtonEvent,
                      LV_EVENT_CLICKED, nullptr);
  addPhysicalNavFocusable(reset);
}
