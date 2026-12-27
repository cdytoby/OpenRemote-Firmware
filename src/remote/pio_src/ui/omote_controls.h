#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "ui/basic_controls.h"

lv_obj_t *makeOmoteButton(lv_obj_t *parent, const char *text, int x, int y, int w, int h,
                          lv_color_t bg = lvRgb(0x50, 0x50, 0x50));
lv_obj_t *makeOpenRemoteLogoEmblem(lv_obj_t *parent, int centerX, int centerY, int diameter);
void styleOmoteDropdown(lv_obj_t *dropdown);
void styleOmoteRoller(lv_obj_t *roller);
lv_obj_t *makeOmoteKeyboardKey(lv_obj_t *parent, lv_event_cb_t clickCallback,
                               const char *label, const char *key, int x, int y, int w, int h,
                               lv_color_t bg = lvRgb(0x50, 0x50, 0x50));
