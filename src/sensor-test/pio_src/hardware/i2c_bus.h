#pragma once

#include <Arduino.h>

// I2C device addresses expected on the OMOTE Rev 5 board.
static const uint8_t ADDR_LIS3DH = 0x19;
static const uint8_t ADDR_TCA8418 = 0x34;
static const uint8_t ADDR_MAX17048 = 0x36;
static const uint8_t ADDR_TOUCH = 0x38;

void startI2cBus();
bool i2cDevicePresent(uint8_t address);
bool readBytes(uint8_t address, uint8_t startReg, uint8_t *data, uint8_t length);
bool readReg8(uint8_t address, uint8_t reg, uint8_t &value);
bool readReg16BE(uint8_t address, uint8_t reg, uint16_t &value);
bool writeReg8(uint8_t address, uint8_t reg, uint8_t value);
