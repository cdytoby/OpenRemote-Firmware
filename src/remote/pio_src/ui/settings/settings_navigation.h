#pragma once

#include <Arduino.h>
#include <lvgl.h>

enum SettingsView {
  SETTINGS_HOME,
  SETTINGS_WIFI,
  SETTINGS_WIFI_PASSWORD,
  SETTINGS_WIFI_QR,
  SETTINGS_BLUETOOTH,
  SETTINGS_CLOCK,
  SETTINGS_CLOCK_CITY,
  SETTINGS_DISPLAY,
  SETTINGS_BUTTONS,
  SETTINGS_DEBUG,
  SETTINGS_BATTERY,
  SETTINGS_BACKUP,
  SETTINGS_ABOUT,
  SETTINGS_UNLOCK
};

extern SettingsView settingsView;

void openSettingsView(SettingsView view);
void backToSettings(lv_event_t *e);
void renderSettingsBackButton();
void renderSettingsPage();
