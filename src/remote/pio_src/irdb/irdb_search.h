#pragma once

#include <Arduino.h>

static const uint8_t IRDB_SEARCH_MAX_RESULTS = 25;

String normalizedSearchText(String value);
void handleIrdbSearch();
void handleIrdbDetail();
