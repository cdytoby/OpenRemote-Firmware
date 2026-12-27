#pragma once

#include <Arduino.h>

static const uint8_t MAX_RUNTIME_THEMES = 24;

struct RuntimeThemeStyle {
  char path[72];
  uint32_t glassColour;
  uint16_t split;
  uint8_t rowCount;
  uint8_t glassOpacity;
  bool glassEnabled;
};

extern RuntimeThemeStyle runtimeThemes[MAX_RUNTIME_THEMES];
extern uint8_t runtimeThemeCount;
extern RuntimeThemeStyle *activeRuntimeThemeStyle;

uint32_t parseThemeColour(const char *value, uint32_t fallback);
uint8_t themeRowCountForSplit(int split);
void applyRuntimeThemeRowCalibration();
uint8_t alignSlotToRow(uint8_t slot);
RuntimeThemeStyle *findRuntimeThemeStyle(const char *path);
