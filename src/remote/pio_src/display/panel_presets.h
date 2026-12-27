#pragma once

#include <Arduino.h>

/*
  A complete display configuration, as one row.

  Three separate features now set every display option at once - the LCD Panel
  dropdown on Settings > Display, the Red+Blue rescue combo, and the values a
  freshly programmed ESP32 comes up with. Writing those out three times is how
  they drift: someone fixes a panel's clock in one place and the rescue path
  keeps handing back the old one. They all read this table instead.

  driver is displayDriverChoice: 0 = LovyanGFX (DMA), 1 = Arduino_GFX
  (synchronous). module is displayModuleChoice (DISPLAY_MODULE_*). driveStrength
  is lcdDriveStrength, where 2 is the pad default shown in the UI as "Default".
*/
struct DisplayPanelPreset {
  const char *name;
  uint8_t module;
  bool invert;
  uint8_t driver;
  uint32_t busHz;
  uint8_t bufferMode;
  uint8_t driveStrength;
};

static const uint8_t LCD_PANEL_ADAFRUIT = 0;
static const uint8_t LCD_PANEL_PRESET_COUNT = 3;

extern const DisplayPanelPreset LCD_PANEL_PRESETS[LCD_PANEL_PRESET_COUNT];
extern const DisplayPanelPreset DISPLAY_FACTORY_DEFAULT;

void applyDisplayPanelPreset(const DisplayPanelPreset &preset);
void serviceDisplayRescueCombo(unsigned long now);
int8_t currentLcdPanelPresetIndex();
