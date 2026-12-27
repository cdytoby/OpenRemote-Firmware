#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_settings.h"

/*
  The moving parts of a custom widget whose media element comes and goes or
  takes the widget over - see buildAnimatedWidgetContents().
*/
struct WidgetMotion {
  lv_obj_t *card;
  lv_obj_t *stage;        // the cells the elements share
  lv_obj_t *takeover;     // the full media face, parked off to the right
  lv_obj_t *cells[CUSTOM_WIDGET_MAX_ELEMENTS];
  lv_obj_t *dividers[CUSTOM_WIDGET_MAX_ELEMENTS];   // before cell i, for i > 0
  uint8_t count;
  uint8_t mediaIndex;
  uint8_t custom;
  bool expanded;          // rows down the view rather than columns across
  int16_t width;
  int16_t height;
  int16_t top;            // where rows start in the expanded view
  int16_t length;         // what the cells share: width, or height when expanded
  int16_t share;          // 0 media hidden .. 256 media sharing equally
  int16_t push;           // 0 cells in view .. 256 media has taken over
  bool mediaShown;
  bool takenOver;
};

static const uint8_t MAX_WIDGET_MOTIONS = 6;

extern WidgetMotion widgetMotions[MAX_WIDGET_MOTIONS];
extern uint8_t widgetMotionCount;
extern WidgetMotion widgetExpandedMotion;

void clearWidgetMotion(WidgetMotion &motion);
void clearWidgetMotions();
void layoutWidgetMotion(WidgetMotion *motion);
void positionWidgetTakeover(WidgetMotion *motion);
void updateWidgetMotions();
