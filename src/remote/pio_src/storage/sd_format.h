#pragma once

#include <Arduino.h>

bool formatSdCard(bool onlyIfUnreadable, bool &formatted, String &error);
