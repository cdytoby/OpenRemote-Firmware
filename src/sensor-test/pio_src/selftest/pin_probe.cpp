#include "selftest/pin_probe.h"

int probe(int gpio, uint8_t mode, uint32_t settleMicros) {
  pinMode(gpio, mode);
  delayMicroseconds(settleMicros);
  return digitalRead(gpio);
}

int driveAndRead(int gpio, int level, uint32_t settleMicros) {
  pinMode(gpio, OUTPUT);
  digitalWrite(gpio, level);
  delayMicroseconds(settleMicros);
  return digitalRead(gpio);
}
