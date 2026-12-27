#pragma once

#include <Arduino.h>
#include <lvgl.h>

void switchEvent(lv_event_t *e);
lv_obj_t *makeSettingRow(const char *name, const char *sub, int y, bool *switchTarget,
                         lv_event_cb_t clickCallback = nullptr,
                         lv_obj_t **nameLabelOut = nullptr,
                         lv_obj_t **subLabelOut = nullptr);
