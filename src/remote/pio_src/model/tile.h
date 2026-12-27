#pragma once

#include <Arduino.h>

static const uint8_t MAX_ACTIVITY_TILES = 30;

struct Tile {
  // DEVICE: a toggle that hands the physical buttons to deviceIndex. It has no
  // command, so commandIndex stays 0xFF.
  enum Kind : uint8_t { COMMAND, ACTIVITY, MACRO, WIDGET, DEVICE } kind;
  uint8_t widgetKind;
  uint8_t widgetCustom;
  bool widgetSlim;
  bool widgetAutoHide;   // media-only widget that takes no rows while idle
  char label[28];
  char targetActivityId[48];
  char targetMacroId[48];
  char *iconPath;
  uint8_t deviceIndex;
  uint8_t commandIndex;
  uint8_t slot;
  uint8_t boxMode;
  bool showText;
  bool repeat;
};

static const uint8_t NO_DEVICE_BUTTON = 0xFF;
