#pragma once

#include <Arduino.h>
#include <lvgl.h>

void showDebugRebootConfirmation(bool hard);
void debugRebootButtonEvent(lv_event_t *e);
void renderDebugPage();
