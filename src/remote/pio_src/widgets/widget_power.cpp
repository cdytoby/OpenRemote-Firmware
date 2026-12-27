#include "widgets/widget_power.h"

#include <Arduino.h>
#include <lvgl.h>

#include "settings/settings_scheduler.h"
#include "widgets/power_widget.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_settings.h"

uint8_t resolvedPowerRange(uint8_t kind, uint8_t custom) {
  if (kind == WIDGET_CUSTOM && custom < customWidgetCount &&
      customWidgets[custom].powerRange < POWER_RANGE_COUNT) {
    return customWidgets[custom].powerRange;
  }
  return widgetSettings.powerRange < POWER_RANGE_COUNT ? widgetSettings.powerRange
                                                       : POWER_RANGE_DEFAULT;
}

/*
  The full-screen menu's history length is kept (6.07): it becomes the
  widget's own setting - the Power widget's, or the custom widget's it sits
  in - so the tile behind it, the next full-screen view and the next boot
  all show it, and saveWidgetRanges() writes it where WebConfig reads it.
*/
void powerRangeChosenOnLcd(PowerWidgetUi *ui) {
  if (!ui) return;
  uint8_t range = ui->model.range;
  if (ui->owner < customWidgetCount) customWidgets[ui->owner].powerRange = range;
  else widgetSettings.powerRange = range;
  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    PowerWidgetUi *other = widgetInstances[i].power;
    if (!other || other == ui || other->owner != ui->owner ||
        !widgetInstances[i].card || !lv_obj_is_valid(widgetInstances[i].card)) continue;
    other->model.range = range;
    refreshPowerWidget(other);
  }
  Serial.printf("Power widget: history %s saved\n", POWER_RANGE_NAME[range % POWER_RANGE_COUNT]);
  settingsSaveAtMs = millis() + 600UL;
  widgetRangesSavePending = true;
}
