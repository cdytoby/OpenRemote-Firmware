#include "input/tca8418.h"

#include <Arduino.h>
#include <Wire.h>

#include "hardware/i2c_bus.h"
#include "power/bluetooth_idle.h"

static bool tcaWriteRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(ADDR_TCA8418);
  Wire.write(reg);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

bool tcaReadRegister(uint8_t reg, uint8_t &value) {
  Wire.beginTransmission(ADDR_TCA8418);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(ADDR_TCA8418, (uint8_t)1) != 1) return false;
  value = Wire.read();
  return true;
}

void clearTca8418Interrupts() {
  uint8_t ignored = 0;
  // Reading these registers clears the underlying GPI status. INT_STAT cannot
  // release its active-low output while any enabled GPI status remains set.
  tcaReadRegister(0x11, ignored);
  tcaReadRegister(0x12, ignored);
  tcaReadRegister(0x13, ignored);
  tcaWriteRegister(0x02, 0x1F);
}

void initTca8418() {
  tca8418Ready = i2cDevicePresent(ADDR_TCA8418);
  if (!tca8418Ready) {
    Serial.println("TCA8418 keypad: not found");
    return;
  }
  // Rows 0-4 and columns 0-4 form the 5x5 Rev 5 key matrix. S17 is
  // separately wired to ROW5 as an active-low GPI and enters the same FIFO
  // as key events with the TCA8418-defined event number 102.
  tca8418Ready = tcaWriteRegister(0x1D, 0x1F) &&
                  tcaWriteRegister(0x1E, 0x1F) &&
                  tcaWriteRegister(0x1F, 0x00) &&
                  tcaWriteRegister(0x20, 0x20) &&
                  tcaWriteRegister(0x23, 0x00) &&
                  tcaWriteRegister(0x26, 0x00) &&
                  tcaWriteRegister(0x2C, 0x00) &&
                  tcaWriteRegister(0x1A, 0x20) &&
                  tcaWriteRegister(0x01, 0x03);
  if (tca8418Ready) clearTca8418Interrupts();
  Serial.printf("TCA8418 keypad: %s\n", tca8418Ready ? "ready" : "init failed");
}
