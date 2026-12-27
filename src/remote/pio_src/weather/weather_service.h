#pragma once

#include <Arduino.h>

struct WeatherReading {
  bool valid;
  uint32_t fetchedAtMs;
  float temperatureC;
  float highC;
  float lowC;
  bool rangeValid;
  int16_t code;          // WMO weather code, -1 when unknown
  char condition[24];
  /*
    Whether this reading came off the network during this run rather than out
    of storage at boot. Not persisted, and only used to decide whether the
    slot-adoption grace below applies: a restored reading has a fetchedAtMs
    from a previous run, which says nothing about how long ago "now" was.
  */
  bool fetchedThisSession;
};

extern WeatherReading weatherReading;
extern uint32_t weatherNextAttemptMs;
extern bool weatherWidgetPlaced;
extern bool weatherFetchWanted;
extern bool weatherOwnsRadio;

void loadWeatherReading();
void serviceWeatherWidget(uint32_t now);
