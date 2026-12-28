#include "power/battery_gauge.h"

#include <Arduino.h>

#include "hardware/i2c_bus.h"

float readBatteryPercent() {
  uint16_t soc = 0;
  if (!readReg16BE(ADDR_MAX17048, 0x04, soc)) return -1.0f;
  float percent = (float)(soc >> 8) + ((float)(soc & 0xFF) / 256.0f);
  return constrain(percent, 0.0f, 100.0f);
}

float readBatteryVoltage() {
  uint16_t raw = 0;
  if (!readReg16BE(ADDR_MAX17048, 0x02, raw)) return -1.0f;
  return (float)raw * 0.000078125f;
}

float readBatteryRatePerHour() {
  uint16_t raw = 0;
  if (!readReg16BE(ADDR_MAX17048, 0x16, raw)) return NAN;
  return (float)(int16_t)raw * 0.208f;
}
