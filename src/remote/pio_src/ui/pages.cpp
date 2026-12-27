#include "ui/pages.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "settings/user_settings.h"
#include "ui/activities_page.h"
#include "ui/activity_page.h"
#include "ui/backup_progress.h"
#include "ui/brightness_panel.h"
#include "ui/button_test.h"
#include "ui/debug_overlay.h"
#include "ui/device_page.h"
#include "ui/device_picker.h"
#include "ui/icon_cache.h"
#include "ui/live_tiles.h"
#include "ui/navigation.h"
#include "ui/page_dots.h"
#include "ui/page_snapshots.h"
#include "ui/page_strip.h"
#include "ui/page_ui.h"
#include "ui/scroll_safe_slider.h"
#include "ui/settings/battery_page.h"
#include "ui/settings/buttons_page.h"
#include "ui/settings/display_page.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/settings_transition.h"
#include "ui/settings/wifi_qr_page.h"
#include "ui/tile.h"
#include "ui/ui_mutation.h"
#include "widgets/widget_auto_hide.h"
#include "widgets/widget_fullscreen.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_motion.h"
#include "widgets/widget_wallpaper.h"

volatile bool pendingUiRefresh = false;

static lv_obj_t *debugRowDropdowns[5] = {nullptr, nullptr, nullptr, nullptr, nullptr};

static void clearModalObjects() {
  if (deviceModal) {
    lv_obj_del(deviceModal);
    deviceModal = nullptr;
  }
  closeBrightnessPanel();
}

void rebuildPages() {
  pageSnapshotsInvalidateAll();
  pages[0] = {PAGE_REMOTE_SETTINGS, "Settings"};
  pages[1] = {PAGE_ACTIVITIES, "Activities"};
  pageCount = 2;

  if (activeActivity >= 0) {
    pages[pageCount++] = {PAGE_ACTIVITY, activities[activeActivity].name};
  }

  if (activeDevice >= 0) {
    pages[pageCount++] = {PAGE_DEVICE, devices[activeDevice].name};
  }

  if (currentPage >= pageCount) currentPage = pageCount - 1;
  configurePageStripDirections();
}

void configureContent(int y, int height, bool transparent) {
  lv_obj_scroll_to(content, 0, 0, LV_ANIM_OFF);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_OFF);
  lv_obj_set_style_pad_bottom(content, 0, 0);
  lv_obj_set_pos(content, 0, y);
  lv_obj_set_size(content, LCD_W, height);
  lv_obj_set_style_bg_color(content, lv_color_black(), 0);
  // Cleared every time: a Stormy settings page gives content a gradient, and
  // content is reused by whatever page is rendered next.
  lv_obj_set_style_bg_grad_dir(content, LV_GRAD_DIR_NONE, 0);
  lv_obj_set_style_bg_opa(content, transparent ? LV_OPA_TRANSP : LV_OPA_COVER, 0);
}

void renderCurrentPage() {
  // Only this page changes. Throwing away every snapshot here (5.91) left the
  // next swipe with none, because landing on a page re-renders it.
  if (currentPage < PAGE_SLOT_COUNT) pageSnapshots[currentPage].valid = false;
  pageSnapshotLastChangeMs = millis();
  beginUiMutation();
  if (!boundPageUi) bindPageUi(currentPage);
  clearModalObjects();
  // A scrollable page can retain its displacement after its children are
  // deleted. Reset it while the old page still has valid scroll extents.
  lv_obj_scroll_to(content, 0, 0, LV_ANIM_OFF);
  lv_anim_del(content, pageTranslateAnimation);
  lv_anim_del(content, pageOpacityAnimation);
  lv_anim_del(topBar, pageTranslateAnimation);
  lv_anim_del(topBar, pageOpacityAnimation);
  lv_obj_set_style_translate_x(content, 0, 0);
  lv_obj_set_style_translate_x(topBar, 0, 0);
  lv_obj_set_style_opa(content, LV_OPA_COVER, 0);
  lv_obj_set_style_opa(topBar, LV_OPA_COVER, 0);

  int8_t settingsSlideDirection = 0;
  if (pages[currentPage].kind == PAGE_REMOTE_SETTINGS && menuStyle == 1 &&
      pendingSettingsSlideDirection != 0 &&
      (lv_obj_get_child_cnt(content) > 0 || lv_obj_get_child_cnt(topBar) > 0)) {
    settingsSlideDirection = pendingSettingsSlideDirection;
    beginSettingsSlideTransition(settingsSlideDirection);
  }
  pendingSettingsSlideDirection = 0;

  // topBar itself is no longer cleaned here: it is a single object shared by
  // every page (see its creation beside pageDotsBar), and renderTopBar()
  // updates its title and pill in place rather than being handed an empty
  // bar to rebuild - that is what keeps the pill genuinely fixed on screen
  // and lets the title animate instead of flashing empty between pages.
  /*
    Cleared with the page that owned them. These point at objects inside
    content, and lv_obj_clean() has just deleted them - nothing ever reset the
    globals, so they dangled until the next screen that happened to rebuild
    them. Harmless only because a backup was the one thing that read them, and
    now that a WebConfig backup can run while any page is up, it is not.
  */
  lcdBackupTrack = nullptr;
  lcdBackupAnimBar = nullptr;
  lcdBackupStatusLabel = nullptr;
  stormyWakeDropdown = nullptr;
  lv_obj_clean(content);
  // Every widget instance points into the objects just destroyed, and an
  // expanded widget hangs off uiRoot rather than content, so it would
  // otherwise survive the page it belongs to.
  dismissWidgetFullScreen();
  widgetInstanceCount = 0;
  memset(widgetInstances, 0, sizeof(widgetInstances));
  clearWidgetMotions();
  clearAutoHideWidgets();
  liveTileBindingCount = 0;
  memset(liveTileBindings, 0, sizeof(liveTileBindings));
  memset(batteryMetricNameLabels, 0, sizeof(batteryMetricNameLabels));
  memset(batteryMetricValueLabels, 0, sizeof(batteryMetricValueLabels));
  memset(displayValueLabels, 0, sizeof(displayValueLabels));
  memset(buttonValueLabels, 0, sizeof(buttonValueLabels));
  memset(debugRowDropdowns, 0, sizeof(debugRowDropdowns));
  memset(scrollSafeSliderStates, 0, sizeof(scrollSafeSliderStates));
  scrollSafeSliderCount = 0;
  buttonTestPanel = nullptr;
  buttonTestLabel = nullptr;
  clearPageIconCache();
  setupApStatusLabel = nullptr;
  resetSplitDiagnosticAnchor();

  // Every page starts from the plain black slot root; only a themeless device
  // page paints its fade over it (applyDevicePageBackground()), and the slot
  // is reused by whatever page renders next.
  if (screenRoot) {
    lv_obj_set_style_bg_color(screenRoot, lv_color_black(), 0);
    lv_obj_set_style_bg_grad_dir(screenRoot, LV_GRAD_DIR_NONE, 0);
    lv_obj_set_style_bg_opa(screenRoot, LV_OPA_COVER, 0);
  }
  switch (pages[currentPage].kind) {
    case PAGE_REMOTE_SETTINGS: renderSettingsPage(); break;
    case PAGE_ACTIVITIES: renderActivitiesPage(); break;
    case PAGE_ACTIVITY: renderActivityPage(); break;
    case PAGE_DEVICE: renderDevicePage(); break;
  }

  if (settingsSlideDirection != 0) finishSettingsSlideTransition(settingsSlideDirection);

  drawDots();
  updateSplitDiagnostic();
  configurePageStripDirections();
  endUiMutation();
}

void bindPageUi(uint8_t index) {
  if (index >= PAGE_SLOT_COUNT) return;
  boundPageUi = &pageUi[index];
  screenRoot = boundPageUi->root;
  wallpaper = boundPageUi->wallpaper;
  content = boundPageUi->content;
  // topBar, dots, the status pill and its contents are one object shared by
  // every page slot now (see their creation beside pageDotsBar) - not
  // per-slot, so binding a different slot leaves them exactly as they are.
  uiCommandBindings = boundPageUi->commandBindings;
}

void renderAllPageSlots() {
  pageSnapshotsInvalidateAll();
  if (!pageStrip || pageStripRendering) return;
  beginUiMutation();
  uint8_t active = min(currentPage, (uint8_t)(pageCount - 1));

  // Wallpaper descriptors are shared by widgets on every persistent tile.
  // Free them only when all tiles are about to be rebuilt. Clearing them from
  // renderCurrentPage() left the still-live off-screen widget image objects
  // pointing at freed PSRAM whenever Settings was redrawn; returning to the
  // activity then showed the theme until expanding the widget loaded its
  // wallpaper again.
  clearWidgetWallpaperCache();

  // Tile coordinates are produced by LVGL's layout pass. Selecting a tile
  // before that pass leaves the strip at x=0 even when currentPage is not 0,
  // so controls are built on a different tile from the wallpaper on screen.
  lv_obj_update_layout(pageStrip);

  for (uint8_t i = 0; i < pageCount; i++) {
    if (i == active) continue;
    currentPage = i;
    bindPageUi(i);
    renderCurrentPage();
  }

  // Invalidations generated for an off-screen tile are clipped by LVGL. Move
  // the strip first, then build the destination while it is the visible tile.
  // This preserves the persistent object strip and finger-following navigation
  // without leaving only the slot's top/bottom wallpaper bands on screen.
  currentPage = active;
  lv_obj_set_tile(pageStrip, pageUi[active].tile, LV_ANIM_OFF);
  lv_obj_update_layout(pageStrip);
  bindPageUi(active);
  renderCurrentPage();
  lv_obj_update_layout(pageUi[active].root);
  configurePageStripDirections();
  pendingUiRefresh = false;
  pageStripRebuildPending = false;
  endUiMutation();

  // Cleaning and rebuilding a transparent content layer invalidates several
  // overlapping regions. Submit one final complete frame only after every
  // replacement object exists, instead of allowing the old top/bottom bands
  // to remain around an undrawn content region.
  lv_obj_invalidate(lv_scr_act());
  lv_refr_now(nullptr);
  refreshPageSnapshotsNow();

  lv_area_t tileArea;
  lv_obj_get_coords(pageUi[active].tile, &tileArea);
  Serial.printf("Page strip ready: page=%u count=%u scroll=%d tile=(%d,%d)-(%d,%d) top=%u content=%u heap=%lu psram=%lu\n",
                currentPage, pageCount,
                (int)lv_obj_get_scroll_x(pageStrip),
                tileArea.x1, tileArea.y1, tileArea.x2, tileArea.y2,
                (unsigned)lv_obj_get_child_cnt(topBar),
                (unsigned)lv_obj_get_child_cnt(content),
                (unsigned long)ESP.getFreeHeap(), (unsigned long)ESP.getFreePsram());
}
