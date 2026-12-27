#pragma once

#include <Arduino.h>

extern int8_t pendingSettingsSlideDirection;

void pageTranslateAnimation(void *target, int32_t value);
void pageOpacityAnimation(void *target, int32_t value);
void beginSettingsSlideTransition(int8_t direction);
void finishSettingsSlideTransition(int8_t direction);
