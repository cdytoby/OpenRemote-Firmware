#include "ui/live_tiles.h"

#include <Arduino.h>
#include <lvgl.h>
#include <strings.h>

#include "integrations/live_state.h"
#include "ui/basic_controls.h"
#include "ui/page_snapshots.h"

LiveTileBinding liveTileBindings[MAX_LIVE_TILES];
uint8_t liveTileBindingCount = 0;

void applyLiveTileState(const LiveTileBinding &binding) {
  if (!binding.valueLabel || !lv_obj_is_valid(binding.valueLabel)) return;
  const char *value = liveStateFor(binding.key);
  // "--" rather than blank: nothing heard yet is a different thing from a
  // topic whose value really is empty, and the user can tell them apart.
  lv_label_set_text(binding.valueLabel, value && value[0] ? value : "--");
  bool on = value && binding.onValue && binding.onValue[0] &&
            strcasecmp(value, binding.onValue) == 0;
  lv_obj_set_style_text_color(binding.valueLabel,
                              on ? lvRgb(48, 209, 88) : lvRgb(150, 165, 182), 0);
}

void refreshLiveTiles() {
  // A tile's state text or colour changes, maybe off screen where no
  // invalidation is reported. Retake soon; meanwhile the old picture differs
  // by one tile at most.
  pageSnapshotsMarkStale();
  for (uint8_t i = 0; i < liveTileBindingCount; i++) applyLiveTileState(liveTileBindings[i]);
}
