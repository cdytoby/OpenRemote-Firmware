#include "widgets/widget_instance.h"

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_settings.h"

WidgetInstance widgetInstances[MAX_LIVE_WIDGETS];
uint8_t widgetInstanceCount = 0;

void initWidgetInstance(WidgetInstance &instance, lv_obj_t *parent, uint8_t kind,
                        int width, int height, bool expanded) {
  memset(&instance, 0, sizeof(instance));
  instance.card = parent;
  instance.tile = parent;
  instance.kind = kind;
  instance.ownerKind = kind;
  instance.custom = WIDGET_NO_CUSTOM;
  instance.batteryStatistic = widgetSettings.batteryStatistic;
  instance.expanded = expanded;
  instance.glyphCode = -32768;
  instance.faceWidth = width;
  instance.faceHeight = height;
}
