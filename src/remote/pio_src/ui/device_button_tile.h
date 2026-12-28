#pragma once

#include <Arduino.h>
#include <lvgl.h>

extern uint8_t deviceButtonTileCount;

void makeDeviceButtonToggle(lv_obj_t *tile, uint8_t deviceIndex);
void toggleDeviceButton(uint8_t deviceIndex);
