#include "selftest/lcd_power_test.h"

#include <Arduino.h>

#include "hardware/pins.h"
#include "selftest/pin_probe.h"

struct PowerPin {
  const char *name;
  int gpio;
};

static const PowerPin POWER_PINS[] = {
  {"LCD_EN", PIN_LCD_EN},
  {"LCD_BL", PIN_LCD_BL}
};

// Test 3: the two display power controls. Both are active-low on this board
// (LCD_EN -> Q4 -> +VSW, LCD_BL -> backlight), so each is checked for the
// ability to sit at both levels rather than being clamped.
void testLcdPowerPins(ScreenFailures &failures) {
  Serial.println();
  Serial.println("[3/4] LCD power control pins");

  for (const PowerPin &pin : POWER_PINS) {
    int dh = driveAndRead(pin.gpio, HIGH, 1500);
    int dl = driveAndRead(pin.gpio, LOW, 1500);
    bool ok = (dh == HIGH && dl == LOW);
    Serial.printf("      %-8s gpio %-3d drvH=%d drvL=%d  %s\n",
                  pin.name, pin.gpio, dh, dl, ok ? "pass" : "FAIL");
    if (!ok) {
      char msg[64];
      snprintf(msg, sizeof(msg), "%s(GPIO%d) cannot change state", pin.name, pin.gpio);
      failures.add(msg);
    }
  }
}
