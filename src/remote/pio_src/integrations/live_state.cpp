#include "integrations/live_state.h"

#include <Arduino.h>

LiveStateEntry liveStates[MAX_LIVE_STATES];
volatile uint8_t liveStateCount = 0;
volatile bool liveStateDirty = false;

const char *liveStateFor(const char *topic) {
  if (!topic || !topic[0]) return nullptr;
  for (uint8_t i = 0; i < liveStateCount; i++) {
    if (liveStates[i].valid && strcmp(liveStates[i].topic, topic) == 0) {
      return liveStates[i].value;
    }
  }
  return nullptr;
}

void setLiveState(const char *topic, const char *value) {
  if (!topic || !topic[0]) return;
  for (uint8_t i = 0; i < liveStateCount; i++) {
    if (strcmp(liveStates[i].topic, topic) != 0) continue;
    if (strcmp(liveStates[i].value, value ? value : "") == 0) return;
    strlcpy(liveStates[i].value, value ? value : "", sizeof(liveStates[i].value));
    liveStates[i].valid = true;
    liveStateDirty = true;
    return;
  }
  if (liveStateCount >= MAX_LIVE_STATES) return;
  LiveStateEntry &entry = liveStates[liveStateCount];
  strlcpy(entry.topic, topic, sizeof(entry.topic));
  strlcpy(entry.value, value ? value : "", sizeof(entry.value));
  entry.valid = true;
  liveStateCount = liveStateCount + 1;   // last: the loop reads while the network task writes
  liveStateDirty = true;
}
