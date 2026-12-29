#pragma once

#include <Arduino.h>

struct PhysicalBinding {
  uint8_t deviceIndex;
  uint8_t commandIndex;
  bool repeat;
  // One of these can be set instead of a command.
  uint8_t macroIndex;   // 0xFF: none
  bool leavesActivity;  // leaveActivity()

  bool assigned() const { return commandIndex != 0xFF || macroIndex != 0xFF || leavesActivity; }
};
