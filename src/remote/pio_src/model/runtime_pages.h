#pragma once

#include <Arduino.h>

// ---------------------------------------------------------------------------
// Runtime page model
// ---------------------------------------------------------------------------
enum PageKind {
  PAGE_REMOTE_SETTINGS,
  PAGE_ACTIVITIES,
  PAGE_ACTIVITY,
  PAGE_DEVICE
};

struct RuntimePage {
  PageKind kind;
  const char *title;
};

extern RuntimePage pages[4];
extern uint8_t pageCount;
extern uint8_t currentPage;
extern uint8_t deviceReturnPage;
