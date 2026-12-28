#include "ui/page_ui.h"

#include <Arduino.h>
#include <lvgl.h>

lv_obj_t *screenRoot = nullptr;
lv_obj_t *wallpaper = nullptr;
lv_obj_t *topBar = nullptr;
lv_obj_t *content = nullptr;
static lv_obj_t *dots = nullptr;

PageUi pageUi[PAGE_SLOT_COUNT];

PageUi *boundPageUi = nullptr;
lv_obj_t *uiRoot = nullptr;
