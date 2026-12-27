#include "hardware/ir_led.h"

#include <Arduino.h>

#include "hardware/pins.h"

static const unsigned long FIRST_BLINK_DELAY_MS = 1500;
static const unsigned long BLINK_INTERVAL_MS = 3500;
static const unsigned long BLINK_LENGTH_MS = 90;

static unsigned long nextBlinkMs = 0;
static unsigned long offAtMs = 0;

static void irLed(bool on) {
  digitalWrite(PIN_IR_LED, on ? LOW : HIGH);
}

void initIrLed() {
  pinMode(PIN_IR_LED, OUTPUT);
  irLed(false);
}

void startIrHeartbeat() {
  nextBlinkMs = millis() + FIRST_BLINK_DELAY_MS;
}

void serviceIrHeartbeat() {
  unsigned long now = millis();

  if (offAtMs != 0 && now >= offAtMs) {
    irLed(false);
    offAtMs = 0;
  }

  if (now >= nextBlinkMs) {
    Serial.println("IR heartbeat blink");
    irLed(true);
    offAtMs = now + BLINK_LENGTH_MS;
    nextBlinkMs = now + BLINK_INTERVAL_MS;
  }
}
