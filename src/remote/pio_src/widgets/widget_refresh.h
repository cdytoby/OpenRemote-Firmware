#pragma once

#include <Arduino.h>

#include "widgets/widget_instance.h"

void refreshWidgetInstance(WidgetInstance &instance);
void serviceWidgets(uint32_t now);
