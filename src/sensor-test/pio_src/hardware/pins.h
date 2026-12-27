#pragma once

// ---------------------------------------------------------------------------
// OMOTE REV 5 PIN MAP
// ---------------------------------------------------------------------------

static const int PIN_LCD_EN = 38;   // LCD_EN, active-low display power enable
static const int PIN_LCD_BL = 9;    // LCD_BL, active-low backlight enable
static const int PIN_IR_LED = 5;    // IR_LED, active-low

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

// microSD (SPI) and I2S microphone. Verified against the Rev 6 netlist:
// SD_MISO=GPIO7 J5.7, SD_SCK=GPIO15 J5.5, SD_EN=GPIO16 (active-low, drives Q7
// through R2), SD_MOSI=GPIO17 J5.3, SD_CS=GPIO18 J5.2.
static const int PIN_SD_MISO = 7;
static const int PIN_SD_SCK  = 15;
static const int PIN_SD_EN   = 16;   // active-low card power switch
static const int PIN_SD_MOSI = 17;
static const int PIN_SD_CS   = 18;

// The microphone shares the SD bus through R45/R46/R47 (4k7 each), so only one
// of the two can be active at a time. GPIO45 powers the microphone and drives
// indicator LED D3; see selftest/microphone_test.cpp for the MIC_VDD finding.
static const int PIN_MIC_POWER = 45;
static const int PIN_MIC_BCLK  = PIN_SD_SCK;
static const int PIN_MIC_WS    = PIN_SD_MOSI;
static const int PIN_MIC_DATA  = PIN_SD_MISO;
