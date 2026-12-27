#include "model/runtime_pages.h"

#include <Arduino.h>

RuntimePage pages[4];
uint8_t pageCount = 2;
uint8_t currentPage = 1;
uint8_t deviceReturnPage = 1;
