#include "display/lcd_panel.h"

#include <Arduino.h>
#include <driver/gpio.h>

#include "display/backlight.h"
#include "display/display_drivers.h"
#include "display/display_flush.h"
#include "hardware/pins.h"
#include "power/deep_sleep.h"
#include "settings/user_settings.h"

// One of DISPLAY_DRIVER_*. Loaded from Preferences at boot; changing it requires a reboot to take effect.
uint8_t displayDriverChoice = 0;

// Settings > Debug "Module": which physical LCD panel is fitted, not which
// driver renders to it (displayDriverChoice, above). 0 = Adafruit (this
// firmware's original hardware). 1 = BuyDisplay's 2.8" 240x320 capacitive
// panel, which reports colours inverted relative to Adafruit's on real
// hardware (confirmed 2026-08-22) - selecting it sets a matching default for
// the existing manual "Invert Colours" switch, which still overrides it
// afterwards if needed. Reboot required, like every other panel-init choice
// in this section.
uint8_t displayModuleChoice = 0;

// Parallel-bus write clock in Hz, for both DMA drivers. Arduino_GFX without DMA
// has no such setting: it switches the pins as fast as the CPU manages.
uint32_t lcdFreqHz = 20000000;

// The clock the bus is really driven at. Everything that starts or reports the
// bus goes through here rather than reading lcdFreqHz directly, so a stored
// 40MHz - left over from an ILI9341, restored from a backup, or written before
// the module was switched - cannot reach an ST7789 and corrupt it. The saved
// preference is deliberately left alone: switch back to a panel that can take
// 40MHz and the old choice returns intact.
uint32_t effectiveLcdBusHz() {
  if (displayModuleChoice == DISPLAY_MODULE_ST7789 && lcdFreqHz > ST7789_BUS_HZ) {
    return ST7789_BUS_HZ;
  }
  return lcdFreqHz;
}

// The same for the Arduino_GFX DMA driver. ESP-IDF divides 80 MHz by a whole
// number that it rounds down, so asking for 27 MHz would run the bus at 40.
uint32_t arduinoDmaBusHz() {
  const uint32_t source = 80000000UL;
  uint32_t wanted = effectiveLcdBusHz();
  return source / ((source + wanted - 1) / wanted);
}

// LovyanGFX only: 0 = single draw buffer, 1 = double draw buffer. Arduino_GFX
// is synchronous and always effectively single-buffered regardless of this.
uint8_t lcdBufferMode = 1;

// LovyanGFX only: GPIO pad drive strength (0=weakest/5mA .. 3=strongest/40mA,
// matching gpio_drive_cap_t) for the parallel bus WR strobe and 8 data
// lines. Lower drive strength slows edge rates on those pins, which can
// reduce high-frequency noise coupling into the neighbouring I2C touch bus
// without changing the bus clock or giving up DMA. Default (2) matches the
// ESP32's own default pad drive strength, i.e. unchanged prior behaviour.
uint8_t lcdDriveStrength = 2;

// The same five values the LCD Clock dropdown offers. A restore reads this
// from a JSON file that may have been hand-edited or written by an older
// firmware, and an arbitrary bus clock is not a cosmetic mistake - it is a
// panel that does not come up. Anything unrecognised is ignored in favour of
// whatever is already stored.
bool lcdBusFrequencyValid(uint32_t hz) {
  static const uint32_t options[] = {40000000UL, 27000000UL, 20000000UL,
                                     16000000UL, 10000000UL};
  for (uint32_t option : options) {
    if (option == hz) return true;
  }
  return false;
}

// Called from setup() after tft.init(), once LovyanGFX has configured the
// parallel bus pins. Drive capability is a pad-level property independent
// of the GPIO matrix routing LCD_CAM uses, so this can be set after init
// without conflicting with it.
void applyLcdDriveStrength() {
  if (activeDisplayDriver != 0) return;
  gpio_drive_cap_t cap = (gpio_drive_cap_t)constrain((int)lcdDriveStrength, 0, 3);
  static const int busPins[] = {
    PIN_LCD_WR, PIN_LCD_D0, PIN_LCD_D1, PIN_LCD_D2, PIN_LCD_D3,
    PIN_LCD_D4, PIN_LCD_D5, PIN_LCD_D6, PIN_LCD_D7
  };
  for (int pin : busPins) gpio_set_drive_capability((gpio_num_t)pin, cap);
}

bool lcdControllerReady = false;

// The FT5x06 touch controller shares the LCD_EN rail and needs its own
// power-on settle time before anything drives the panel bus. The OpenRemote_2.0
// overnight investigation (2 August 2026, PHANTOM_TOUCH_FINDINGS.md) measured
// the FocalTech FT6x06 family at ~300ms from power-up to a valid capacitive
// baseline; calibrating any sooner (this rail used only 120ms) lets LCD DMA
// traffic that starts moments later corrupt that baseline, producing ghost
// touches until it re-tracks. Keep the panel/bus quiet across this wait.
static const uint32_t TOUCH_POWER_ON_SETTLE_MS = 300;

void lcdPowerOn() {
  pinMode(PIN_LCD_EN, OUTPUT);
  pinMode(PIN_LCD_BL, OUTPUT);
  pinMode(PIN_BUTTON_BL, OUTPUT);
  pinMode(PIN_IR_LED, OUTPUT);
  pinMode(PIN_IR_VCC, OUTPUT);
  pinMode(PIN_IR_RX, INPUT);
  pinMode(PIN_CHARGE_STATUS, INPUT_PULLUP);
  pinMode(PIN_TCA_INT, INPUT_PULLUP);
  pinMode(PIN_SD_EN, OUTPUT);
  pinMode(PIN_MIC_POWER, OUTPUT);
  digitalWrite(PIN_IR_LED, HIGH);
  digitalWrite(PIN_IR_VCC, HIGH);
  digitalWrite(PIN_LCD_BL, HIGH);
  buttonBacklight(false);
  digitalWrite(PIN_MIC_POWER, LOW);
  digitalWrite(PIN_SD_EN, HIGH);
  // Match OMOTE's Rev 5 startup sequence: place the LCD/touch rail in its
  // inactive state before releasing any retained deep-sleep pin holds, then
  // give it a clean off-to-on edge before the I2C master is started. Merely
  // asserting ON here can leave the FT5x06 hibernating across an ESP_EN reset.
  digitalWrite(PIN_LCD_EN, HIGH);
  // Deep sleep holds these pins at their off levels. Program every output
  // before releasing the holds so no pin can briefly float or reveal the
  // uninitialised white panel during the ESP32 restart.
  releaseDeepSleepPinHolds();
  delay(40);
  digitalWrite(PIN_LCD_EN, LOW);
  delay(TOUCH_POWER_ON_SETTLE_MS);
}

void applyDisplayControllerSettings() {
  if (!lcdControllerReady) return;
  ensureDisplayFlushBuffers();
  if (activeDisplayDriver != DISPLAY_DRIVER_LOVYAN) {
    // Arduino_GFX's draw16bitRGBBitmap() is always RGB565 with no runtime
    // pixel-format switch; RGB666 is LovyanGFX-only in this build.
    agfx->invertDisplay(displayInverted);
    Serial.printf("LCD transfer: RGB565 (Arduino_GFX), inversion: %s\n",
                  displayInverted ? "on" : "off");
    return;
  }
  tft.waitDMA();
  tft.setColorDepth(displayRgb666 ? 18 : 16);
  tft.invertDisplay(displayInverted);
  Serial.printf("LCD transfer: %s, inversion: %s\n",
                displayRgb666 ? "RGB666" : "RGB565", displayInverted ? "on" : "off");
}

void setLcdControllerSleeping(bool sleeping) {
  if (!lcdControllerReady) return;
  if (activeDisplayDriver != DISPLAY_DRIVER_LOVYAN) {
    // Arduino_GFX has no sleep()/wakeup() of its own; send the same ILI9341
    // sleep-in/out + display off/on commands firmware 2.06 used directly.
    if (sleeping) {
      agfxBus->beginWrite();
      agfxBus->writeCommand(0x28);  // Display off.
      agfxBus->endWrite();
      delay(20);
      agfxBus->beginWrite();
      agfxBus->writeCommand(0x10);  // Sleep in.
      agfxBus->endWrite();
    } else {
      agfxBus->beginWrite();
      agfxBus->writeCommand(0x11);  // Sleep out.
      agfxBus->endWrite();
      delay(120);
      agfxBus->beginWrite();
      agfxBus->writeCommand(0x29);  // Display on.
      agfxBus->endWrite();
      applyDisplayControllerSettings();
    }
    return;
  }
  tft.waitDMA();
  if (sleeping) {
    tft.sleep();
  } else {
    tft.wakeup();
    applyDisplayControllerSettings();
  }
}
