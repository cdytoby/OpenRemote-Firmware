#pragma once

#include <Arduino.h>
#include <lvgl.h>

void renderWifiPage();
void connectSelectedWifi(const String &password, bool saveCredential);
void useSavedWifiEvent(lv_event_t *e);
void forgetSavedWifiEvent(lv_event_t *e);
