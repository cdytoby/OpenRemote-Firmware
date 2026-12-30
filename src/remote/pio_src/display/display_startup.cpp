#include "display/display_startup.h"

#include <Arduino.h>
#include <esp_rom_sys.h>

#include "display/display_drivers.h"
#include "display/lcd_panel.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"

DisplayConfiguration currentDisplayConfiguration() {
  return {displayDriverChoice, displayModuleChoice, lcdFreqHz, lcdBufferMode, lcdDriveStrength};
}

/*
  Holding Red + Blue rescues an unreadable screen, but only once loop() runs. If
  the Arduino_GFX DMA driver crashed or hung the remote before that, no button
  could undo the choice. So its starts are counted until one succeeds, and after
  two that did not, the remote starts with the driver without DMA.
*/
static const char *const UNFINISHED_STARTS_KEY = "dispStarts";
static const uint8_t MAX_UNFINISHED_STARTS = 2;
static bool displayDriverFellBack = false;

static void saveUnfinishedStarts(uint8_t count) {
  preferences.begin(PREFERENCES_NAMESPACE, false);
  preferences.putUChar(UNFINISHED_STARTS_KEY, count);
  preferences.end();
}

// Chooses the driver to start with.
void beginDisplayStart() {
  if (displayDriverChoice == DISPLAY_DRIVER_ARDUINO_DMA) {
    preferences.begin(PREFERENCES_NAMESPACE, true);
    uint8_t unfinished = preferences.getUChar(UNFINISHED_STARTS_KEY, 0);
    preferences.end();
    displayDriverFellBack = unfinished >= MAX_UNFINISHED_STARTS;
    if (displayDriverFellBack) displayDriverChoice = DISPLAY_DRIVER_ARDUINO;
    saveUnfinishedStarts(displayDriverFellBack ? 0 : unfinished + 1);
  }
  activeDisplayDriver = displayDriverChoice;
}

// Called once the first picture is on the screen.
void finishDisplayStart() {
  if (activeDisplayDriver == DISPLAY_DRIVER_ARDUINO_DMA) saveUnfinishedStarts(0);
}

// The card still holds the driver that did not start. Called after loading it.
void keepFallbackDisplayDriver() {
  if (!displayDriverFellBack) return;
  Serial.println("LCD: the DMA driver of Arduino_GFX did not start twice, using the one without DMA");
  displayDriverChoice = DISPLAY_DRIVER_ARDUINO;
  saveSettings();
  flushSettingsToCard();
}

void startDisplayPanel() {
  if (activeDisplayDriver != DISPLAY_DRIVER_LOVYAN) {
    lcdControllerReady = startArduinoDisplay();
    if (!lcdControllerReady) {
      Serial.println("LCD init failed (Arduino_GFX)");
      Serial.flush();
      // Nothing can be drawn. The next start counts this one as unfinished.
      if (activeDisplayDriver == DISPLAY_DRIVER_ARDUINO_DMA) {
        delay(100);
        esp_rom_software_reset_system();
        while (true) delay(1000);
      }
    }
  } else {
    // Before setBusFrequency()/init(): LovyanGFX binds whichever panel is set
    // when the bus starts, so choosing it afterwards would have no effect.
    tft.selectPanel(displayModuleChoice);
    tft.setBusFrequency(effectiveLcdBusHz());
    tft.init();
    applyLcdDriveStrength();
    tft.initDMA();
    tft.setSwapBytes(true);
    tft.fillScreen(TFT_BLACK);
    lcdControllerReady = true;
  }
}

void logDisplayConfiguration() {
  if (displayDriverChoice == DISPLAY_DRIVER_ARDUINO_DMA) {
    Serial.printf("LCD driver: Arduino_GFX (DMA), %.1fMHz\n", arduinoDmaBusHz() / 1000000.0f);
  } else Serial.printf("LCD driver: %s%s\n",
                displayDriverChoice == DISPLAY_DRIVER_ARDUINO ? "Arduino_GFX (synchronous)" : "LovyanGFX (DMA)",
                displayDriverChoice == DISPLAY_DRIVER_ARDUINO ? "" :
                  (String(", ") + String(effectiveLcdBusHz() / 1000000UL) + "MHz" +
                   (effectiveLcdBusHz() != lcdFreqHz ? " (locked for ST-7789)" : "") + ", " +
                   (lcdBufferMode ? "double buffer" : "single buffer") +
                   ", drive=" + String(lcdDriveStrength)).c_str());
  const char *moduleName = displayModuleChoice == DISPLAY_MODULE_ST7789 ? "ST-7789"
                         : displayModuleChoice == DISPLAY_MODULE_BUYDISPLAY ? "BuyDisplay"
                         : "Adafruit";
  Serial.printf("Display module: %s%s\n", moduleName,
                displayModuleChoice == DISPLAY_MODULE_ST7789 && displayDriverChoice == 0
                  ? " (LovyanGFX Panel_ST7789)" : "");
  Serial.printf("Touch: %s (Wire)\n", moduleName);
}

void restartIfDisplayChanged(const DisplayConfiguration &startedDisplay) {
  if (startedDisplay != currentDisplayConfiguration()) {
    // The display started from a copy that does not match the card: after a
    // complete installation, or with a card from another remote. Start again
    // with the right values, but only if the copy really holds them now.
    preferences.begin(PREFERENCES_NAMESPACE, true);
    bool copied = preferences.getUChar("dispDrv", 255) == displayDriverChoice &&
                  preferences.getUChar("dispMod", 255) == displayModuleChoice &&
                  preferences.getULong("lcdFreqHz", 0) == lcdFreqHz &&
                  preferences.getUChar("lcdBufMode", 255) == lcdBufferMode &&
                  preferences.getUChar("lcdDriveStr", 255) == lcdDriveStrength;
    preferences.end();
    if (copied) {
      Serial.println("Display settings on the SD card differ: restarting to apply them");
      Serial.flush();
      if (activeDisplayDriver == 0) tft.waitDMA();
      delay(100);
      esp_rom_software_reset_system();
      while (true) delay(1000);
    }
  }
}
