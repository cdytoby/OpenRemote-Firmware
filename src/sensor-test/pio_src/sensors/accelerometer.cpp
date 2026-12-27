#include "sensors/accelerometer.h"

#include "hardware/i2c_bus.h"

static const uint8_t REG_WHO_AM_I = 0x0F;
static const uint8_t REG_CTRL1 = 0x20;
static const uint8_t REG_CTRL4 = 0x23;
static const uint8_t REG_OUT_X_L = 0x28;
static const uint8_t AUTO_INCREMENT = 0x80;
static const uint8_t LIS3DH_ID = 0x33;

void initLIS3DH() {
  uint8_t whoAmI = 0;
  if (!readReg8(ADDR_LIS3DH, REG_WHO_AM_I, whoAmI) || whoAmI != LIS3DH_ID) {
    Serial.println("LIS3DH not found or wrong WHO_AM_I");
    return;
  }

  // CTRL_REG1: 100 Hz, all axes enabled.
  writeReg8(ADDR_LIS3DH, REG_CTRL1, 0x57);
  // CTRL_REG4: High resolution, +/-2g.
  writeReg8(ADDR_LIS3DH, REG_CTRL4, 0x88);
  Serial.println("LIS3DH initialised");
}

bool readLIS3DH(int16_t &x, int16_t &y, int16_t &z) {
  uint8_t data[6];
  if (!readBytes(ADDR_LIS3DH, REG_OUT_X_L | AUTO_INCREMENT, data, sizeof(data))) {
    return false;
  }

  int16_t rawX = (int16_t)((uint16_t)data[1] << 8 | data[0]);
  int16_t rawY = (int16_t)((uint16_t)data[3] << 8 | data[2]);
  int16_t rawZ = (int16_t)((uint16_t)data[5] << 8 | data[4]);

  // In high-resolution +/-2g mode, the useful value is left-aligned.
  // Shift to a readable signed value. Treat roughly as mg for bring-up.
  x = rawX >> 4;
  y = rawY >> 4;
  z = rawZ >> 4;
  return true;
}
