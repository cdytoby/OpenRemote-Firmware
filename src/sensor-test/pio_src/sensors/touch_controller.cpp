#include "sensors/touch_controller.h"

#include "display/lcd.h"
#include "hardware/i2c_bus.h"

static const uint8_t REG_TOUCH_COUNT = 0x02;

bool readTouchPoint(uint16_t &x, uint16_t &y) {
  // FT6206/FT6236/CST026-compatible register pattern:
  // 0x02 = touch count, 0x03..0x06 = first touch X/Y.
  uint8_t data[5];
  if (!readBytes(ADDR_TOUCH, REG_TOUCH_COUNT, data, sizeof(data))) {
    return false;
  }

  uint8_t touches = data[0] & 0x0F;
  if (touches == 0) {
    return false;
  }

  x = ((uint16_t)(data[1] & 0x0F) << 8) | data[2];
  y = ((uint16_t)(data[3] & 0x0F) << 8) | data[4];

  if (x >= LCD_WIDTH) x = LCD_WIDTH - 1;
  if (y >= LCD_HEIGHT) y = LCD_HEIGHT - 1;

  // The panel moved from rotation 2 to rotation 0, but the touch controller
  // reports in its own fixed orientation and knows nothing about that. Without
  // this flip every press would land diagonally opposite where it was made -
  // the reticle would track the finger mirrored through the centre of the
  // screen. Clamping happens first, so both results stay within the panel.
  x = LCD_WIDTH - 1 - x;
  y = LCD_HEIGHT - 1 - y;

  return true;
}
