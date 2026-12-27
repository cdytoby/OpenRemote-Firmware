#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *clockLabel;
extern lv_obj_t *statusWifiIcon;
extern lv_obj_t *statusBluetoothIcon;
extern lv_obj_t *batteryFill;
extern lv_obj_t *statusPill;
extern lv_obj_t *statusBattery;
extern lv_obj_t *statusBatteryTerminal;

int statusPillExtraWidth();
void refreshStatusPill();
void ensureStatusPill();
void repositionStatusPill();
