#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/power_widget.h"

/* ====================================================================== *
   Widget rendering

   One face builder per widget kind draws into a container of a given size,
   and is told whether it is drawing the small tile or the expanded page.
   Both the tile on the page and the full-screen overlay go through the same
   builder, so the two can never drift apart.
 * ====================================================================== */
struct WidgetInstance {
  lv_obj_t *card;
  lv_obj_t *primary;    // percentage, temperature or title
  lv_obj_t *secondary;  // meta line, condition or source
  lv_obj_t *mediaArtBox;// rounded frame containing poster/source artwork
  lv_obj_t *mediaArt;   // live poster image inside a media card
  lv_obj_t *mediaPlaceholder;
  lv_obj_t *mediaYoutubeLogo;
  lv_obj_t *mediaTrack;// playback progress track
  lv_obj_t *fill;       // progress fill or battery fill
  lv_obj_t *left;       // elapsed
  lv_obj_t *right;      // remaining
  lv_obj_t *unit;       // the degree suffix beside a temperature
  int8_t unitOffsetY;
  bool unitFlexLayout;  // unit is centred with the value by a flex container
  lv_obj_t *glyph;      // weather icon container
  int16_t glyphCode;    // what that icon was drawn for
  int16_t glyphSize;
  int fillTrackWidth;
  int16_t faceWidth;
  int16_t faceHeight;
  uint8_t kind;
  bool expanded;
  bool mediaVisualLayout;
  // A compact cell inside a custom or slim widget rather than a library face.
  // Cells lay themselves out once, so a refresh must not reposition them.
  bool cell;
  // The tile this instance belongs to and what that tile is, so a media cell
  // can expand the whole custom widget it sits in.
  lv_obj_t *tile;
  uint8_t ownerKind;
  uint8_t custom;
  // The statistic selected for this particular Battery face/cell. Custom
  // widgets can override the Battery library widget without changing it.
  uint8_t batteryStatistic;
  lv_obj_t *iconPercent;   // the level inside the battery cell, when enabled
  PowerWidgetUi *power;    // a power face's graph and labels
};

// A page of custom widgets holds up to three live elements per widget, plus a
// full media face for a widget whose media can take it over.
static const uint8_t MAX_LIVE_WIDGETS = 24;

extern WidgetInstance widgetInstances[MAX_LIVE_WIDGETS];
extern uint8_t widgetInstanceCount;

void initWidgetInstance(WidgetInstance &instance, lv_obj_t *parent, uint8_t kind,
                        int width, int height, bool expanded);
