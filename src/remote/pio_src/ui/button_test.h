#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern lv_obj_t *buttonTestPanel;
extern lv_obj_t *buttonTestLabel;
extern bool buttonTestActive;
extern int8_t buttonTestHeldIndex;
extern unsigned long buttonTestPulseUntilMs;
extern unsigned long nextButtonTestRepeatMs;
extern char buttonTestHeldName[24];

void serviceButtonTestFeedback(unsigned long now);
bool buttonTestModeActive();
void setButtonTestVisual(bool pulsing, const char *name = nullptr);
void beginButtonTest(int8_t index, const char *name);
void endButtonTest(int8_t index);
void serviceButtonTest(unsigned long now);
