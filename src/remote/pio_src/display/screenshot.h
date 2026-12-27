#pragma once

#include <Arduino.h>

static const char *const LCD_SCREENSHOT_PATH = "/tmp/screenshot.rgb565";

bool saveLcdScreenshot(String &error, size_t &bytes, uint16_t &width, uint16_t &height);
