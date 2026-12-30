#pragma once

#include <Arduino.h>

static const uint16_t BUTTON_REPEAT_DELAY_MIN_MS = 100;
static const uint16_t BUTTON_REPEAT_DELAY_MAX_MS = 1500;
static const uint8_t BUTTON_REPEAT_RATE_MIN_HZ = 1;
static const uint8_t BUTTON_REPEAT_RATE_MAX_HZ = 20;

// Settings > Display "Page swipe" (5.93): how a swipe moves between pages.
enum PageSwipeStyle : uint8_t {
  PAGE_SWIPE_GLIDE = 0,
  PAGE_SWIPE_NONE,
  PAGE_SWIPE_SNAP,
  PAGE_SWIPE_STACK,
  PAGE_SWIPE_FADE,
  PAGE_SWIPE_STYLE_COUNT
};

// Settings > Display "Swipe time" (5.95): duration of Snap, Stack and Fade.
static const uint16_t PAGE_SWIPE_MS_MIN = 50;
static const uint16_t PAGE_SWIPE_MS_MAX = 800;
static const uint16_t PAGE_SWIPE_MS_DEFAULT = 350;

// Minimum and maximum touch time (screen) and press time (physical buttons) in
// WebConfig: shorter and longer presses are ignored. A minimum of 0 accepts
// every press, a maximum of 0 sets no limit.
static const uint16_t PRESS_MIN_MS_LIMIT = 500;
static const uint16_t PRESS_MAX_MS_LIMIT = 2000;
static const uint16_t PRESS_WINDOW_MS = 200;   // the maximum is at least this much longer
static const uint16_t TOUCH_MAX_HOLD_MS_DEFAULT = 420;

// Replaces the old slideToUnlock lock-screen concept: Motion (default) keeps
// today's behaviour (motion lights the LCD directly); Button leaves the LCD
// dark on a motion-only wake - the MCU still comes back out of light sleep
// (network/keypad polling resume normally) so a physical button press has
// its usual zero-latency response, but only that button press (never
// motion alone) turns the backlight on. See enterLowPowerWait()'s
// awaitingButtonWake handling. Deep-sleep wake is unaffected by this
// setting for now - motion still lights the LCD there regardless of mode.
static const uint8_t WAKE_MODE_MOTION = 0;
static const uint8_t WAKE_MODE_BUTTON = 1;

extern uint8_t menuStyle;
extern uint8_t pageSwipeStyle;
extern uint16_t pageSwipeMs;
extern uint16_t touchMinHoldMs;
extern uint16_t touchMaxHoldMs;
extern uint16_t buttonMinPressMs;
extern uint16_t buttonMaxPressMs;
// Brings a pair of times into range, wherever it came from.
void setPressTimes(uint16_t &minimum, uint16_t &maximum, int newMinimum, int newMaximum);
extern uint8_t buttonIconSize;
extern uint8_t buttonTextSize;
extern uint8_t activityIconSize;
extern uint8_t activityTextSize;
extern bool buttonBoxesEnabled;
extern bool activityBoxesEnabled;
extern bool wifiOn;
extern bool keepWifiConnected;
extern bool bluetoothOn;
extern bool clockEnabled;
extern bool clockUseInternetTime;
extern bool clock24Hour;
extern uint8_t wakeMode;
extern bool raiseToWake;
extern bool irRepeatEnabled;
extern bool chromecastRepeatEnabled;
extern uint16_t physicalRepeatDelayMs;
extern uint8_t physicalRepeatRateHz;
// How long to try to send a command to Home Assistant, MQTT or Homebridge.
static const uint8_t NETWORK_TIMEOUT_MIN_SECONDS = 3;
static const uint8_t NETWORK_TIMEOUT_MAX_SECONDS = 30;
extern uint8_t networkTimeoutSeconds;
extern uint8_t buttonBacklightBrightness;
extern bool faceDownSleepEnabled;
extern bool debugMenuVisible;
extern bool debugSplitEnabled;
extern bool debugTouchEnabled;
extern bool debugCpuRamEnabled;
extern bool debugAccelerometerEnabled;
extern bool debugFpsEnabled;
extern bool microphoneTestAudioEnabled;
extern uint16_t debugRowPixels[5];
extern uint8_t brightness;
extern uint8_t timeoutSeconds;
extern uint8_t deepSleepMinutes;
extern uint8_t wakeSensitivity;
extern uint16_t displayGamma;
extern uint16_t displaySaturation;
extern bool displayRgb666;
extern bool displayInverted;
extern uint64_t manualClockEpoch;
extern int16_t clockUtcOffsetMinutes;
extern String clockCityName;
extern String remoteName;
extern bool bluetoothSleepEnabled;
