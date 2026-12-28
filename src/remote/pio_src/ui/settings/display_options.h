#pragma once

#include <Arduino.h>
#include <lvgl.h>

uint8_t lcdPanelDropdownSelection();
void lcdPanelDropdownEvent(lv_event_t *e);
void displayModuleDropdownEvent(lv_event_t *e);
void displayDriverDropdownEvent(lv_event_t *e);
void lcdFreqDropdownEvent(lv_event_t *e);
void lcdBufferDropdownEvent(lv_event_t *e);
void lcdDriveStrengthDropdownEvent(lv_event_t *e);
void backlightPwmDropdownEvent(lv_event_t *e);
void menuStyleDropdownEvent(lv_event_t *e);
void pageSwipeStyleDropdownEvent(lv_event_t *e);
