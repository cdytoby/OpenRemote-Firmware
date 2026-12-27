#include "power/restart_request.h"

#include <Arduino.h>
#include <esp_rom_sys.h>

#include "backup/backup_job.h"
#include "display/display_drivers.h"
#include "model/runtime_config.h"
#include "settings/settings_scheduler.h"

volatile bool restartPending = false;
volatile bool hardRestartPending = false;

void serviceRestartRequests(unsigned long now) {
  if (restartPending) {
    flushSettingsToCard();
    delay(600);
    ESP.restart();
  }
  if (restoreNeedsRestart && !pendingRuntimeReload) {
    // Not at once: Studio still asks for the result, and WebConfig loads the
    // restored configuration.
    static unsigned long restoreRestartAtMs = 0;
    if (!restoreRestartAtMs) restoreRestartAtMs = now + 10000UL;
    else if ((int32_t)(now - restoreRestartAtMs) >= 0) hardRestartPending = true;
  }
  if (hardRestartPending) {
    flushSettingsToCard();
    if (activeDisplayDriver == 0) tft.waitDMA();
    delay(100);
    esp_rom_software_reset_system();
    while (true) delay(1000);
  }
}
