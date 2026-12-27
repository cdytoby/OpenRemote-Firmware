#pragma once

#include <Arduino.h>

// Uploading an .ir file reloads the configuration on the web server's task, while
// the main loop may be saving. Without this, a reader could meet the moment in
// which a file is being replaced and take the version before for the current one.
struct ConfigFileLock {
  static SemaphoreHandle_t mutex() {
    static SemaphoreHandle_t handle = xSemaphoreCreateMutex();
    return handle;
  }
  ConfigFileLock() { xSemaphoreTake(mutex(), portMAX_DELAY); }
  ~ConfigFileLock() { xSemaphoreGive(mutex()); }
};
