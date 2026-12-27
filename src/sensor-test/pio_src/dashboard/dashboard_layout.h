#pragma once

#include "display/lcd.h"

// Row geometry. Kept as named constants because several of the update
// functions need to clear a region they do not draw the label for.
static const int DASH_HEAD_Y   = 0;
static const int DASH_DEV_Y    = 22;
static const int DASH_ACC_Y    = 88;
static const int DASH_MIC_Y    = 150;
static const int DASH_BATT_Y   = 188;
static const int DASH_TOUCH_Y  = 226;
static const int DASH_TOUCH_H  = LCD_HEIGHT - DASH_TOUCH_Y - 2;

static const int DASH_TEXT_X = 9;
static const int DASH_TEXT_W = LCD_WIDTH - 26;
