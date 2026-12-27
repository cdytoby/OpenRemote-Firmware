#pragma once

#include <Arduino.h>
#include <lvgl.h>

static const int WIDGET_TILE_WIDTH = 224;

// Two 44px grid rows plus the 8px gap between them, matching makeTile()'s
// 52px row pitch: a widget ends exactly where the row below it would start.
static const int WIDGET_TILE_HEIGHT = 96;

void styleWidgetContainer(lv_obj_t *card, uint8_t kind, uint8_t custom, bool expanded,
                          int cardHeight);
void makeWidgetTile(uint8_t slot, uint8_t kind, uint8_t custom, bool slim, int originY,
                    bool autoHide = false);
