#pragma once

#include <Arduino.h>

// Default only. The live value is backlightPwmHz below, selectable from
// Debug > Backlight PWM. The backlight LEDs sit behind the touch sensor on
// the shared LCD rail, so this frequency's odd harmonics can land inside the
// FT5x06's ~100-200 kHz sensing band: 25 kHz puts its 5th/7th harmonic
// (125/175 kHz) right in it, while the official OMOTE firmware runs 640 Hz,
// whose harmonics are too far down to matter. Suspected phantom-touch source.
static const uint32_t BACKLIGHT_PWM_HZ = 25000;
static const uint8_t BACKLIGHT_PWM_BITS = 10;
static const uint32_t BACKLIGHT_PWM_MAX = (1UL << BACKLIGHT_PWM_BITS) - 1UL;

static const uint8_t BACKLIGHT_PWM_OPTION_COUNT = 4;

extern uint32_t backlightPwmHz;
extern const uint32_t BACKLIGHT_PWM_OPTIONS[];
extern bool backlightPwmReady;
extern bool buttonBacklightPwmReady;

bool backlightPwmFrequencyValid(uint32_t hz);
void buttonBacklight(bool on);
void applyBrightness();
void initBacklightPwm();
void applyBacklightPwmFrequency();
void suspendBacklightPwmForSleep();
void restoreBacklightPwmAfterSleep();
void fadeBacklightsToOff();
void lcdBacklight(bool on);
