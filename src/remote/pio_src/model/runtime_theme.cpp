#include "model/runtime_theme.h"

#include <Arduino.h>

#include "settings/user_settings.h"

RuntimeThemeStyle runtimeThemes[MAX_RUNTIME_THEMES] = {};
uint8_t runtimeThemeCount = 0;
RuntimeThemeStyle *activeRuntimeThemeStyle = nullptr;

uint32_t parseThemeColour(const char *value, uint32_t fallback) {
  if (!value || value[0] != '#') return fallback;
  char *end = nullptr;
  uint32_t colour = strtoul(value + 1, &end, 16);
  return end && *end == '\0' ? colour : fallback;
}

uint8_t themeRowCountForSplit(int split) {
  static const uint16_t canonicalSplits[5] = {246, 195, 144, 93, 42};
  uint8_t bestRow = 1;
  int bestDistance = abs(split - (int)canonicalSplits[0]);
  for (uint8_t index = 1; index < 5; index++) {
    int distance = abs(split - (int)canonicalSplits[index]);
    if (distance < bestDistance) {
      bestDistance = distance;
      bestRow = index + 1;
    }
  }
  return bestRow;
}

void applyRuntimeThemeRowCalibration() {
  for (uint8_t index = 0; index < runtimeThemeCount; index++) {
    RuntimeThemeStyle &theme = runtimeThemes[index];
    if (theme.rowCount < 1 || theme.rowCount > 5) {
      theme.rowCount = themeRowCountForSplit(theme.split);
    }
    theme.split = debugRowPixels[theme.rowCount - 1];
  }
}

/*
  A widget is three columns wide and an activity fills a row, so neither can
  begin part-way along one - makeWidgetTile() and makeNestedActivityCard()
  both derive their row from slot/3 and would otherwise draw over whatever
  sits beside them. WebConfig 2.62 stores an aligned slot; this rounds up
  anything written by an older one so it draws correctly unsynced.
*/
uint8_t alignSlotToRow(uint8_t slot) {
  uint8_t offset = slot % 3;
  if (!offset) return slot;
  int aligned = (int)slot + (3 - offset);
  return (uint8_t)constrain(aligned, 0, 254);
}

RuntimeThemeStyle *findRuntimeThemeStyle(const char *path) {
  if (!path || !path[0]) return nullptr;
  for (uint8_t i = 0; i < runtimeThemeCount; i++) {
    if (strcmp(runtimeThemes[i].path, path) == 0) return &runtimeThemes[i];
  }
  return nullptr;
}
