#include "display/panel_presets.h"

#include <Arduino.h>
#include <esp_rom_sys.h>

#include "display/display_drivers.h"
#include "display/lcd_panel.h"
#include "input/keypad.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"

static const uint8_t LCD_PANEL_BUYDISPLAY_ILI9341 = 1;
static const uint8_t LCD_PANEL_BUYDISPLAY_ST7789V = 2;

const DisplayPanelPreset LCD_PANEL_PRESETS[LCD_PANEL_PRESET_COUNT] = {
  {"Adafruit",           DISPLAY_MODULE_ADAFRUIT,   false, 1, 20000000UL, 1, 2},
  {"BuyDisplay-ILI9341", DISPLAY_MODULE_BUYDISPLAY, true,  0, 20000000UL, 1, 2},
  {"BuyDisplay-ST7789V", DISPLAY_MODULE_ST7789,     false, 0, 20000000UL, 1, 2},
};

/*
  What a freshly programmed ESP32 comes up with.

  Deliberately NOT the same as LCD_PANEL_PRESETS[LCD_PANEL_ADAFRUIT], and the
  difference is the LCD driver: a new board defaults to LovyanGFX, while the
  Red+Blue rescue combo restores Arduino_GFX. That is not an oversight. The
  rescue combo exists for a remote whose screen is unreadable, so it hands back
  the synchronous driver that works on every panel this firmware supports, at
  the cost of speed. A new board has no such problem and should start on the
  faster DMA driver. Keep them separate.
*/
const DisplayPanelPreset DISPLAY_FACTORY_DEFAULT = {
  "Factory default", DISPLAY_MODULE_ADAFRUIT, false, 0, 20000000UL, 1, 2
};

static unsigned long displayRescueComboStartedMs = 0;
static const uint32_t DISPLAY_RESCUE_HOLD_MS = 7000UL;

/*
  Writes a whole panel configuration to both places it has to live.

  Saved to the card as well as to internal flash: the card decides at the next
  start, so a value that is only in internal flash would be undone by the very
  restart that is meant to apply it.
*/
void applyDisplayPanelPreset(const DisplayPanelPreset &preset) {
  displayModuleChoice = preset.module;
  displayInverted = preset.invert;
  displayDriverChoice = preset.driver;
  lcdFreqHz = preset.busHz;
  lcdBufferMode = preset.bufferMode;
  lcdDriveStrength = preset.driveStrength;
  saveSettings();
  flushSettingsToCard();   // the caller restarts the remote right after this
  Serial.printf("Display preset applied: %s - module %u, invert %s, driver %s, "
                "%luMHz, %s buffered, pressure %u\n",
                preset.name, (unsigned)preset.module,
                preset.invert ? "on" : "off",
                preset.driver == 0 ? "LovyanGFX" : "Arduino_GFX",
                (unsigned long)(preset.busHz / 1000000UL),
                preset.bufferMode ? "double" : "single",
                (unsigned)preset.driveStrength);
}

/*
  Red + Blue held for seven seconds: restore the Adafruit configuration and
  reboot, with no confirmation of any kind.

  No prompt is the whole point. This exists for a remote whose screen is
  unreadable - the wrong panel driver, an inverted mono mess, a bus clock the
  fitted panel cannot take - and a confirmation dialog on a screen you cannot
  read is not a safety feature, it is the thing standing between the user and
  the fix. Seven seconds of two specific keys is the confirmation.

  Deliberately restores Arduino_GFX rather than the LovyanGFX factory default:
  see DISPLAY_FACTORY_DEFAULT's comment. This path optimises for "works on
  anything", not for speed.
*/
void serviceDisplayRescueCombo(unsigned long now) {
  if (!physicalRedHeld || !physicalBlueHeld) {
    displayRescueComboStartedMs = 0;
    return;
  }
  if (!displayRescueComboStartedMs) {
    displayRescueComboStartedMs = now;
    return;
  }
  if ((uint32_t)(now - displayRescueComboStartedMs) < DISPLAY_RESCUE_HOLD_MS) return;
  displayRescueComboStartedMs = 0;
  Serial.println("Display rescue: Red+Blue held for seven seconds - restoring the "
                 "Adafruit panel configuration and rebooting");
  // The running driver, not the one the preset selects. Whether a DMA
  // transfer has to be waited out depends on the driver that is running now,
  // not the one that will run after the reboot, and calling tft.waitDMA() on
  // the strength of the new value would be asking the wrong driver.
  bool lovyanRunning = activeDisplayDriver == 0;
  applyDisplayPanelPreset(LCD_PANEL_PRESETS[LCD_PANEL_ADAFRUIT]);
  Serial.flush();
  if (lovyanRunning) tft.waitDMA();
  delay(100);
  // The full digital reset, as the Display Module dropdown already uses: the
  // panel is initialised once in setup() and a soft restart is not guaranteed
  // to leave the bus in a state the other driver can re-init cleanly.
  esp_rom_software_reset_system();
  while (true) delay(1000);
}

// Which preset, if any, the current settings correspond to. -1 when the six
// values do not form one of the three known-good combinations, which is
// entirely possible - Settings > Debug can still set each of them individually.
int8_t currentLcdPanelPresetIndex() {
  for (uint8_t i = 0; i < LCD_PANEL_PRESET_COUNT; i++) {
    const DisplayPanelPreset &p = LCD_PANEL_PRESETS[i];
    if (p.module == displayModuleChoice && p.invert == displayInverted &&
        p.driver == displayDriverChoice && p.busHz == lcdFreqHz &&
        p.bufferMode == lcdBufferMode && p.driveStrength == lcdDriveStrength) {
      return (int8_t)i;
    }
  }
  return -1;
}
