#pragma once

#include <Arduino.h>

static const int LCD_W = 240;
static const int LCD_H = 320;

static const uint8_t DISPLAY_MODULE_ADAFRUIT = 0;
static const uint8_t DISPLAY_MODULE_BUYDISPLAY = 1;
static const uint8_t DISPLAY_MODULE_ST7789 = 2;

// The ST7789 is LOCKED to 20MHz, not merely defaulted to it. Confirmed on real
// hardware: at 27MHz and at 40MHz the panel corrupts into bands of noise and
// stops responding. The ILI9341 is happy at 40 and keeps its own setting; this
// ceiling applies to the ST7789 alone.
static const uint32_t ST7789_BUS_HZ = 20000000UL;

// Values of displayDriverChoice and activeDisplayDriver.
static const uint8_t DISPLAY_DRIVER_LOVYAN = 0;       // LovyanGFX, DMA
static const uint8_t DISPLAY_DRIVER_ARDUINO = 1;      // Arduino_GFX, no DMA: slow, works on every panel
static const uint8_t DISPLAY_DRIVER_ARDUINO_DMA = 2;  // Arduino_GFX through the LCD peripheral, DMA

extern uint8_t displayDriverChoice;
extern uint8_t displayModuleChoice;
extern uint32_t lcdFreqHz;
extern uint8_t lcdBufferMode;
extern uint8_t lcdDriveStrength;
extern bool lcdControllerReady;

uint32_t effectiveLcdBusHz();
uint32_t arduinoDmaBusHz();
bool lcdBusFrequencyValid(uint32_t hz);
void applyLcdDriveStrength();
void lcdPowerOn();
void applyDisplayControllerSettings();
void setLcdControllerSleeping(bool sleeping);
