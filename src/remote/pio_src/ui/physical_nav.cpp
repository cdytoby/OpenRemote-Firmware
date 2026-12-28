#include "ui/physical_nav.h"

#include <Arduino.h>
#include <lvgl.h>

#include "model/runtime_pages.h"
#include "ui/basic_controls.h"
#include "ui/page_strip.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"

// ---------------------------------------------------------------------------
// Physical-button Settings navigation. Holding Stop+Forward together jumps
// straight into Settings and locks touch out; while the Settings page is on
// screen (however it was reached - the combo, or a normal touch tap), the
// D-pad/OK/Back/Menu/Return buttons navigate it and no physical button
// starts a new IR/BLE/RF command. See serviceKeypad() for the actual key
// handling and the 3.10 changelog entry for the full design.
// ---------------------------------------------------------------------------
bool physicalNavTouchLocked = false;

// Hides the focus outline after 2s of no physical button activity, so it
// doesn't sit there distracting when the remote isn't actively being
// navigated - see servicePhysicalNavIdleHide().
static const uint32_t PHYSICAL_NAV_IDLE_HIDE_MS = 2000UL;
unsigned long physicalNavLastKeyMs = 0;
static bool physicalNavOutlineHidden = false;
lv_group_t *physicalNavGroup = nullptr;

// A modal (currently just the reboot confirmation msgbox) swaps
// physicalNavInputDevice onto this separate group while it's open, instead
// of adding its buttons to physicalNavGroup alongside the page underneath -
// otherwise D-pad Up/Down would cycle through both the modal and the
// settings rows behind it at once. Swapped back on close.
lv_group_t *physicalNavModalGroup = nullptr;
lv_indev_drv_t physicalNavDrv;
lv_indev_t *physicalNavInputDevice = nullptr;
uint32_t physicalNavCurrentKey = 0;
lv_obj_t *physicalNavRegisteredObjs[PHYSICAL_NAV_MAX_REGISTERED];
uint8_t physicalNavRegisteredCount = 0;
int16_t physicalNavPendingRefocusIndex = -1;
lv_coord_t physicalNavPendingScrollY = 0;
bool physicalNavPendingScrollValid = false;
SettingsView physicalNavLastRenderedView = SETTINGS_UNLOCK;
bool physicalNavCurrentPressed = false;
static lv_style_t physicalNavFocusStyle;
static bool physicalNavFocusStyleReady = false;

// LVGL's default theme focus outline turned out to be invisible in practice
// here - makeOmoteRow()'s row calls lv_obj_remove_style_all() (stripping
// the theme's focus styling along with everything else), and even on
// makeSettingRow()'s row it wasn't noticeably visible against this panel
// styling. An explicit outline, applied to every object added to
// physicalNavGroup, replaces relying on the theme default. Same accent
// colour already used for the device picker modal's borders, so
// it reads as "this app's highlight colour" rather than a new one.
static void ensurePhysicalNavFocusStyle() {
  if (physicalNavFocusStyleReady) return;
  lv_style_init(&physicalNavFocusStyle);
  lv_style_set_outline_width(&physicalNavFocusStyle, 3);
  // 255,69,58 - the same red (#ff453a) WebConfig already uses as its
  // system red accent, reused here rather than inventing a new one.
  lv_style_set_outline_color(&physicalNavFocusStyle, lvRgb(255, 69, 58));
  lv_style_set_outline_opa(&physicalNavFocusStyle, LV_OPA_COVER);
  lv_style_set_outline_pad(&physicalNavFocusStyle, 1);
  physicalNavFocusStyleReady = true;
}

void addPhysicalNavFocusable(lv_obj_t *obj) {
  if (!physicalNavGroup || !obj) return;
  ensurePhysicalNavFocusStyle();
  // LVGL's default theme (lv_theme_default_init, blue primary colour - see
  // styleOmoteSwitch()'s own comment on that) applies its own built-in blue
  // LV_STATE_FOCUSED outline to switches/sliders on LV_PART_INDICATOR, a
  // different part than the LV_PART_MAIN this style targets by default -
  // both were rendering at once, and the theme's blue one was the visible
  // result. Applying the same style to both parts guarantees red wins on
  // whichever one the theme happened to use, on every widget type, without
  // needing to know which part that is for each one.
  lv_obj_add_style(obj, &physicalNavFocusStyle, LV_STATE_FOCUSED);
  lv_obj_add_style(obj, &physicalNavFocusStyle, LV_PART_INDICATOR | LV_STATE_FOCUSED);
  lv_group_add_obj(physicalNavGroup, obj);
  if (physicalNavRegisteredCount < PHYSICAL_NAV_MAX_REGISTERED) {
    physicalNavRegisteredObjs[physicalNavRegisteredCount++] = obj;
  }
}

// The visible focus outline (3.11) was still no help once the focused row
// scrolled off the bottom of the settings list - LVGL does not auto-scroll
// a newly-focused object into view on its own. lv_group_set_focus_cb()
// fires on every focus change (D-pad Up/Down, and the initial auto-focus
// when a screen's rows are first added to the group), so this is the one
// place that needs to handle it rather than doing it inline wherever focus
// might change. "Recursive" because a row sits inside a card inside the
// scrollable content panel on the Omote menu style - one level of
// scroll-into-view isn't enough there.
static lv_obj_t *physicalNavBreatheTarget = nullptr;

static void physicalNavBreatheAnimExec(void *obj, int32_t value) {
  lv_obj_set_style_outline_width((lv_obj_t *)obj, value, LV_PART_MAIN | LV_STATE_FOCUSED);
  lv_obj_set_style_outline_width((lv_obj_t *)obj, value, LV_PART_INDICATOR | LV_STATE_FOCUSED);
}

// A local style (set directly on the object) always wins over the shared
// physicalNavFocusStyle's fixed 3px outline, so this animates smoothly
// without fighting it. Stopped and reset on the previous target before
// switching so a row navigated away from doesn't keep mid-breath.
static void physicalNavStartBreathing(lv_obj_t *obj) {
  if (physicalNavBreatheTarget && physicalNavBreatheTarget != obj) {
    lv_anim_del(physicalNavBreatheTarget, physicalNavBreatheAnimExec);
    lv_obj_set_style_outline_width(physicalNavBreatheTarget, 3, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(physicalNavBreatheTarget, 3, LV_PART_INDICATOR | LV_STATE_FOCUSED);
  }
  physicalNavBreatheTarget = obj;
  if (!obj) return;
  lv_anim_t animation;
  lv_anim_init(&animation);
  lv_anim_set_var(&animation, obj);
  lv_anim_set_exec_cb(&animation, physicalNavBreatheAnimExec);
  lv_anim_set_values(&animation, 2, 6);
  lv_anim_set_time(&animation, 900);
  lv_anim_set_playback_time(&animation, 900);
  lv_anim_set_repeat_count(&animation, LV_ANIM_REPEAT_INFINITE);
  lv_anim_set_path_cb(&animation, lv_anim_path_ease_in_out);
  lv_anim_start(&animation);
}

// Stops and forgets any breathing animation - called before the group it
// was running against gets cleared (renderSettingsPage()), since the
// animation's target object is about to be deleted and a dangling pointer
// here would be a use-after-free the next time the anim ticks.
void physicalNavStopBreathing() {
  if (!physicalNavBreatheTarget) return;
  lv_anim_del(physicalNavBreatheTarget, physicalNavBreatheAnimExec);
  physicalNavBreatheTarget = nullptr;
}

// Called every loop() tick. Hides the outline (zero width, animation
// stopped) once physicalNavLastKeyMs is more than 2s old, and brings it
// straight back - by simply restarting the breathing animation, which sets
// both parts' width again - the moment a physical button is pressed.
void servicePhysicalNavIdleHide(unsigned long now) {
  if (!physicalNavBreatheTarget) return;
  bool shouldHide = (uint32_t)(now - physicalNavLastKeyMs) >= PHYSICAL_NAV_IDLE_HIDE_MS;
  if (shouldHide && !physicalNavOutlineHidden) {
    physicalNavOutlineHidden = true;
    lv_anim_del(physicalNavBreatheTarget, physicalNavBreatheAnimExec);
    lv_obj_set_style_outline_width(physicalNavBreatheTarget, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
    lv_obj_set_style_outline_width(physicalNavBreatheTarget, 0, LV_PART_INDICATOR | LV_STATE_FOCUSED);
  } else if (!shouldHide && physicalNavOutlineHidden) {
    physicalNavOutlineHidden = false;
    physicalNavStartBreathing(physicalNavBreatheTarget);
  }
}

void physicalNavFocusChanged(lv_group_t *group) {
  lv_obj_t *focused = lv_group_get_focused(group);
  if (focused) lv_obj_scroll_to_view_recursive(focused, LV_ANIM_ON);
  // Focus changes for two very different reasons: real D-pad/OK use (should
  // show the outline), and LVGL's own automatic first-row focus the moment a
  // screen's rows are registered into the group - which fires just as much
  // when Settings was reached by touch tap/swipe as by the physical combo,
  // and must NOT show the outline. physicalNavLastKeyMs is only ever touched
  // by an actual physical button press (see serviceKeypad()), so recency of
  // that is what decides it, not merely "a settings screen is showing".
  if ((uint32_t)(millis() - physicalNavLastKeyMs) < PHYSICAL_NAV_IDLE_HIDE_MS) {
    physicalNavOutlineHidden = false;
    physicalNavStartBreathing(focused);
  } else {
    physicalNavOutlineHidden = true;
    physicalNavBreatheTarget = focused;
    if (focused) {
      lv_obj_set_style_outline_width(focused, 0, LV_PART_MAIN | LV_STATE_FOCUSED);
      lv_obj_set_style_outline_width(focused, 0, LV_PART_INDICATOR | LV_STATE_FOCUSED);
    }
  }
}

// LVGL 8's lv_msgbox has no public accessor for its internal button matrix
// (mbox->btns is a private struct field), so it's found the same way the
// widget itself would report its own children's types.
lv_obj_t *findMsgboxButtonMatrix(lv_obj_t *msgbox) {
  if (!msgbox) return nullptr;
  uint32_t childCount = lv_obj_get_child_cnt(msgbox);
  for (uint32_t i = 0; i < childCount; i++) {
    lv_obj_t *child = lv_obj_get_child(msgbox, i);
    if (lv_obj_check_type(child, &lv_btnmatrix_class)) return child;
  }
  return nullptr;
}

// LVGL's keypad indev only ever moves group focus on LV_KEY_NEXT/LV_KEY_PREV
// (see indev_keypad_proc in lv_indev.c) - every other key, including
// LV_KEY_UP/DOWN, goes straight to lv_group_send_data() -> the focused
// object's LV_EVENT_KEY handler and never touches focus at all. D-pad
// Up/Down were mapped to NEXT/PREV so ordinary row-to-row movement works,
// which meant they could never reach an open dropdown's own LV_KEY_UP/DOWN
// handling (lv_dropdown.c moves its highlighted option on exactly those
// keys) - focus just moved to the next row instead, closing the dropdown
// as a side effect. This checks whether the currently focused object is a
// dropdown that's actually open right now, and only then sends true
// LV_KEY_UP/DOWN instead of NEXT/PREV, so the same D-pad Up/Down still
// scrolls between rows everywhere else.
bool physicalNavFocusedDropdownOpen() {
  if (!physicalNavGroup) return false;
  lv_obj_t *focused = lv_group_get_focused(physicalNavGroup);
  if (!focused || !lv_obj_check_type(focused, &lv_dropdown_class)) return false;
  return lv_dropdown_is_open(focused);
}

// D-pad Left/Right were sent to the focused widget unconditionally (like
// Up/Down originally were - see 3.14's fix for the same problem with
// dropdowns). That is correct for a slider, which has its own LV_EVENT_KEY
// handling for exactly those keys, but a plain object like the Soft/Hard
// reboot buttons has no built-in meaning for LEFT/RIGHT at all - pressing
// them on a focused button did nothing, which is what "can't move the
// chooser from softboot to hardboot" was: those two sit side by side, so
// LEFT/RIGHT was the natural thing to try, and it was silently a no-op.
// Only a slider (or an open dropdown, handled separately above) actually
// wants LEFT/RIGHT for itself; everywhere else it now falls back to being
// a second way to move between rows, same as Up/Down already does.
bool physicalNavFocusedWantsLeftRight() {
  if (physicalNavFocusedDropdownOpen()) return true;
  if (!physicalNavGroup) return false;
  lv_obj_t *focused = lv_group_get_focused(physicalNavGroup);
  return focused && lv_obj_check_type(focused, &lv_slider_class);
}

// Jumps straight to Settings > Wi-Fi Config from anywhere else in the app -
// Settings is always pages[0] (see rebuildPages()), so this just points
// currentPage/pageUi at it directly (LV_ANIM_OFF - no slide, since this is
// meant to load instantly) and lets openSettingsView()'s own
// pendingUiRefresh flag render the QR page once currentPage is correct.
// Same instant jump as jumpToWebConfigQr() below, to any settings view.
void jumpToSettingsView(SettingsView view) {
  openSettingsView(view);
  currentPage = 0;
  bindPageUi(currentPage);
  if (pageStrip) lv_obj_set_tile(pageStrip, pageUi[currentPage].tile, LV_ANIM_OFF);
  configurePageStripDirections();
}

void jumpToWebConfigQr(lv_event_t *e) {
  Serial.println("jumpToWebConfigQr: button tapped");
  openSettingsView(SETTINGS_WIFI_QR);
  currentPage = 0;
  bindPageUi(currentPage);
  if (pageStrip) lv_obj_set_tile(pageStrip, pageUi[currentPage].tile, LV_ANIM_OFF);
  configurePageStripDirections();
}

bool physicalSettingsPageActive() {
  return pages[currentPage].kind == PAGE_REMOTE_SETTINGS;
}

// Same instant-jump shape as jumpToWebConfigQr() above, triggered by the
// Stop+Forward physical combo instead of a touch event. Also locks touch out
// - see lvTouchRead()'s physicalNavTouchLocked check - until
// exitPhysicalSettingsNav() (the physical Return button) restores it.
void enterPhysicalSettingsNav() {
  Serial.println("Physical Settings nav: Stop+Forward combo, entering");
  openSettingsView(SETTINGS_HOME);
  currentPage = 0;
  bindPageUi(currentPage);
  if (pageStrip) lv_obj_set_tile(pageStrip, pageUi[currentPage].tile, LV_ANIM_OFF);
  configurePageStripDirections();
  physicalNavTouchLocked = true;
}

// The physical Return button - leaves Settings entirely for the Activities
// landing page, mirroring what a swipe away from Settings already does in
// servicePageStripChange() (backToSettings() first, for its Wi-Fi/QR
// cleanup, then the page switch), rather than a second copy of that cleanup.
void exitPhysicalSettingsNav() {
  Serial.println("Physical Settings nav: Return, exiting to Activities");
  backToSettings(nullptr);
  currentPage = min((uint8_t)1, (uint8_t)(pageCount - 1));
  bindPageUi(currentPage);
  if (pageStrip) lv_obj_set_tile(pageStrip, pageUi[currentPage].tile, LV_ANIM_OFF);
  configurePageStripDirections();
  physicalNavTouchLocked = false;
}

void physicalNavReadCb(lv_indev_drv_t *drv, lv_indev_data_t *data) {
  data->key = physicalNavCurrentKey;
  data->state = physicalNavCurrentPressed ? LV_INDEV_STATE_PR : LV_INDEV_STATE_REL;
}
