#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "ui/page_ui.h"

extern lv_dir_t pageSwipeDirections[PAGE_SLOT_COUNT];
extern bool pageFlickHandled;
extern int8_t pageFlickPending;
extern lv_obj_t *pageStrip;
extern bool pageStripChangePending;
extern uint8_t pageStripPendingPage;
extern bool pageStripRebuildPending;
extern bool pageStripRendering;

bool touchStartedOnSidewaysControl();
void pageStripScrollEvent(lv_event_t *e);
void pageStripGestureEvent(lv_event_t *e);
void configurePageStripDirections();
void requestPageStripRebuild();
void pageStripEvent(lv_event_t *event);
void servicePageStripChange();
