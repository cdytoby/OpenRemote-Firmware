#include "sensors/accelerometer.h"

#include <Arduino.h>

#include "hardware/i2c_bus.h"
#include "hardware/pins.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"

static const uint8_t MOTION_WAKE_LEAST_SENSITIVE_DEGREES = 60;
static const uint8_t MOTION_WAKE_MOST_SENSITIVE_DEGREES = 3;
static const uint8_t MOTION_WAKE_LEAST_SENSITIVE_THRESHOLD = 54; // 864 mg.
static const uint8_t MOTION_WAKE_MOST_SENSITIVE_THRESHOLD = 3;   // 48 mg.

bool lis3dhReady = false;

bool configureLis3dhAwake() {
  if (!lis3dhReady) return false;
  // 100 Hz, all axes, high-resolution +/-2g while the UI is awake.
  return writeReg8(ADDR_LIS3DH, 0x22, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x30, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x20, 0x57) &&
         writeReg8(ADDR_LIS3DH, 0x21, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x23, 0x88) &&
         writeReg8(ADDR_LIS3DH, 0x24, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x25, 0x00);
}

uint8_t motionWakeAngleDegrees() {
  return (uint8_t)map(constrain(wakeSensitivity, (uint8_t)1, (uint8_t)100),
                      1, 100, MOTION_WAKE_LEAST_SENSITIVE_DEGREES,
                      MOTION_WAKE_MOST_SENSITIVE_DEGREES);
}

static uint8_t motionWakeInterruptThreshold() {
  return (uint8_t)map(constrain(wakeSensitivity, (uint8_t)1, (uint8_t)100),
                      1, 100, MOTION_WAKE_LEAST_SENSITIVE_THRESHOLD,
                      MOTION_WAKE_MOST_SENSITIVE_THRESHOLD);
}

bool configureLis3dhBleIdleOrientation() {
  if (!lis3dhReady || !raiseToWake) return false;
  // BLE idle keeps the CPU available for HID, so use low-rate raw orientation
  // samples rather than a high-pass interrupt. This measures a real pickup
  // angle and cannot retrigger from the accelerometer mode-change transient.
  // LPen=1 (bit 3) runs the analog front end in the LIS3DH's low-power mode
  // (8-bit output) instead of normal mode, cutting its standby current for
  // the potentially long stretches BLE-connected idle can last.
  return writeReg8(ADDR_LIS3DH, 0x22, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x30, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x20, 0x3F) &&
         writeReg8(ADDR_LIS3DH, 0x21, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x23, 0x80) &&
         writeReg8(ADDR_LIS3DH, 0x24, 0x00) &&
         writeReg8(ADDR_LIS3DH, 0x25, 0x00);
}

bool configureLis3dhMotionWake() {
  if (!lis3dhReady || !raiseToWake) return false;
  // A 25 Hz low-power-mode sample rate responds promptly to lifting while
  // drawing less current than normal mode did at the same rate (LPen=1, bit
  // 3 of 0x20). The low-cutoff high-pass filter retains slow movement while
  // rejecting the stationary gravity vector. INT1_THS is still 16 mg/LSB at
  // +/-2g - the interrupt generator's threshold scaling is tied to the
  // analog full-scale range, not the LPen output-resolution bit.
  uint8_t threshold = motionWakeInterruptThreshold();
  bool configured = writeReg8(ADDR_LIS3DH, 0x22, 0x00) &&
                    writeReg8(ADDR_LIS3DH, 0x30, 0x00) &&
                    writeReg8(ADDR_LIS3DH, 0x20, 0x3F) &&
                    writeReg8(ADDR_LIS3DH, 0x21, 0x09) &&
                    writeReg8(ADDR_LIS3DH, 0x23, 0x80) &&
                    writeReg8(ADDR_LIS3DH, 0x24, 0x08) &&
                    writeReg8(ADDR_LIS3DH, 0x32, threshold) &&
                    writeReg8(ADDR_LIS3DH, 0x33, 0x01);
  if (!configured) return false;

  // Let the high-pass filter settle before an interrupt can reach GPIO2. A
  // startup transient otherwise looks like movement and wakes immediately.
  uint8_t ignored = 0;
  delay(400);                            // Collect fresh stationary samples.
  readReg8(ADDR_LIS3DH, 0x26, ignored);  // Establish HPF reference from them.
  delay(80);
  readReg8(ADDR_LIS3DH, 0x31, ignored);  // Clear a stale latched event.
  configured = writeReg8(ADDR_LIS3DH, 0x30, 0x2A) &&
               writeReg8(ADDR_LIS3DH, 0x22, 0x40);
  Serial.printf("LIS3DH wake: sensitivity=%u threshold=%u (%u mg) pin=%d\n",
                wakeSensitivity, threshold, threshold * 16U,
                digitalRead(PIN_ACC_INT));
  return configured;
}

bool configureLis3dhDeepSleepWake() {
  if (!lis3dhReady || !raiseToWake) return false;

  // Match the OMOTE Community Rev 5 standby setup, plus LPen=1 (bit 3 of
  // 0x20) for low-power mode: this is the state that can run unattended for
  // the longest (hours to days), so its own standby current matters most.
  // LPen only trades output resolution for current draw - the interrupt
  // generator's threshold/duration/AOI logic behind INT1 is unaffected, so
  // wake sensitivity should be unchanged, but re-check a few real pickups
  // after flashing given how costly a missed deep-sleep wake would be.
  // Its deliberately high threshold ignores table vibration while still
  // detecting a real pickup. INT1 is latched and active-low so GPIO2 can
  // share an EXT1 ANY_LOW wake mask with the active-low TCA8418 keypad
  // interrupt on GPIO8.
  uint8_t ignored = 0;
  uint8_t threshold = motionWakeInterruptThreshold();
  bool configured = readReg8(ADDR_LIS3DH, 0x31, ignored) &&
                    writeReg8(ADDR_LIS3DH, 0x22, 0x00) &&
                    writeReg8(ADDR_LIS3DH, 0x30, 0x00) &&
                    writeReg8(ADDR_LIS3DH, 0x20, 0x4F) &&
                    writeReg8(ADDR_LIS3DH, 0x21, 0x09) &&
                    writeReg8(ADDR_LIS3DH, 0x23, 0x80) &&
                    writeReg8(ADDR_LIS3DH, 0x24, 0x08) &&
                    writeReg8(ADDR_LIS3DH, 0x25, 0x02) &&
                    writeReg8(ADDR_LIS3DH, 0x32, threshold) &&
                    writeReg8(ADDR_LIS3DH, 0x33, 0x00);
  if (!configured) return false;

  // Gravity exceeds the configured movement threshold on at least one axis.
  // Establish a stationary high-pass reference before routing the interrupt;
  // otherwise INT1 remains asserted and prevents ESP32 deep-sleep entry.
  delay(400);
  readReg8(ADDR_LIS3DH, 0x26, ignored);
  delay(80);
  readReg8(ADDR_LIS3DH, 0x31, ignored);
  configured = writeReg8(ADDR_LIS3DH, 0x30, 0x2A) &&
               writeReg8(ADDR_LIS3DH, 0x22, 0x60);
  if (!configured) return false;
  delay(30);
  readReg8(ADDR_LIS3DH, 0x31, ignored);
  Serial.printf("LIS3DH deep wake: sensitivity=%u angle=%u deg threshold=%u (%u mg) pin=%d\n",
                wakeSensitivity, motionWakeAngleDegrees(), threshold,
                threshold * 16U, digitalRead(PIN_ACC_INT));
  return digitalRead(PIN_ACC_INT) == HIGH;
}

void initLIS3DH() {
  pinMode(PIN_ACC_INT, INPUT);
  uint8_t who = 0;
  lis3dhReady = readReg8(ADDR_LIS3DH, 0x0F, who) && who == 0x33;
  if (lis3dhReady) configureLis3dhAwake();
}

bool readLIS3DH(int16_t &x, int16_t &y, int16_t &z) {
  uint8_t data[6];
  if (!readBytes(ADDR_LIS3DH, 0x28 | 0x80, data, 6)) return false;
  x = ((int16_t)((uint16_t)data[1] << 8 | data[0])) >> 4;
  y = ((int16_t)((uint16_t)data[3] << 8 | data[2])) >> 4;
  z = ((int16_t)((uint16_t)data[5] << 8 | data[4])) >> 4;
  return true;
}

float movementAngleDegrees() {
  if (!lis3dhReady) return 0.0f;
  int16_t x, y, z;
  if (!readLIS3DH(x, y, z)) return 0.0f;
  float baseMagnitude = sqrtf((float)sleepBaseX * sleepBaseX +
                              (float)sleepBaseY * sleepBaseY +
                              (float)sleepBaseZ * sleepBaseZ);
  float currentMagnitude = sqrtf((float)x * x + (float)y * y + (float)z * z);
  if (baseMagnitude < 100.0f || currentMagnitude < 100.0f) return 0.0f;
  float cosine = ((float)sleepBaseX * x + (float)sleepBaseY * y +
                  (float)sleepBaseZ * z) / (baseMagnitude * currentMagnitude);
  cosine = constrain(cosine, -1.0f, 1.0f);
  return acosf(cosine) * 57.2957795f;
}
