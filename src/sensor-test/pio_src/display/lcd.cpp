#include "display/lcd.h"

#include <Arduino.h>

#include "hardware/pins.h"

static Arduino_DataBus *bus = new Arduino_ESP32PAR8(
  PIN_LCD_DC,
  PIN_LCD_CS,
  PIN_LCD_WR,
  PIN_LCD_RD,
  PIN_LCD_D0,
  PIN_LCD_D1,
  PIN_LCD_D2,
  PIN_LCD_D3,
  PIN_LCD_D4,
  PIN_LCD_D5,
  PIN_LCD_D6,
  PIN_LCD_D7
);

Arduino_GFX *gfx = new Arduino_ILI9341(
  bus,
  PIN_LCD_RST,
  0,      // rotation 0 - was 2 (180 deg); readTouchPoint() flips to match
  false,  // IPS
  LCD_WIDTH,
  LCD_HEIGHT
);

void lcdPowerOn() {
  pinMode(PIN_LCD_EN, OUTPUT);
  pinMode(PIN_LCD_BL, OUTPUT);

  digitalWrite(PIN_LCD_EN, LOW);
  delay(120);
  digitalWrite(PIN_LCD_BL, LOW);
}

void startLcd() {
  Serial.println("Initialising ILI9341...");
  if (!gfx->begin()) {
    Serial.println("gfx->begin() returned false. Check LCD wiring/power.");
  } else {
    Serial.println("LCD init completed.");
  }
}
