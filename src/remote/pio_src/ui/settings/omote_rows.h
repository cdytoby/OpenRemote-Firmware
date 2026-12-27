#pragma once

#include <Arduino.h>
#include <lvgl.h>

lv_obj_t *makeOmoteCard(lv_obj_t *parent, int y, int height);
void makeOmoteDivider(lv_obj_t *card, int y);
lv_obj_t *makeOmoteRow(lv_obj_t *card, const char *name, const char *value, int y, int height,
                       bool *switchTarget, lv_event_cb_t clickCallback = nullptr,
                       lv_obj_t **nameLabelOut = nullptr, lv_obj_t **subLabelOut = nullptr);
lv_obj_t *makeOmoteDropdownRow(lv_obj_t *card, const char *name, int y, int height, int dropdownWidth = 112);
