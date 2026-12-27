#include "selftest/lcd_bus_test.h"

#include <Arduino.h>

#include "hardware/pins.h"
#include "selftest/pin_probe.h"

struct BusPin {
  const char *name;
  int gpio;
  const char *j2Pad;
};

// The 12 signals that carry the display image, with their J2 pad numbers so a
// failure here maps straight onto a connector pin to probe.
static const BusPin LCD_BUS[] = {
  {"LCD_D0", PIN_LCD_D0, "32"},
  {"LCD_D1", PIN_LCD_D1, "31"},
  {"LCD_D2", PIN_LCD_D2, "30"},
  {"LCD_D3", PIN_LCD_D3, "29"},
  {"LCD_D4", PIN_LCD_D4, "28"},
  {"LCD_D5", PIN_LCD_D5, "27"},
  {"LCD_D6", PIN_LCD_D6, "26"},
  {"LCD_D7", PIN_LCD_D7, "25"},
  {"LCD_WR", PIN_LCD_WR, "36"},
  {"LCD_RD", PIN_LCD_RD, "35"},
  {"LCD_DC", PIN_LCD_DC, "37"},
  {"LCD_CS", PIN_LCD_CS, "38"}
};

static const char *levelFault(int pu, int pd, int dh, int dl) {
  if (pu == LOW  && pd == LOW  && dh == LOW)  return "stuck LOW (short to GND)";
  if (pu == HIGH && pd == HIGH && dl == HIGH) return "stuck HIGH (short to 3V3)";
  if (pu != HIGH) return "pull-up did not read high";
  if (pd != LOW)  return "pull-down did not read low";
  if (dh != HIGH) return "cannot drive high";
  if (dl != LOW)  return "cannot drive low";
  return nullptr;
}

// Test 1: each pin must follow its own pull-up and pull-down, and must follow
// the output driver in both directions. A pin welded to GND or 3V3 by a solder
// bridge fails at least one of the four.
void testLcdLevels(ScreenFailures &failures) {
  Serial.println();
  Serial.println("[1/4] LCD bus - stuck-level test");
  Serial.println("      pin      gpio  J2   pu  pd  drvH drvL  result");

  for (const BusPin &pin : LCD_BUS) {
    int pu = probe(pin.gpio, INPUT_PULLUP);
    int pd = probe(pin.gpio, INPUT_PULLDOWN);
    int dh = driveAndRead(pin.gpio, HIGH);
    int dl = driveAndRead(pin.gpio, LOW);
    const char *fault = levelFault(pu, pd, dh, dl);

    Serial.printf("      %-8s %-5d %-4s %d   %d   %d    %d    %s\n",
                  pin.name, pin.gpio, pin.j2Pad, pu, pd, dh, dl,
                  fault ? "FAIL" : "pass");
    if (fault) {
      char msg[64];
      snprintf(msg, sizeof(msg), "%s(GPIO%d/J2.%s) %s", pin.name, pin.gpio, pin.j2Pad, fault);
      failures.add(msg);
    }
  }
}

static void pullDownOnly(const BusPin &driven) {
  for (const BusPin &other : LCD_BUS) {
    if (&other != &driven) pinMode(other.gpio, INPUT_PULLUP);
  }
  pinMode(driven.gpio, OUTPUT);
  digitalWrite(driven.gpio, LOW);
  delayMicroseconds(800);
}

static void reportShort(const BusPin &driven, const BusPin &follower, ScreenFailures &failures) {
  Serial.printf("      SHORT: %s (GPIO%d/J2.%s) <-> %s (GPIO%d/J2.%s)\n",
                driven.name, driven.gpio, driven.j2Pad,
                follower.name, follower.gpio, follower.j2Pad);
  char msg[80];
  snprintf(msg, sizeof(msg), "%s shorted to %s", driven.name, follower.name);
  failures.add(msg);
}

// Test 2: drive one pin low while every other bus pin is pulled up. Any other
// pin that follows it down shares copper with it - the classic hand-solder
// bridge between neighbouring fine-pitch pads.
void testLcdShorts(ScreenFailures &failures) {
  Serial.println();
  Serial.println("[2/4] LCD bus - short-between-pins test");
  bool anyShort = false;

  for (const BusPin &driven : LCD_BUS) {
    pullDownOnly(driven);
    for (const BusPin &other : LCD_BUS) {
      if (&other != &driven && digitalRead(other.gpio) == LOW) {
        anyShort = true;
        reportShort(driven, other, failures);
      }
    }
  }
  if (!anyShort) Serial.println("      no shorts detected between the 12 bus pins - pass");
}

// Restore every bus pin to the state Arduino_GFX expects before the display is
// initialised. Leaving them as inputs after the tests above would leave the
// panel unable to latch anything.
void restoreLcdBus() {
  for (const BusPin &pin : LCD_BUS) {
    pinMode(pin.gpio, OUTPUT);
    digitalWrite(pin.gpio, LOW);
  }
}
