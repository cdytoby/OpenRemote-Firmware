#include "hardware/i2c_bus.h"

#include <Wire.h>

#include "hardware/pins.h"

void startI2cBus() {
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
}

bool i2cDevicePresent(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

bool readBytes(uint8_t address, uint8_t startReg, uint8_t *data, uint8_t length) {
  Wire.beginTransmission(address);
  Wire.write(startReg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom((int)address, (int)length) != length) {
    return false;
  }

  for (uint8_t i = 0; i < length; i++) {
    data[i] = Wire.read();
  }
  return true;
}

bool readReg8(uint8_t address, uint8_t reg, uint8_t &value) {
  return readBytes(address, reg, &value, 1);
}

bool readReg16BE(uint8_t address, uint8_t reg, uint16_t &value) {
  uint8_t data[2];
  if (!readBytes(address, reg, data, sizeof(data))) {
    return false;
  }
  value = ((uint16_t)data[0] << 8) | data[1];
  return true;
}

bool writeReg8(uint8_t address, uint8_t reg, uint8_t value) {
  Wire.beginTransmission(address);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}
