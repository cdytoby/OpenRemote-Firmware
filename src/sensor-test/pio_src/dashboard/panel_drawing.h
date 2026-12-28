#pragma once

#include <Arduino.h>

void drawPanel(int y, int h, const char *title);

// Clears just the area a value occupies before reprinting it. Without this the
// old digits stay behind whenever a value gets shorter (4.05V -> 4.0V).
void drawValue(int x, int y, int w, const char *text, uint16_t colour);
