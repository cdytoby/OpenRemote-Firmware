#include "dashboard/touch_panel.h"

#include <Arduino.h>

#include "dashboard/dashboard_layout.h"
#include "dashboard/panel_drawing.h"
#include "display/colours.h"
#include "display/lcd.h"
#include "sensors/touch_controller.h"

static const int AREA_X = 6;
static const int AREA_Y = DASH_TOUCH_Y + 14;
static const int AREA_W = LCD_WIDTH - 12;
static const int AREA_H = DASH_TOUCH_H - 16;

static int markerX = 0;
static int markerY = 0;
static bool touching = false;
static uint32_t touchCount = 0;

void drawTouchPanel() {
  drawPanel(DASH_TOUCH_Y, DASH_TOUCH_H, "TOUCH  0x38");
}

static void drawStatus(const char *text, uint16_t colour) {
  drawValue(AREA_X + 4, AREA_Y + 2, AREA_W - 8, text, colour);
}

static void showReleased() {
  char text[28];
  snprintf(text, sizeof(text), "released  count %lu", (unsigned long)touchCount);
  drawStatus(text, C_LABEL);
}

static void moveMarker(uint16_t touchX, uint16_t touchY) {
  // Erase the previous marker rather than clearing the whole panel - a full
  // clear each frame is what made the old touch page strobe while dragging.
  if (markerX || markerY) {
    gfx->fillRect(markerX - 7, markerY - 7, 15, 15, C_PANEL);
  }
  markerX = AREA_X + 4 + (int)((long)touchX * (AREA_W - 8) / LCD_WIDTH);
  markerY = AREA_Y + 14 + (int)((long)touchY * (AREA_H - 20) / LCD_HEIGHT);
  gfx->drawCircle(markerX, markerY, 6, C_ORANGE);
  gfx->drawFastHLine(markerX - 8, markerY, 17, C_ORANGE);
  gfx->drawFastVLine(markerX, markerY - 8, 17, C_ORANGE);
}

// Draws inside the touch panel only, so a stray coordinate cannot paint over
// the readouts above it.
void updateTouchPanel() {
  uint16_t x = 0, y = 0;
  if (!readTouchPoint(x, y)) {
    if (touching) showReleased();
    touching = false;
    return;
  }
  if (!touching) touchCount++;
  touching = true;

  moveMarker(x, y);

  char text[28];
  snprintf(text, sizeof(text), "x %3u  y %3u  n %lu", x, y, (unsigned long)touchCount);
  drawStatus(text, C_WHITE);
}
