#include "dashboard/battery_panel.h"

#include <Arduino.h>

#include "dashboard/dashboard_layout.h"
#include "dashboard/panel_drawing.h"
#include "display/colours.h"
#include "sensors/battery_gauge.h"

void drawBatteryPanel() {
  drawPanel(DASH_BATT_Y, 34, "BATTERY  MAX17048");
}

void updateBatteryPanel() {
  float voltage = 0, percent = 0, rate = 0;
  if (!readMAX17048(voltage, percent, rate)) {
    drawValue(DASH_TEXT_X, DASH_BATT_Y + 18, DASH_TEXT_W, "not responding", C_RED);
    return;
  }
  char text[40];
  snprintf(text, sizeof(text), "%.2fV  %.0f%%  %+.1f%%/h", voltage, percent, rate);
  uint16_t colour = percent < 15.0f ? C_RED : (percent < 40.0f ? C_YELLOW : C_GREEN);
  drawValue(DASH_TEXT_X, DASH_BATT_Y + 18, DASH_TEXT_W, text, colour);
}
