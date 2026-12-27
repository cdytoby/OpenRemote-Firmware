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
Arduino_DataBus *agfxBus = new Arduino_ESP32PAR8(
  PIN_LCD_DC, PIN_LCD_CS, PIN_LCD_WR, PIN_LCD_RD,
  PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3,
  PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7
);
static Arduino_ILI9341 *agfxLcd = new Arduino_ILI9341(agfxBus, PIN_LCD_RST, 0, false, LCD_W, LCD_H);
Arduino_GFX *agfx = agfxLcd;

// The driver that is running. displayDriverChoice is the saved choice, which a
// menu, a sync or a restored backup can change long before the restart that
// applies it; drawing with the other driver meanwhile would break the screen.
uint8_t activeDisplayDriver = 0;
