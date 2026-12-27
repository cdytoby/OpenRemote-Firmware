#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Rev 5 pin map
// ---------------------------------------------------------------------------
static const int PIN_LCD_EN = 38;   // active-low
static const int PIN_LCD_BL = 9;    // active-low
static const int PIN_BUTTON_BL = 46; // SW_BL, active-high blue button LEDs
static const int PIN_IR_LED = 5;    // active-low
static const int PIN_IR_RX = 4;     // IRM-V838M3 demodulated output
static const int PIN_IR_VCC = 6;    // receiver power, active-high
static const int PIN_CHARGE_STATUS = 1; // TP4056 CRG_STAT, active-low
static const int PIN_ACC_INT = 2;   // LIS3DHTR INT1, polarity set per sleep stage
static const int PIN_TCA_INT = 8;   // TCA8418 keypad interrupt, active-low
static const uint64_t DEEP_SLEEP_WAKE_MASK =
  (1ULL << PIN_ACC_INT) | (1ULL << PIN_TCA_INT);

// Rev 5 schematic nets. The SD card has its own SPI pins; do not reuse the
// handoff's early pin list, which overlaps the 8-bit LCD data bus.
static const int PIN_SD_MISO = 7;
static const int PIN_SD_SCK = 15;
static const int PIN_SD_EN = 16;   // active-low card power switch
static const int PIN_SD_MOSI = 17;
static const int PIN_SD_CS = 18;

// Rev 5 has no three independent spare GPIOs. Future I2S capture powers the
// mic only while SD is unmounted, then temporarily reuses the deselected SD
// test pads. GPIO45 already drives D3, which becomes a visible mic indicator.
static const int PIN_MIC_POWER = 45;
static const int PIN_MIC_BCLK = PIN_SD_SCK;
static const int PIN_MIC_WS = PIN_SD_MOSI;
static const int PIN_MIC_DATA = PIN_SD_MISO;
static const int PIN_I2C_SCL = 19;
static const int PIN_I2C_SDA = 20;
static const int PIN_LCD_CS = 39;
static const int PIN_LCD_DC = 40;
static const int PIN_LCD_WR = 41;
static const int PIN_LCD_RD = 42;
static const int PIN_LCD_RST = -1;
static const int PIN_LCD_D0 = 48;
static const int PIN_LCD_D1 = 47;
static const int PIN_LCD_D2 = 21;
static const int PIN_LCD_D3 = 14;
static const int PIN_LCD_D4 = 13;
static const int PIN_LCD_D5 = 12;
static const int PIN_LCD_D6 = 11;
static const int PIN_LCD_D7 = 10;
