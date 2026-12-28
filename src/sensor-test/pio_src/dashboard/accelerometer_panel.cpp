#include "dashboard/accelerometer_panel.h"

#include <Arduino.h>

#include "dashboard/dashboard_layout.h"
#include "dashboard/panel_drawing.h"
#include "display/colours.h"
#include "display/lcd.h"
#include "sensors/accelerometer.h"

static const int BAR_CENTRE_X = 120;
static const int BAR_MAX_LENGTH = 96;
static const int NUMBER_X = 180;

static int barY(uint8_t axis) {
  return DASH_ACC_Y + 17 + axis * 12;
}

static void drawCentreLine(uint8_t axis) {
  gfx->drawFastVLine(BAR_CENTRE_X, barY(axis), 9, C_OUTLINE);
}

void drawAccelerometerPanel() {
  drawPanel(DASH_ACC_Y, 58, "ACCELEROMETER  LIS3DH");

  // Axis letters are static; only the bars and numbers move.
  const char *letters[3] = {"X", "Y", "Z"};
  for (uint8_t axis = 0; axis < 3; axis++) {
    gfx->setTextSize(1);
    gfx->setTextColor(C_LABEL);
    gfx->setCursor(DASH_TEXT_X, barY(axis) + 1);
    gfx->print(letters[axis]);
    drawCentreLine(axis);
  }
}

static void updateAxis(uint8_t axis, int16_t value, uint16_t colour) {
  int y = barY(axis);
  // Clear the whole bar lane, then redraw from the centre line outward.
  gfx->fillRect(22, y, 196, 9, C_PANEL);
  drawCentreLine(axis);

  int length = (int)((long)value * BAR_MAX_LENGTH / 1100);   // +-1100 counts ~= +-1g
  length = constrain(length, -BAR_MAX_LENGTH, BAR_MAX_LENGTH);
  if (length >= 0) gfx->fillRect(BAR_CENTRE_X, y + 2, length, 5, colour);
  else             gfx->fillRect(BAR_CENTRE_X + length, y + 2, -length, 5, colour);

  char text[10];
  snprintf(text, sizeof(text), "%+5d", value);
  drawValue(NUMBER_X, y, 38, text, C_WHITE);
}

void updateAccelerometerPanel() {
  int16_t x = 0, y = 0, z = 0;
  if (!readLIS3DH(x, y, z)) {
    drawValue(DASH_TEXT_X, DASH_ACC_Y + 18, DASH_TEXT_W, "read failed", C_RED);
    return;
  }
  updateAxis(0, x, C_RED);
  updateAxis(1, y, C_GREEN);
  updateAxis(2, z, C_CYAN);
}
