#include "power/reset_reason.h"

#include <Arduino.h>
#include <esp_sleep.h>

// Neither esp_reset_reason() nor the wake cause were ever printed at boot,
// so a genuine crash (panic/watchdog/brownout) looked identical in the log
// to an intentional deep-sleep wake or a plain power cycle - there was no
// way to tell them apart after the fact without a WebConfig session already
// open (the only other place resetReason reaches, via the status JSON).
const char *resetReasonText(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_POWERON: return "power-on";
    case ESP_RST_EXT: return "external reset pin";
    case ESP_RST_SW: return "software (esp_restart)";
    case ESP_RST_PANIC: return "panic/exception";
    case ESP_RST_INT_WDT: return "interrupt watchdog";
    case ESP_RST_TASK_WDT: return "task watchdog";
    case ESP_RST_WDT: return "other watchdog";
    case ESP_RST_DEEPSLEEP: return "deep sleep wake";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO: return "SDIO";
    default: return "unknown";
  }
}

bool resetWasCrash(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_PANIC:
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
    case ESP_RST_BROWNOUT: return true;
    default: return false;
  }
}

const char *wakeCauseText(esp_sleep_wakeup_cause_t cause) {
  switch (cause) {
    case ESP_SLEEP_WAKEUP_EXT1: return "EXT1 (motion/keypad pin)";
    case ESP_SLEEP_WAKEUP_TIMER: return "TIMER (scheduled NTP sync)";
    case ESP_SLEEP_WAKEUP_UNDEFINED: return "UNDEFINED (not a deep-sleep wake - cold boot or reset)";
    default: return "other";
  }
}
