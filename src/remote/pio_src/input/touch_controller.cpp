#include "input/touch_controller.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "hardware/i2c_bus.h"
#include "input/touch_input.h"

bool touchFound = false;

TouchSampleStatus readTouchSample(uint16_t &x, uint16_t &y) {
  uint8_t bufA[5];
  if (!readBytes(ADDR_TOUCH, 0x02, bufA, 5)) return TOUCH_SAMPLE_INVALID;
  uint8_t pointCount = bufA[0] & 0x0F;
  if (pointCount == 0) return TOUCH_SAMPLE_RELEASED;
  if (pointCount != 1) return TOUCH_SAMPLE_INVALID;

  uint8_t *current = bufA;
  if (displayModuleChoice == 0) {
    // Adafruit panel only: a single 5-byte read can be corrupted by a brief
    // electrical glitch elsewhere on the shared bus. Re-read immediately
    // (microseconds later, not the next LVGL poll) and only accept the
    // sample once two consecutive reads match byte-for-byte, retrying up to
    // 5 times. A real finger can't move meaningfully in that gap, so
    // genuine touches (including drags) match easily; a corrupted read
    // essentially never reproduces itself bit-for-bit on an immediate
    // re-read. Not needed on the BuyDisplay panel - its touch controller
    // hasn't shown the same glitch, and this guard was the cause of the
    // few-millisecond delay before a BuyDisplay touch registered.
    uint8_t bufB[5];
    uint8_t *previous = bufB;
    bool matched = false;
    for (uint8_t attempt = 0; attempt < 5 && !matched; attempt++) {
      memcpy(previous, current, 5);
      if (!readBytes(ADDR_TOUCH, 0x02, current, 5)) return TOUCH_SAMPLE_INVALID;
      uint8_t retryPointCount = current[0] & 0x0F;
      if (retryPointCount == 0) return TOUCH_SAMPLE_RELEASED;
      if (retryPointCount != 1) continue;
      matched = memcmp(current, previous, 5) == 0;
    }
    if (!matched) return TOUCH_SAMPLE_INVALID;
  }

  uint16_t rawX = ((uint16_t)(current[1] & 0x0F) << 8) | current[2];
  uint16_t rawY = ((uint16_t)(current[3] & 0x0F) << 8) | current[4];
  if (rawX >= LCD_W || rawY >= LCD_H) return TOUCH_SAMPLE_INVALID;

  // The LCD now uses its normal rotation (0). The touch controller's native
  // coordinates run in the opposite direction, so rotate both axes by 180
  // degrees to keep touches aligned with the displayed controls.
  x = (LCD_W - 1) - rawX;
  y = (LCD_H - 1) - rawY;
  return TOUCH_SAMPLE_PRESSED;
}

bool readTouch(uint16_t &x, uint16_t &y) {
  return readTouchSample(x, y) == TOUCH_SAMPLE_PRESSED;
}

void sleepTouchController() {
  // Do not put the FT5x06 into register-level hibernate here. On Rev 5 the
  // touch controller shares the LCD rail and does not reliably accept the I2C
  // wake sequence afterwards. Keep the low-current controller awake and reset
  // only LVGL's gesture state before the display sleeps.
  if (touchInputDevice) lv_indev_reset(touchInputDevice, nullptr);
  lvTouchDown = false;
  touchWasDown = false;
  touchPendingConfirmCount = 0;
  touchQuarantineActive = true;
  touchQuarantineStartedMs = millis();
  touchAcceptAfterMs = millis() + 80UL;
  touchReleasedSinceMs = 0;
}

void wakeTouchController(uint32_t settleMs) {
  if (touchInputDevice) lv_indev_reset(touchInputDevice, nullptr);
  lvTouchDown = false;
  touchWasDown = false;
  touchPendingConfirmCount = 0;
  touchQuarantineActive = true;
  touchQuarantineStartedMs = millis();
  touchAcceptAfterMs = millis() + settleMs;
  touchReleasedSinceMs = 0;
}
