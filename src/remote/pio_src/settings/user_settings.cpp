#include "settings/user_settings.h"

#include <Arduino.h>

// 0 = "OpenRemote" (this project's existing bordered-row list style), 1 =
// "OMOTE" (dark rounded cards grouped under section headers, with chevron
// navigation rows, matching the reference photos). Purely a rendering
// choice - every render*Page() function reads this live, so unlike the
// display/touch driver options this applies immediately, no reboot needed.
uint8_t menuStyle = 0;
uint8_t pageSwipeStyle = PAGE_SWIPE_GLIDE;
uint16_t pageSwipeMs = PAGE_SWIPE_MS_DEFAULT;
uint16_t touchMinHoldMs = 0;
uint16_t touchMaxHoldMs = TOUCH_MAX_HOLD_MS_DEFAULT;
uint16_t buttonMinPressMs = 0;
uint16_t buttonMaxPressMs = 0;

uint8_t buttonIconSize = 52;
uint8_t buttonTextSize = 16;
uint8_t activityIconSize = 52;
uint8_t activityTextSize = 20;
bool buttonBoxesEnabled = true;
bool activityBoxesEnabled = true;

bool wifiOn = true;

// Settings > Wi-Fi "Stay connected". See serviceKeepWifiConnected().
bool keepWifiConnected = false;
bool bluetoothOn = true;
bool clockEnabled = true;
bool clockUseInternetTime = true;
bool clock24Hour = false;
uint8_t wakeMode = WAKE_MODE_MOTION;
bool raiseToWake = true;
bool irRepeatEnabled = true;
bool chromecastRepeatEnabled = true;
uint16_t physicalRepeatDelayMs = 400;
uint8_t physicalRepeatRateHz = 9;
uint8_t networkTimeoutSeconds = 10;
uint8_t buttonBacklightBrightness = 100;
bool faceDownSleepEnabled = true;

// Settings > Debug is hidden unless this is on, and the only thing that turns
// it on is the "Debug Menu" switch under SD Card on Settings > About. It is a
// page of hardware bring-up controls that can leave a remote with an unreadable
// screen, so it is not something to arrive at by browsing. The panel options an
// ordinary user might legitimately need are on Settings > Display as "LCD
// Panel", which applies a whole known-good preset rather than six controls that
// have to agree with each other.
bool debugMenuVisible = false;
bool debugSplitEnabled = true;
bool debugTouchEnabled = false;
bool debugCpuRamEnabled = false;
bool debugAccelerometerEnabled = false;
bool debugFpsEnabled = false;
bool microphoneTestAudioEnabled = false;
uint16_t debugRowPixels[5] = {246, 195, 144, 93, 42};
uint8_t brightness = 72;  // User-facing percentage: 0 to 100.
uint8_t timeoutSeconds = 25;
uint8_t deepSleepMinutes = 10;
uint8_t wakeSensitivity = 58;
uint16_t displayGamma = 100;
uint16_t displaySaturation = 100;
bool displayRgb666 = false;
bool displayInverted = false;
uint64_t manualClockEpoch = 0;
int16_t clockUtcOffsetMinutes = 600;
String clockCityName = "Canberra";
String remoteName = "OpenRemote";

// Settings > Debug "Bluetooth Sleep". Off (default) keeps the idle
// connection profile from requestBluetoothConnectionProfile()/2.95 - the
// link stays connected the whole time, just quieter. On brings back the
// 2.93 behaviour that was reverted in 2.94: release the BLE session after
// the screen has been idle for the Deep Sleep interval so the remote can
// reach real light/deep sleep, at the cost of a disconnect that pauses
// Chromecast playback and a ~3s cold boot to reconnect on wake. Exposed as
// an explicit opt-in rather than the default because that trade-off was
// judged unacceptable as a default in 2.94 - some users may still want it.
bool bluetoothSleepEnabled = false;

void setPressTimes(uint16_t &minimum, uint16_t &maximum, int newMinimum, int newMaximum) {
  minimum = constrain(newMinimum, 0, (int)PRESS_MIN_MS_LIMIT);
  maximum = newMaximum <= 0 ? 0
    : constrain(newMaximum, (int)minimum + (int)PRESS_WINDOW_MS, (int)PRESS_MAX_MS_LIMIT);
}
