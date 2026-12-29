#pragma once

#include <Arduino.h>
#include <esp_sleep.h>

// The remote restarted by itself, after a crash or a drop in voltage.
bool resetWasCrash(esp_reset_reason_t reason);
const char *resetReasonText(esp_reset_reason_t reason);
const char *wakeCauseText(esp_sleep_wakeup_cause_t cause);
