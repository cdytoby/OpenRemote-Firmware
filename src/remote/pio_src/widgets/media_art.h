#pragma once

#include <Arduino.h>
#include <lvgl.h>

// Set by whichever task sends a command - including the HTTP task - and acted
// on by the Arduino loop, which is the only task allowed to touch LVGL.
static const char *const MEDIA_ART_DIR = "/media/art";
static const uint16_t MEDIA_ART_DIMENSION = 96;

extern lv_img_dsc_t mediaArtDescriptor;
extern uint8_t *mediaArtPixels;

void mediaArtRelease();
const void *mediaArtSource();
