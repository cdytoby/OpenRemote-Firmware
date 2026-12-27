#include "hardware/i2c_scan.h"

#include <Arduino.h>

#include "hardware/i2c_bus.h"

static const char *i2cName(uint8_t address) {
  switch (address) {
    case ADDR_LIS3DH: return "LIS3DH accel";
    case ADDR_TCA8418: return "TCA8418 keypad";
    case ADDR_MAX17048: return "MAX17048 battery";
    case ADDR_TOUCH: return "Touch controller";
    default: return "Unknown";
  }
}

void scanI2C() {
  Serial.println("Scanning full 7-bit I2C address range...");
  Serial.println("Range: 0x01 to 0x7E");

  uint8_t foundCount = 0;
  for (uint8_t address = 0x01; address <= 0x7E; address++) {
    if (i2cDevicePresent(address)) {
      foundCount++;
      Serial.printf("  Found 0x%02X %s\n", address, i2cName(address));
    }
  }

  Serial.printf("Scan complete: %u device(s)\n", foundCount);
}
