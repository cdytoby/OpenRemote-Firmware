#pragma once

#include <Arduino.h>
#include <lvgl.h>

#include "ui/settings/settings_navigation.h"

// Tracks every object addPhysicalNavFocusable() has registered on the
// current screen, in registration order, so a same-screen rebuild (a
// switch toggling, a slider moving - anything
// that calls renderSettingsPage() again for the SAME settingsView) can
// restore which one was focused and how far the page had scrolled,
// instead of every rebuild snapping back to the first row and the top of
// the screen. Only restored when settingsView matches
// physicalNavLastRenderedView - a genuine navigation to a different
// screen starts fresh at the top as normal.
static const uint8_t PHYSICAL_NAV_MAX_REGISTERED = 64;

extern bool physicalNavTouchLocked;
extern unsigned long physicalNavLastKeyMs;
extern lv_group_t *physicalNavGroup;
extern lv_group_t *physicalNavModalGroup;
extern lv_indev_drv_t physicalNavDrv;
extern lv_indev_t *physicalNavInputDevice;
extern uint32_t physicalNavCurrentKey;
extern lv_obj_t *physicalNavRegisteredObjs[PHYSICAL_NAV_MAX_REGISTERED];
extern uint8_t physicalNavRegisteredCount;
extern int16_t physicalNavPendingRefocusIndex;
extern lv_coord_t physicalNavPendingScrollY;
extern bool physicalNavPendingScrollValid;
extern SettingsView physicalNavLastRenderedView;
extern bool physicalNavCurrentPressed;

void addPhysicalNavFocusable(lv_obj_t *obj);
void physicalNavStopBreathing();
void servicePhysicalNavIdleHide(unsigned long now);
void physicalNavFocusChanged(lv_group_t *group);
lv_obj_t *findMsgboxButtonMatrix(lv_obj_t *msgbox);
bool physicalNavFocusedDropdownOpen();
bool physicalNavFocusedWantsLeftRight();
void jumpToSettingsView(SettingsView view);
void jumpToWebConfigQr(lv_event_t *e);
bool physicalSettingsPageActive();
void enterPhysicalSettingsNav();
void exitPhysicalSettingsNav();
void physicalNavReadCb(lv_indev_drv_t *drv, lv_indev_data_t *data);
