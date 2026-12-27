#include "sensors/battery_gauge.h"

#include <Arduino.h>

#include "hardware/i2c_bus.h"

static const uint8_t REG_VCELL = 0x02;
static const uint8_t REG_SOC = 0x04;
static const uint8_t REG_CRATE = 0x16;

bool readMAX17048(float &voltage, float &percent, float &rate) {
  uint16_t vcell = 0;
  uint16_t soc = 0;
  uint16_t crate = 0;

  if (!readReg16BE(ADDR_MAX17048, REG_VCELL, vcell)) return false;
  if (!readReg16BE(ADDR_MAX17048, REG_SOC, soc)) return false;
  readReg16BE(ADDR_MAX17048, REG_CRATE, crate);

  // MAX17048 VCELL is a 12-bit value in bits 15:4, 1.25mV per LSB.
  voltage = (float)(vcell >> 4) * 0.00125f;

  // SOC is 8.8 fixed point percent.
  percent = (float)(soc >> 8) + ((float)(soc & 0xFF) / 256.0f);

  // CRATE is signed 16-bit, approximately 0.208%/hour per LSB.
  rate = (float)((int16_t)crate) * 0.208f;
  return true;
}
