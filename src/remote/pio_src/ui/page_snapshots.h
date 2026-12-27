#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "ui/page_ui.h"

/*
  Pre-rendered pictures of the page slots, slid during a swipe (5.91). A
  swipe moves every pixel, and drawing the live pages took 45-82 ms a frame;
  a snapshot is one opaque image, drawn as a copy.
*/
struct PageSnapshot {
  uint16_t *pixels = nullptr;
  lv_img_dsc_t dsc = {};
  lv_obj_t *img = nullptr;
  // valid: usable for a swipe. stale: probably still right, but retake it
  // when the screen is next still (a wake, a live-tile refresh, age).
  bool valid = false;
  bool stale = false;
  uint32_t takenMs = 0;
};

extern PageSnapshot pageSnapshots[PAGE_SLOT_COUNT];
extern bool pageSnapshotsShown;
extern uint32_t pageSnapshotLastChangeMs;
extern uint32_t lvFrameStatSnapshotCount;

void pageSnapshotsInvalidateAll();
void pageSnapshotsMarkStale();
void refreshPageSnapshotsNow();
void pageStripSnapshotEvent(lv_event_t *e);
void lvInvalidateObserver(lv_disp_drv_t *drv, lv_area_t *area);
bool takePageSnapshot(uint8_t index);
void servicePageSnapshots(uint32_t now);
