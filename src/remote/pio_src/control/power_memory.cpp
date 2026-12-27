#include "control/power_memory.h"

#include <Arduino.h>

#include "model/device.h"
#include "web/web_control_requests.h"

PowerMemoryEntry powerMemory[MAX_RUNTIME_DEVICES] = {};
uint8_t powerMemoryCount = 0;

static int8_t powerMemoryIndex(const char *deviceId) {
  if (!deviceId || !deviceId[0]) return -1;
  for (uint8_t i = 0; i < powerMemoryCount; i++) {
    if (strcmp(powerMemory[i].deviceId, deviceId) == 0) return (int8_t)i;
  }
  return -1;
}

bool rememberedDeviceOn(const Device &device) {
  int8_t index = powerMemoryIndex(device.id);
  return index >= 0 && powerMemory[index].on;
}

// Called from loop() and, for a correction made in WebConfig, from the web
// server's task. False if there is no room for another device.
bool rememberDevicePower(Device &device, bool on) {
  portENTER_CRITICAL(&webControlMux);
  int8_t index = powerMemoryIndex(device.id);
  if (index < 0 && powerMemoryCount < MAX_RUNTIME_DEVICES) {
    index = (int8_t)powerMemoryCount;
    strlcpy(powerMemory[index].deviceId, device.id,
            sizeof(powerMemory[index].deviceId));
    powerMemoryCount++;
  }
  if (index >= 0) powerMemory[index].on = on;
  portEXIT_CRITICAL(&webControlMux);
  if (index < 0) return false;
  Serial.printf("Power memory: %s is %s\n", device.name, on ? "on" : "off");
  return true;
}

bool anyRememberedDeviceOn() {
  for (uint8_t i = 0; i < powerMemoryCount; i++) {
    if (powerMemory[i].on) return true;
  }
  return false;
}
