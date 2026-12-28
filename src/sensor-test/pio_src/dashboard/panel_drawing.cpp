#include "dashboard/panel_drawing.h"

#include "dashboard/dashboard_layout.h"
#include "display/colours.h"
#include "display/lcd.h"

void drawPanel(int y, int h, const char *title) {
  gfx->fillRoundRect(4, y, LCD_WIDTH - 8, h, 4, C_PANEL);
  gfx->drawRoundRect(4, y, LCD_WIDTH - 8, h, 4, C_OUTLINE);
  gfx->setTextSize(1);
  gfx->setTextColor(C_LABEL);
  gfx->setCursor(DASH_TEXT_X, y + 4);
  gfx->print(title);
}

void drawValue(int x, int y, int w, const char *text, uint16_t colour) {
  gfx->fillRect(x, y, w, 8, C_PANEL);
  gfx->setTextSize(1);
  gfx->setTextColor(colour);
  gfx->setCursor(x, y);
  gfx->print(text);
}
