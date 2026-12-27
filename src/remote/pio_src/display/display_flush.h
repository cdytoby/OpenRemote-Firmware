#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"

extern uint16_t *lcdFrameMirror;
extern volatile uint32_t debugDisplayFrameCount;
extern bool lcdFrameMirrorCapture;
extern bool displayColourLutActive;

bool ensureDisplayFlushBuffers(size_t pixelCount = LCD_W * 32);
void rebuildDisplayColourLut();
void lvFlush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *colour);
void lvMonitor(lv_disp_drv_t *disp, uint32_t time, uint32_t pixels);
void serviceFrameRateLog(unsigned long now);
