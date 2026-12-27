#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *splitDiagnosticLabel;
extern lv_obj_t *cpuRamDiagnosticLabel;
extern lv_obj_t *accelerometerDiagnosticLabel;
extern lv_obj_t *fpsDiagnosticLabel;

void resetSplitDiagnosticAnchor();
void registerSplitDiagnosticAnchor(lv_obj_t *obj);
void updateSplitDiagnostic();
void refreshDebugOverlayVisibility();
void serviceDebugOverlay(unsigned long now);
