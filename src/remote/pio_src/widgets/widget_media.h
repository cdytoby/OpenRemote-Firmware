#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "model/device.h"
#include "widgets/widget_instance.h"

/*
  What is playing on the device a Media widget points at.

  position/duration are in seconds and positionAtMs records when the position
  was last known to be true, so the progress bar can be advanced locally
  between updates instead of polling the player once a second. Nothing on the
  remote fills this in, so a Media widget draws its "nothing playing" face;
  only ORUSB MEDIADEMO sets it, for screenshots.
*/
struct NowPlaying {
  bool valid;
  bool playing;
  char title[128];
  char subtitle[48];
  char source[24];
  uint32_t position;
  uint32_t duration;
  uint32_t positionAtMs;
  char artworkPath[80];
};

extern NowPlaying nowPlaying;
extern volatile bool nowPlayingDirty;

bool widgetIsMediaOnly(uint8_t kind, uint8_t custom);
bool widgetMediaIsYoutube();
uint32_t widgetMediaPosition();
Device *widgetMediaDevice();
void applyWidgetMediaLayout(WidgetInstance &instance, bool showVisual);
void buildWidgetMediaFace(WidgetInstance &instance, lv_obj_t *parent,
                          int width, int height, bool expanded);
bool widgetMediaHasData();
