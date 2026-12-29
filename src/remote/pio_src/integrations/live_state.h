#pragma once

#include <Arduino.h>

/*
  Last known value of everything being watched, whatever reported it.

  Keyed by a plain string: an MQTT topic and a Home Assistant entity id are
  both unique names for "the thing this tile is about", so one cache serves
  both and the tile code never has to care which integration filled it in.

  Small and fixed: a page can only show so many live tiles, and an unbounded
  cache on a device with no way to evict it is a slow leak.
*/
struct LiveStateEntry {
  char topic[96];
  char value[48];
  bool valid;
};

static const uint8_t MAX_LIVE_STATES = 16;

extern LiveStateEntry liveStates[MAX_LIVE_STATES];
extern volatile uint8_t liveStateCount;
extern volatile bool liveStateDirty;

const char *liveStateFor(const char *topic);
void setLiveState(const char *topic, const char *value);
