#pragma once

#include <Arduino.h>

extern volatile bool pendingUiRefresh;

void rebuildPages();
void configureContent(int y, int height, bool transparent);
void renderCurrentPage();
void bindPageUi(uint8_t index);
void renderAllPageSlots();
