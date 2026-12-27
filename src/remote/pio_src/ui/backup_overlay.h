#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *backupOverlay;

void stepBackupOverlayMark();
void showBackupOverlay(bool restoring, const char *note);
void hideBackupOverlay();
