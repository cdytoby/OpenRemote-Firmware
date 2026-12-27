#include "widgets/widget_clock.h"

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_cells.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_text.h"

/* The time and date on its own large tile, or filling the expanded view. */
void buildWidgetClockFace(WidgetInstance &instance, lv_obj_t *parent,
                          int width, int height, bool expanded) {
  // The expanded view keeps its bottom line for "Tap to close".
  lv_obj_t *stack = makeWidgetFlex(parent, LV_FLEX_FLOW_COLUMN, LV_FLEX_ALIGN_CENTER,
                                   LV_FLEX_ALIGN_CENTER, expanded ? 8 : 0);
  lv_obj_set_size(stack, width, expanded ? height - 28 : height);
  makeWidgetTime(instance, stack, &lv_font_montserrat_48,
                 expanded ? &lv_font_montserrat_20 : &lv_font_montserrat_16);
  // 16px rather than 18: "Wednesday 16 September" has to fit the full width.
  instance.secondary = makeWidgetLabel(stack, "", 0, 0,
    expanded ? &lv_font_montserrat_16 : &lv_font_montserrat_14, widgetMutedColour(),
    width - 16, LV_TEXT_ALIGN_CENTER);
  if (widgetBuildDateFirst) lv_obj_move_to_index(instance.secondary, 0);
}
