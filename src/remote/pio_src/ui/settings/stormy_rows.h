#pragma once

#include <Arduino.h>
#include <lvgl.h>

void styleStormySwitch(lv_obj_t *sw);
void styleStormySlider(lv_obj_t *sl);
void styleStormyDropdown(lv_obj_t *dropdown);
void applyStormyBackground();
lv_obj_t *makeStormyCard(lv_obj_t *parent, int y, int height);
void makeStormyDivider(lv_obj_t *card, int y);
void makeStormySection(lv_obj_t *parent, const char *text, int y);
lv_obj_t *makeStormyRowEx(lv_obj_t *card, const char *name, const char *sub,
                          const char *value, int y, int height, bool *switchTarget,
                          lv_event_cb_t clickCallback, lv_obj_t **nameLabelOut,
                          lv_obj_t **subLabelOut);
lv_obj_t *makeStormyRow(lv_obj_t *card, const char *name, const char *sub,
                        const char *value, int y, int height, bool *switchTarget,
                        lv_event_cb_t clickCallback);
lv_obj_t *makeStormyDropdownRow(lv_obj_t *card, const char *name, int y, int height,
                                int dropdownWidth);
