#include "display/display_startup.h"

#include <Arduino.h>
#include <esp_rom_sys.h>

#include "display/display_drivers.h"
#include "display/lcd_panel.h"
#include "settings/settings_cache.h"

DisplayConfiguration currentDisplayConfiguration() {
  return {displayDriverChoice, displayModuleChoice, lcdFreqHz, lcdBufferMode, lcdDriveStrength};
}

void startDisplayPanel() {
  if (activeDisplayDriver == 1) {
    if (!agfx->begin()) {
      Serial.println("LCD init failed (Arduino_GFX)");
    } else {
      lcdControllerReady = true;
    }
    agfx->fillScreen(0x0000);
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
  Serial.printf("LCD driver: %s%s\n",
                displayDriverChoice == 1 ? "Arduino_GFX (synchronous)" : "LovyanGFX (DMA)",
                displayDriverChoice == 1 ? "" :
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
