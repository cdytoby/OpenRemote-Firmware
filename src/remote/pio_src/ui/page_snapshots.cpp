#include "ui/page_snapshots.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "input/touch_input.h"
#include "model/runtime_pages.h"
#include "power/display_sleep.h"
#include "ui/page_dots.h"
#include "ui/page_strip.h"
#include "ui/page_transition.h"
#include "ui/page_ui.h"

PageSnapshot pageSnapshots[PAGE_SLOT_COUNT];
bool pageSnapshotsShown = false;

// Set while the firmware itself is swapping snapshots and live pages, so the
// redraw that causes is not mistaken for the page changing.
static bool pageSnapshotsSwapping = false;
uint32_t pageSnapshotLastChangeMs = 0;
uint32_t lvFrameStatSnapshotCount = 0;

static const uint32_t PAGE_SNAPSHOT_SETTLE_MS = 250;
static const uint32_t PAGE_SNAPSHOT_NEIGHBOUR_MAX_AGE_MS = 20000;

void pageSnapshotsInvalidateAll() {
  for (uint8_t i = 0; i < PAGE_SLOT_COUNT; i++) pageSnapshots[i].valid = false;
  pageSnapshotLastChangeMs = millis();
}

// Probably unchanged - keep using them, but retake them when the screen is
// next still. Throwing them away on every wake (5.91, 5.92) is why most swipes
// found their neighbours missing.
void pageSnapshotsMarkStale() {
  for (uint8_t i = 0; i < PAGE_SLOT_COUNT; i++) pageSnapshots[i].stale = true;
}

// The visible page and its neighbours, now, while nothing moves. After a
// strip rebuild the next swipe may come within half a second, before the
// one-per-pass background retakes could have caught up.
void refreshPageSnapshotsNow() {
  if (displaySleeping || currentPage >= pageCount) return;
  for (int i = (int)currentPage - 1; i <= (int)currentPage + 1; i++) {
    if (i < 0 || i >= pageCount || i >= PAGE_SLOT_COUNT) continue;
    if (!pageSnapshots[i].valid || pageSnapshots[i].stale) takePageSnapshot((uint8_t)i);
  }
}

// Shows the snapshots (true) or the live pages (false). A slot without a
// current snapshot stays live either way.
static void showPageSnapshots(bool show) {
  if (show == pageSnapshotsShown) return;
  pageSnapshotsSwapping = true;
  for (uint8_t i = 0; i < PAGE_SLOT_COUNT; i++) {
    PageSnapshot &snapshot = pageSnapshots[i];
    PageUi &slot = pageUi[i];
    if (!snapshot.img || !slot.root) continue;
    bool useSnapshot = show && snapshot.valid && i < pageCount;
    if (useSnapshot) {
      lv_obj_clear_flag(snapshot.img, LV_OBJ_FLAG_HIDDEN);
      lv_obj_add_flag(slot.root, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(snapshot.img, LV_OBJ_FLAG_HIDDEN);
      lv_obj_clear_flag(slot.root, LV_OBJ_FLAG_HIDDEN);
    }
  }
  pageSnapshotsShown = show;
  pageSnapshotsSwapping = false;
}

void pageStripSnapshotEvent(lv_event_t *e) {
  // A transition layer switching the strip underneath itself is not a swipe.
  if (pageTransitionSwitching) return;
  lv_event_code_t code = lv_event_get_code(e);
  if (code == LV_EVENT_SCROLL_BEGIN && !pageStripRendering) {
    // The page under the finger is the one most likely to be stale - its own
    // widgets redraw while it is shown. One render now beats sliding it live.
    uint32_t took = 0;
    uint32_t started = millis();
    for (int i = (int)currentPage - 1; i <= (int)currentPage + 1; i++) {
      if (i < 0 || i >= pageCount || i >= PAGE_SLOT_COUNT) continue;
      bool visibleStale = i == (int)currentPage && pageSnapshots[i].stale;
      if (!pageSnapshots[i].valid || visibleStale) takePageSnapshot((uint8_t)i);
    }
    took = millis() - started;
    showPageSnapshots(true);
    auto state = [](int i) -> char {
      if (i < 0 || i >= pageCount || i >= PAGE_SLOT_COUNT) return '-';
      return pageSnapshots[i].valid ? 'S' : 'L';
    };
    Serial.printf("Swipe: page %u, pages %c%c%c (S=snapshot L=live), retakes took %lu ms\n",
                  (unsigned)currentPage, state(currentPage - 1), state(currentPage),
                  state(currentPage + 1), (unsigned long)took);
  } else if (code == LV_EVENT_SCROLL_END) {
    showPageSnapshots(false);
  }
}

/*
  LVGL calls the display driver's rounder_cb for every area it invalidates,
  which makes it a cheap way to learn that the visible page changed. The area
  is left exactly as it is. The title bar and the page dots draw above the
  pages and are not part of any snapshot, so changes confined to them (the
  clock, the dot sliding) do not count.
*/
void lvInvalidateObserver(lv_disp_drv_t *drv, lv_area_t *area) {
  (void)drv;
  if (pageSnapshotsSwapping || pageSnapshotsShown || !pageStrip ||
      lv_obj_is_scrolling(pageStrip)) return;
  // Also skips LVGL's own probe calls: its row-height check passes a scratch
  // area at (0,0) one draw buffer (32 rows) tall, which is not an
  // invalidation at all.
  if (area->y2 < 42) return;
  if (pageDotsBar && !lv_obj_has_flag(pageDotsBar, LV_OBJ_FLAG_HIDDEN)) {
    lv_area_t dots;
    lv_obj_get_coords(pageDotsBar, &dots);
    if (_lv_area_is_in(area, &dots, 0)) return;
  }
  if (currentPage < PAGE_SLOT_COUNT) pageSnapshots[currentPage].valid = false;
  pageSnapshotLastChangeMs = millis();
  // Names whatever keeps redrawing the visible page, once a minute at most.
  static uint32_t lastLogMs = 0;
  if (!lastLogMs || (uint32_t)(pageSnapshotLastChangeMs - lastLogMs) >= 60000UL) {
    lastLogMs = pageSnapshotLastChangeMs;
    Serial.printf("Snapshot: page %u redrew (%d,%d)-(%d,%d)\n", (unsigned)currentPage,
                  area->x1, area->y1, area->x2, area->y2);
  }
}

bool takePageSnapshot(uint8_t index) {
  PageSnapshot &snapshot = pageSnapshots[index];
  PageUi &slot = pageUi[index];
  if (!slot.root || !snapshot.img) return false;
  uint32_t bytes = lv_snapshot_buf_size_needed(slot.root, LV_IMG_CF_TRUE_COLOR);
  if (bytes != (uint32_t)LCD_W * LCD_H * sizeof(uint16_t)) return false;
  if (!snapshot.pixels) {
    snapshot.pixels = static_cast<uint16_t *>(ps_malloc(bytes));
    if (!snapshot.pixels) return false;
  }
  pageSnapshotsSwapping = true;
  lv_res_t res = lv_snapshot_take_to_buf(slot.root, LV_IMG_CF_TRUE_COLOR,
                                         &snapshot.dsc, snapshot.pixels, bytes);
  if (res == LV_RES_OK) {
    // Same descriptor, new pixels: make LVGL forget anything it cached.
    lv_img_cache_invalidate_src(&snapshot.dsc);
    lv_img_set_src(snapshot.img, &snapshot.dsc);
  }
  pageSnapshotsSwapping = false;
  snapshot.valid = res == LV_RES_OK;
  snapshot.stale = false;
  snapshot.takenMs = millis();
  return snapshot.valid;
}

/*
  Retakes one snapshot per call while the screen is still: the visible page
  first, then its neighbours when stale or older than
  PAGE_SNAPSHOT_NEIGHBOUR_MAX_AGE_MS (they can change off screen, where no
  invalidation is reported). One per pass keeps a touch from waiting on more
  than a single page render (~60 ms).
*/
void servicePageSnapshots(uint32_t now) {
  // Safety net: the live pages must come back even if LV_EVENT_SCROLL_END
  // never arrives, or nothing on them could be pressed.
  static uint32_t shownStillSinceMs = 0;
  if (pageSnapshotsShown && pageStrip && !lv_obj_is_scrolling(pageStrip)) {
    if (!shownStillSinceMs) shownStillSinceMs = now;
    else if ((uint32_t)(now - shownStillSinceMs) >= 300UL) showPageSnapshots(false);
  } else {
    shownStillSinceMs = 0;
  }
  if (displaySleeping || pageSnapshotsShown || pageStripRendering || !pageStrip) return;
  if (touchWasDown || lvTouchDown || pageStripChangePending ||
      lv_obj_is_scrolling(pageStrip)) return;
  if ((uint32_t)(now - pageSnapshotLastChangeMs) < PAGE_SNAPSHOT_SETTLE_MS) return;
  if (currentPage >= pageCount) return;
  int order[3] = {currentPage, currentPage - 1, currentPage + 1};
  for (int k = 0; k < 3; k++) {
    int i = order[k];
    if (i < 0 || i >= pageCount || i >= PAGE_SLOT_COUNT) continue;
    PageSnapshot &snapshot = pageSnapshots[i];
    bool stale = !snapshot.valid || snapshot.stale ||
      (k > 0 && (uint32_t)(now - snapshot.takenMs) > PAGE_SNAPSHOT_NEIGHBOUR_MAX_AGE_MS);
    if (!stale) continue;
    // Not the visible page: something on it can redraw every second, and
    // retaking it each time cost ~40 ms of CPU for nothing. A swipe or
    // transition retakes it when it starts, if it needs to.
    if (k == 0) continue;
    takePageSnapshot((uint8_t)i);
    return;
  }
}
