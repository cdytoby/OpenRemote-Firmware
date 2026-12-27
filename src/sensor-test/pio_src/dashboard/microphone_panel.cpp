#include "dashboard/microphone_panel.h"

#include <Arduino.h>

#include "dashboard/dashboard_layout.h"
#include "dashboard/panel_drawing.h"
#include "display/colours.h"
#include "display/lcd.h"

static const int BAR_X = 9;
static const int BAR_Y = DASH_MIC_Y + 16;
static const int BAR_W = 150;
static const int BAR_H = 10;
static const int PEAK_X = BAR_X + BAR_W + 6;

void drawMicrophonePanel() {
  drawPanel(DASH_MIC_Y, 34, "MICROPHONE  I2S");
}

static uint16_t levelColour(float level) {
  return level > 0.75f ? C_RED : (level > 0.35f ? C_YELLOW : C_GREEN);
}

static void updateLevelBar(float level) {
  gfx->drawRect(BAR_X, BAR_Y, BAR_W, BAR_H, C_OUTLINE);
  int fill = (int)(level * (BAR_W - 2));
  gfx->fillRect(BAR_X + 1, BAR_Y + 1, fill, BAR_H - 2, levelColour(level));
  gfx->fillRect(BAR_X + 1 + fill, BAR_Y + 1, (BAR_W - 2) - fill, BAR_H - 2, C_PANEL);
}

void updateMicrophonePanel(const MicrophoneMeter &meter) {
  updateLevelBar(meter.level());

  char text[16];
  if (!meter.running()) snprintf(text, sizeof(text), "off");
  else snprintf(text, sizeof(text), "pk %ld", (long)meter.peak());
  drawValue(PEAK_X, BAR_Y + 1, LCD_WIDTH - PEAK_X - 10, text,
            meter.running() ? C_WHITE : C_RED);
}
