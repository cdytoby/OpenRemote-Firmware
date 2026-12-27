#pragma once

#include <Arduino.h>
#include <lvgl.h>

/*
  A tile watching an MQTT topic. The pointers are into the runtime model's own
  strings, which live exactly as long as the tiles do - both are torn down
  together when a page is rebuilt.
*/
struct LiveTileBinding {
  lv_obj_t *valueLabel;
  const char *key;        // MQTT topic, or Home Assistant entity id
  const char *onValue;
};

static const uint8_t MAX_LIVE_TILES = 16;

extern LiveTileBinding liveTileBindings[MAX_LIVE_TILES];
extern uint8_t liveTileBindingCount;

void applyLiveTileState(const LiveTileBinding &binding);
void refreshLiveTiles();
