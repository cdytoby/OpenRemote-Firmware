#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern char lcdBackupStatus[88];
extern lv_obj_t *lcdBackupStatusLabel;
extern lv_obj_t *lcdBackupAnimBar;
extern lv_obj_t *lcdBackupTrack;
extern float lcdBackupFraction;
extern char lcdBackupPhase[24];

void beginLcdBackupPhase(const char *phase, uint16_t total, float low, float high);
void setLcdBackupPhaseFraction(const char *phase, float within, float low, float high);
void advanceLcdBackupProgress();
void setLcdBackupStatus(const String &message);
lv_obj_t *makeLcdProgressTrack(lv_obj_t *parent, int x, int y, int w, int h,
                               lv_color_t colour, lv_opa_t opa);
lv_obj_t *makeLcdProgressFill(lv_obj_t *parent, int x, int y, int h);
lv_obj_t *makeLcdBackupTrack(lv_obj_t *parent, int y);
lv_obj_t *makeLcdBackupAnimBar(lv_obj_t *parent, int y);
