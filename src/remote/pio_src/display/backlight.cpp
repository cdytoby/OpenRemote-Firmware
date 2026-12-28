#include "display/backlight.h"

#include <Arduino.h>

#include "hardware/pins.h"
#include "settings/user_settings.h"

static const uint8_t LCD_BACKLIGHT_PWM_CHANNEL = 0;
static const uint8_t BUTTON_BACKLIGHT_PWM_CHANNEL = 1;

// Keep the lowest slider position above the Rev 5 backlight driver's visible
// threshold. The remaining duty range follows a perceptual curve.
static const uint32_t BACKLIGHT_MIN_VISIBLE_DUTY = 8;
static const uint16_t BACKLIGHT_FADE_MS = 500;
static const uint8_t BACKLIGHT_FADE_STEPS = 25;

// LCD backlight PWM frequency in Hz (see BACKLIGHT_PWM_HZ above for why this
// is a phantom-touch suspect). Applies live via ledcChangeFrequency() - no
// reboot needed, so it can be A/B tested against the touch overlay directly.
// Only switches at brightness < 100%; at exactly 100% the duty is 0, which
// holds the pin at a static level and stops switching entirely.
uint32_t backlightPwmHz = BACKLIGHT_PWM_HZ;

// 640 Hz matches the official OMOTE firmware; 25 kHz is this project's prior
// behaviour. The two middle steps let a bad frequency be bracketed rather
// than only toggled between the extremes.
const uint32_t BACKLIGHT_PWM_OPTIONS[] = {640UL, 1000UL, 5000UL, 25000UL};

bool backlightPwmFrequencyValid(uint32_t hz) {
  for (uint8_t i = 0; i < BACKLIGHT_PWM_OPTION_COUNT; i++) {
    if (BACKLIGHT_PWM_OPTIONS[i] == hz) return true;
  }
  return false;
}

static bool sleepBacklightPwmSuspended = false;
bool backlightPwmReady = false;
bool buttonBacklightPwmReady = false;

static uint32_t currentButtonBacklightDuty() {
  if (!buttonBacklightBrightness) return 0;
  if (buttonBacklightBrightness >= 100) return BACKLIGHT_PWM_MAX;
  float level = buttonBacklightBrightness / 100.0f;
  return (uint32_t)roundf(powf(level, 2.2f) * BACKLIGHT_PWM_MAX);
}

void buttonBacklight(bool on) {
  uint32_t duty = on ? currentButtonBacklightDuty() : 0;
  if (buttonBacklightPwmReady) {
    ledcWrite(PIN_BUTTON_BL, duty);
  } else {
    digitalWrite(PIN_BUTTON_BL, duty ? HIGH : LOW);
  }
}

static uint32_t currentLcdOnDuty() {
  // The Rev 5 P-channel MOSFET and LED chain become visually bright at very
  // low electrical duty. A steep curve keeps useful adjustment available
  // through the middle and top of the slider. Zero is dim, never off.
  float level = constrain(brightness, (uint8_t)0, (uint8_t)100) / 100.0f;
  if (brightness >= 100) return BACKLIGHT_PWM_MAX;
  const uint32_t usableDuty = BACKLIGHT_PWM_MAX - BACKLIGHT_MIN_VISIBLE_DUTY;
  return BACKLIGHT_MIN_VISIBLE_DUTY +
         (uint32_t)roundf(powf(level, 5.0f) * usableDuty);
}

void applyBrightness() {
  if (backlightPwmReady) {
    ledcWrite(PIN_LCD_BL, BACKLIGHT_PWM_MAX - currentLcdOnDuty());
  } else {
    // A missing PWM peripheral must fail visibly on, including at slider zero.
    digitalWrite(PIN_LCD_BL, LOW);
  }
}

void initBacklightPwm() {
  backlightPwmReady = ledcAttachChannel(PIN_LCD_BL, backlightPwmHz, BACKLIGHT_PWM_BITS,
                                        LCD_BACKLIGHT_PWM_CHANNEL);
  buttonBacklightPwmReady = ledcAttachChannel(PIN_BUTTON_BL, backlightPwmHz, BACKLIGHT_PWM_BITS,
                                              BUTTON_BACKLIGHT_PWM_CHANNEL);
  // setup() reveals both backlights only after LVGL has flushed its first
  // complete frame. This also keeps scheduled background NTP wakes invisible.
  if (backlightPwmReady) ledcWrite(PIN_LCD_BL, BACKLIGHT_PWM_MAX);
  else digitalWrite(PIN_LCD_BL, HIGH);
  buttonBacklight(false);
  Serial.printf("Backlight PWM: %s at %lu Hz\n",
                backlightPwmReady ? "ready" : "failed", (unsigned long)backlightPwmHz);
  Serial.printf("Button LED PWM: %s\n", buttonBacklightPwmReady ? "ready" : "failed");
}

// Retunes the already-attached LCD backlight timer in place, so a new
// frequency takes effect immediately without a reboot or a visible backlight
// glitch. Brightness is re-applied afterwards because changing the timer
// frequency does not carry the duty across on its own.
void applyBacklightPwmFrequency() {
  if (!backlightPwmReady) return;
  ledcChangeFrequency(PIN_LCD_BL, backlightPwmHz, BACKLIGHT_PWM_BITS);
  applyBrightness();
  Serial.printf("Backlight PWM: retuned to %lu Hz\n", (unsigned long)backlightPwmHz);
}

void suspendBacklightPwmForSleep() {
  if (sleepBacklightPwmSuspended) return;
  if (backlightPwmReady) {
    ledcWrite(PIN_LCD_BL, BACKLIGHT_PWM_MAX);
    ledcDetach(PIN_LCD_BL);
  }
  if (buttonBacklightPwmReady) {
    ledcWrite(PIN_BUTTON_BL, 0);
    ledcDetach(PIN_BUTTON_BL);
  }
  backlightPwmReady = false;
  buttonBacklightPwmReady = false;
  pinMode(PIN_LCD_BL, OUTPUT);
  digitalWrite(PIN_LCD_BL, HIGH);
  pinMode(PIN_BUTTON_BL, OUTPUT);
  digitalWrite(PIN_BUTTON_BL, LOW);
  sleepBacklightPwmSuspended = true;
}

void restoreBacklightPwmAfterSleep() {
  if (!sleepBacklightPwmSuspended) return;
  backlightPwmReady = ledcAttachChannel(
    PIN_LCD_BL, backlightPwmHz, BACKLIGHT_PWM_BITS,
    LCD_BACKLIGHT_PWM_CHANNEL);
  buttonBacklightPwmReady = ledcAttachChannel(
    PIN_BUTTON_BL, backlightPwmHz, BACKLIGHT_PWM_BITS,
    BUTTON_BACKLIGHT_PWM_CHANNEL);
  if (backlightPwmReady) ledcWrite(PIN_LCD_BL, BACKLIGHT_PWM_MAX);
  else {
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, HIGH);
  }
  buttonBacklight(false);
  sleepBacklightPwmSuspended = false;
}

void fadeBacklightsToOff() {
  const uint32_t lcdStartDuty = currentLcdOnDuty();
  const uint16_t stepDelay = BACKLIGHT_FADE_MS / BACKLIGHT_FADE_STEPS;

  for (uint8_t step = 0; step <= BACKLIGHT_FADE_STEPS; step++) {
    uint8_t remaining = BACKLIGHT_FADE_STEPS - step;
    uint32_t lcdDuty = (lcdStartDuty * remaining) / BACKLIGHT_FADE_STEPS;
    uint32_t buttonDuty = (currentButtonBacklightDuty() * remaining) / BACKLIGHT_FADE_STEPS;

    if (backlightPwmReady) {
      ledcWrite(PIN_LCD_BL, BACKLIGHT_PWM_MAX - lcdDuty);
    } else if (step == BACKLIGHT_FADE_STEPS) {
      digitalWrite(PIN_LCD_BL, HIGH);
    }

    if (buttonBacklightPwmReady) {
      ledcWrite(PIN_BUTTON_BL, buttonDuty);
    } else if (step == BACKLIGHT_FADE_STEPS) {
      digitalWrite(PIN_BUTTON_BL, LOW);
    }

    if (step < BACKLIGHT_FADE_STEPS) delay(stepDelay);
  }
}

void lcdBacklight(bool on) {
  if (!on) {
    buttonBacklight(false);
    if (backlightPwmReady) ledcWrite(PIN_LCD_BL, BACKLIGHT_PWM_MAX);
    else digitalWrite(PIN_LCD_BL, HIGH);
    return;
  }
  buttonBacklight(true);
  applyBrightness();
}
