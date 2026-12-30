#include "display/display_drivers.h"

#include <Arduino.h>
#include <Arduino_GFX_Library.h>

#include "display/lcd_panel.h"
#include "display/openremote_display.h"
#include "hardware/pins.h"

OpenRemoteDisplay tft;

// Diagnostic alternative to the LovyanGFX driver above: the exact synchronous,
// non-DMA Arduino_GFX path firmware used before 2.07 (see changelog), offered
// as a runtime-selectable fallback to test whether LovyanGFX's 40MHz parallel
// DMA transfers are an electrical contributor to phantom touches on the
// shared I2C bus. Selected via Debug > Display Driver; takes effect on reboot.
//
// With DISPLAY_DRIVER_ARDUINO_DMA it uses the LCD peripheral instead, as OMOTE
// does: nearly as fast as LovyanGFX, and reported to cause fewer ghost touches.
Arduino_DataBus *agfxBus = nullptr;
Arduino_GFX *agfx = nullptr;

// The driver that is running. displayDriverChoice is the saved choice, which a
// menu, a sync or a restored backup can change long before the restart that
// applies it; drawing with the other driver meanwhile would break the screen.
uint8_t activeDisplayDriver = 0;

// Arduino_ESP32LCD8 returns while its only buffer is still being sent, and would
// fill it again meanwhile. A command waits until the bus is idle; this one does
// nothing (NOP).
static void waitForArduinoDma() {
  if (activeDisplayDriver != DISPLAY_DRIVER_ARDUINO_DMA) return;
  agfxBus->beginWrite();
  agfxBus->writeCommand(0x00);
  agfxBus->endWrite();
}

bool startArduinoDisplay() {
  bool dma = activeDisplayDriver == DISPLAY_DRIVER_ARDUINO_DMA;
  if (dma) {
    agfxBus = new Arduino_ESP32LCD8(
      PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_WR, PIN_LCD_RD,
      PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3,
      PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);
  } else {
    agfxBus = new Arduino_ESP32PAR8(
      PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_WR, PIN_LCD_RD,
      PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3,
      PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7);
  }
  // The library's default (type 1) leaves out the gamma curves, which looks washed
  // out. Type 2 has the same colour and voltage values as LovyanGFX. Not without
  // DMA: that driver is the rescue, and type 1 is known to work on every panel.
  if (dma && displayModuleChoice != DISPLAY_MODULE_ST7789) {
    agfx = new Arduino_ILI9341(agfxBus, PIN_LCD_RST, 0, false, LCD_W, LCD_H, 0, 0, 0, 0,
                               ili9341_type2_init_operations, sizeof(ili9341_type2_init_operations));
  } else {
    agfx = new Arduino_ILI9341(agfxBus, PIN_LCD_RST, 0, false, LCD_W, LCD_H);
  }
  if (!(dma ? agfx->begin(arduinoDmaBusHz()) : agfx->begin())) return false;
  agfx->fillScreen(0x0000);
  waitForArduinoDma();
  return true;
}

void drawArduinoBitmap(int32_t x, int32_t y, const uint16_t *pixels, int32_t w, int32_t h) {
  // With DMA, at most what fits the bus's buffer at once, so that every
  // transfer has finished before the buffer is filled again.
  int32_t rowsAtOnce = activeDisplayDriver == DISPLAY_DRIVER_ARDUINO_DMA ? 1920 / w : h;
  for (int32_t row = 0; row < h; row += rowsAtOnce) {
    int32_t rows = min(rowsAtOnce, h - row);
    agfx->draw16bitRGBBitmap(x, y + row, const_cast<uint16_t *>(pixels + row * w), w, rows);
    waitForArduinoDma();
  }
}
