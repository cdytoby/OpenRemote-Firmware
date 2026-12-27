#include "input/physical_buttons.h"

#include <Arduino.h>

const char *PHYSICAL_BUTTON_NAMES[PHYSICAL_BUTTON_COUNT] = {
  "Stop", "Rewind", "Play", "Forward", "Menu", "Info",
  "D-pad Up", "D-pad Down", "D-pad Left", "D-pad Right", "OK",
  "Back", "Return", "Volume Up", "Volume Down", "Mute",
  "Channel Up", "Channel Down", "Record", "Red", "Green", "Yellow", "Blue", "Power"
};
static const uint8_t PHYSICAL_SWITCH_NUMBERS[PHYSICAL_BUTTON_COUNT] = {
  25, 24, 22, 16, 23, 6, 19, 10, 20, 7, 9, 18, 1, 8, 3, 4, 2, 12, 5, 13, 15, 14, 11, 17
};

int8_t physicalButtonIndex(const char *name) {
  if (!name) return -1;
  for (uint8_t i = 0; i < PHYSICAL_BUTTON_COUNT; i++) {
    if (strcmp(name, PHYSICAL_BUTTON_NAMES[i]) == 0) return i;
  }
  return -1;
}

int8_t physicalButtonIndexForSwitch(uint8_t switchNumber) {
  for (uint8_t i = 0; i < PHYSICAL_BUTTON_COUNT; i++) {
    if (PHYSICAL_SWITCH_NUMBERS[i] == switchNumber) return i;
  }
  return -1;
}
