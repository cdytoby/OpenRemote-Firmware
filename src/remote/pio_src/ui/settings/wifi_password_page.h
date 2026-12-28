#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *wifiPasswordArea;
extern String wifiPasswordDraft;
extern bool wifiPasswordVisible;

void renderWifiPasswordPage();
