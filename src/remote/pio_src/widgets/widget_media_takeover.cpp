#include "widgets/widget_media_takeover.h"

#include <Arduino.h>
#include <lvgl.h>

#include "power/display_sleep.h"
#include "widgets/widget_fullscreen.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_media.h"
#include "widgets/widget_settings.h"

static char mediaLastAutoExpandedTitle[128] = "";

void autoExpandPlayingMedia() {
  if (!nowPlaying.valid) {
    // A later replay of the same title is a new playback session.
    mediaLastAutoExpandedTitle[0] = '\0';
    return;
  }
  if (!widgetSettings.mediaAutoExpand || !nowPlaying.playing ||
      !nowPlaying.title[0] || widgetExpandedOverlay || displaySleeping ||
      strcmp(mediaLastAutoExpandedTitle, nowPlaying.title) == 0) return;

  for (uint8_t i = 0; i < widgetInstanceCount; i++) {
    WidgetInstance &instance = widgetInstances[i];
    if (instance.kind != WIDGET_MEDIA || !instance.card ||
        !lv_obj_is_valid(instance.card)) continue;
    // Remember only after an actual expansion. If metadata arrived while the
    // widget was not on the current page, opening that page can still expand
    // the title after its wake request returns.
    strlcpy(mediaLastAutoExpandedTitle, nowPlaying.title,
            sizeof(mediaLastAutoExpandedTitle));
    // The whole widget the media sits in, which for a custom widget is more
    // than the media cell itself.
    openWidgetFullScreen(instance.tile ? instance.tile : instance.card,
                         instance.ownerKind, instance.custom);
    return;
  }
}
