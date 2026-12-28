/*
  OpenRemote Rev 6 - hardware self-test + live dashboard

  Version: version.ini. What changed in each version: CHANGELOG.md.

  Purpose:
    - Check the display pins, SD card and microphone once at every start, and
      report the result over USB.
    - Show every subsystem live on one screen.
    - Blink the IR LED on GPIO5 every few seconds as a heartbeat.
*/

#include <Arduino.h>

#include "core/version.h"
#include "dashboard/dashboard.h"
#include "display/lcd.h"
#include "hardware/i2c_bus.h"
#include "hardware/i2c_scan.h"
#include "hardware/ir_led.h"
#include "selftest/self_test.h"
#include "sensors/accelerometer.h"

static void printBanner() {
  Serial.println();
  Serial.println("OpenRemote Rev 6 Sensor Test");
  Serial.println(SENSOR_TEST_VERSION_MARKER);
  Serial.println("---------------------------------------");
  Serial.println("Screen rotation: 0 degrees (touch coordinates flipped to match)");
}

static void startI2cDevices() {
  Serial.println("Starting I2C...");
  startI2cBus();

  scanI2C();
  Serial.printf("Touch controller at 0x38: %s\n",
                i2cDevicePresent(ADDR_TOUCH) ? "found" : "not found");
  initLIS3DH();
}

void setup() {
  Serial.begin(115200);
  delay(500);
  printBanner();
  initIrLed();

  // Self-test runs before the display is brought up: it needs the bus
  // pins to itself, and its result decides whether a white screen later
  // is a bus fault or something past the connector.
  runSelfTest();

  Serial.println("Powering LCD...");
  lcdPowerOn();
  startI2cDevices();
  startLcd();

  // One screen, always on. The self-test above has already released the SD
  // bus, so the microphone can take the shared pins from here on.
  startDashboard();
  startIrHeartbeat();
}

void loop() {
  serviceIrHeartbeat();

  // Deliberately no auto-sleep. This is a bench instrument - a screen that
  // blanks after 60s while someone is probing the board with a meter is worse
  // than useless.
  serviceDashboard();

  delay(8);
}
