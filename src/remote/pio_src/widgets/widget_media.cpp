#include "widgets/widget_media.h"

#include <Arduino.h>
#include <lvgl.h>

#include "model/device.h"
#include "model/device_lookup.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "ui/basic_controls.h"
#include "ui/navigation.h"
#include "widgets/media_art.h"
#include "widgets/widget_instance.h"
#include "widgets/widget_settings.h"
#include "widgets/widget_text.h"

NowPlaying nowPlaying = { false, false, "", "", "", 0, 0, 0, "" };

volatile bool nowPlayingDirty = false;

// Only a widget that is nothing but media can hide itself.
bool widgetIsMediaOnly(uint8_t kind, uint8_t custom) {
  if (kind == WIDGET_MEDIA) return true;
  return kind == WIDGET_CUSTOM && custom < customWidgetCount &&
         customWidgets[custom].elementCount == 1 &&
         customWidgets[custom].elements[0] == WIDGET_MEDIA;
}

bool widgetMediaIsYoutube() {
  return nowPlaying.valid &&
    (strcasestr(nowPlaying.source, "youtube") ||
     strcasestr(nowPlaying.source, "smarttube"));
}

/*
  Where playback has reached right now. The player tells us a position and we
  record when that was true, so the bar can be advanced from the local clock
  instead of asking again every second. Clamped to the duration so a stale
  record cannot run the bar off the end.
*/
uint32_t widgetMediaPosition() {
  if (!nowPlaying.valid) return 0;
  uint32_t position = nowPlaying.position;
  if (nowPlaying.playing && nowPlaying.positionAtMs) {
    position += (uint32_t)((millis() - nowPlaying.positionAtMs) / 1000UL);
  }
  if (nowPlaying.duration && position > nowPlaying.duration) position = nowPlaying.duration;
  return position;
}

/*
  Which player a Media widget is reporting on.

  The point of the widget is that it follows the page rather than carrying a
  device of its own: dropped on a Chromecast page it reports the Chromecast,
  and on an Apple TV page the Apple TV, with no per-copy configuration. Only
  someone who explicitly wants one fixed player sets it in WebConfig.

  On an activity page there can be several devices in the activity, so a
  transport that implies a media player wins over one that does not - an
  activity that dims a light and starts a Chromecast should report the
  Chromecast.
*/
Device *widgetMediaDevice() {
  if (widgetSettings.mediaUseNamedDevice && widgetSettings.mediaDeviceId[0]) {
    return findRuntimeDevice(widgetSettings.mediaDeviceId);
  }
  if (pages[currentPage].kind == PAGE_DEVICE && activeDevice >= 0 &&
      activeDevice < (int)DEVICE_COUNT) {
    return &devices[activeDevice];
  }
  if (pages[currentPage].kind == PAGE_ACTIVITY && activeActivity >= 0) {
    uint32_t mask = activities[activeActivity].deviceMask;
    Device *fallback = nullptr;
    for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
      if (!(mask & (1UL << i))) continue;
      if (!fallback) fallback = &devices[i];
      // BLE is how this remote drives an Android TV / Chromecast, so it is
      // the strongest hint available that a device plays something.
      if (strcasestr(devices[i].transport, "ble") ||
          strcasestr(devices[i].name, "chromecast") ||
          strcasestr(devices[i].name, "apple tv") ||
          strcasestr(devices[i].name, "google tv")) {
        return &devices[i];
      }
    }
    return fallback;
  }
  return nullptr;
}

/* ---------------------------------------------------------------- media */
static void widgetMediaArtworkSize(bool expanded, int &width, int &height) {
  height = expanded ? 126 : 66;
  width = height;
  if (!mediaArtPixels || !mediaArtDescriptor.header.w ||
      mediaArtDescriptor.header.h <= mediaArtDescriptor.header.w) return;
  width = max(1, (int)(((uint32_t)height * mediaArtDescriptor.header.w +
                        mediaArtDescriptor.header.h / 2U) /
                       mediaArtDescriptor.header.h));
}

void applyWidgetMediaLayout(WidgetInstance &instance, bool showVisual) {
  if (!instance.card || !lv_obj_is_valid(instance.card)) return;

  const bool expanded = instance.expanded;
  const int width = instance.faceWidth;
  const int height = instance.faceHeight;
  const int pad = expanded ? 14 : 8;
  int artWidth = 0;
  int artHeight = 0;
  widgetMediaArtworkSize(expanded, artWidth, artHeight);
  const int artX = expanded ? (width - artWidth) / 2 : pad;
  const int artY = expanded ? pad : (height - artHeight) / 2;

  if (instance.mediaArtBox && lv_obj_is_valid(instance.mediaArtBox)) {
    lv_obj_set_pos(instance.mediaArtBox, artX, artY);
    lv_obj_set_size(instance.mediaArtBox, artWidth, artHeight);
    if (showVisual) lv_obj_clear_flag(instance.mediaArtBox, LV_OBJ_FLAG_HIDDEN);
    else lv_obj_add_flag(instance.mediaArtBox, LV_OBJ_FLAG_HIDDEN);
  }
  if (instance.mediaArt && lv_obj_is_valid(instance.mediaArt) &&
      mediaArtDescriptor.header.h) {
    lv_img_set_zoom(instance.mediaArt,
                    (uint16_t)((uint32_t)artHeight * 256UL /
                               mediaArtDescriptor.header.h));
    lv_obj_center(instance.mediaArt);
  }

  int textX = showVisual && !expanded ? pad + artWidth + 10 : pad;
  int textWidth = width - textX - pad;
  int textY = showVisual
    ? (expanded ? pad + artHeight + 12 : artY + 2)
    : (expanded ? 42 : 12);
  lv_text_align_t align = expanded ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT;
  const lv_font_t *primaryFont = showVisual
    ? (expanded ? &lv_font_montserrat_20 : &lv_font_montserrat_16)
    : (expanded ? &lv_font_montserrat_24 : &lv_font_montserrat_20);
  const lv_font_t *secondaryFont = showVisual
    ? &lv_font_montserrat_12
    : (expanded ? &lv_font_montserrat_16 : &lv_font_montserrat_14);

  if (instance.primary && lv_obj_is_valid(instance.primary)) {
    lv_obj_set_pos(instance.primary, textX, textY);
    lv_obj_set_width(instance.primary, textWidth);
    lv_obj_set_height(instance.primary, lv_font_get_line_height(primaryFont));
    lv_obj_set_style_text_font(instance.primary, primaryFont, 0);
    lv_obj_set_style_text_align(instance.primary, align, 0);
  }
  int secondaryY = textY + (showVisual ? (expanded ? 28 : 21)
                                      : (expanded ? 36 : 25));
  if (instance.secondary && lv_obj_is_valid(instance.secondary)) {
    lv_obj_set_pos(instance.secondary, textX, secondaryY);
    lv_obj_set_width(instance.secondary, textWidth);
    lv_obj_set_height(instance.secondary, lv_font_get_line_height(secondaryFont));
    lv_obj_set_style_text_font(instance.secondary, secondaryFont, 0);
    lv_obj_set_style_text_align(instance.secondary, align, 0);
  }

  int barY = showVisual
    ? textY + (expanded ? 58 : 41)
    : (expanded ? 128 : 67);
  int trackWidth = textWidth;
  if (instance.mediaTrack && lv_obj_is_valid(instance.mediaTrack)) {
    lv_obj_set_pos(instance.mediaTrack, textX, barY);
    lv_obj_set_width(instance.mediaTrack, trackWidth);
  }
  instance.fillTrackWidth = trackWidth;
  int timesY = barY + (expanded ? 12 : 9);
  if (instance.left && lv_obj_is_valid(instance.left)) {
    lv_obj_set_pos(instance.left, textX, timesY);
    lv_obj_set_width(instance.left, trackWidth / 2);
  }
  if (instance.right && lv_obj_is_valid(instance.right)) {
    lv_obj_set_pos(instance.right, textX + trackWidth / 2, timesY);
    lv_obj_set_width(instance.right, trackWidth - trackWidth / 2);
  }
  instance.mediaVisualLayout = showVisual;
}

void buildWidgetMediaFace(WidgetInstance &instance, lv_obj_t *parent,
                          int width, int height, bool expanded) {
  bool haveMedia = nowPlaying.valid;
  int pad = expanded ? 14 : 8;

  int artWidth = 0;
  int artHeight = 0;
  widgetMediaArtworkSize(expanded, artWidth, artHeight);
  int artX = expanded ? (width - artWidth) / 2 : pad;
  int artY = expanded ? pad : (height - artHeight) / 2;

  lv_obj_t *art = lv_obj_create(parent);
  instance.mediaArtBox = art;
  lv_obj_remove_style_all(art);
  lv_obj_set_pos(art, artX, artY);
  lv_obj_set_size(art, artWidth, artHeight);
  lv_obj_set_style_radius(art, expanded ? 16 : 10, 0);
  lv_obj_set_style_bg_color(art, lvRgb(38, 48, 62), 0);
  lv_obj_set_style_bg_opa(art, LV_OPA_COVER, 0);
  lv_obj_set_style_border_color(art, lv_color_white(), 0);
  lv_obj_set_style_border_opa(art, LV_OPA_20, 0);
  lv_obj_set_style_border_width(art, 1, 0);
  lv_obj_set_style_clip_corner(art, true, LV_PART_MAIN);
  lv_obj_clear_flag(art, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(art, LV_OBJ_FLAG_SCROLLABLE);

  const void *artSource = mediaArtSource();
  instance.mediaArt = lv_img_create(art);
  uint16_t sourceHeight = mediaArtDescriptor.header.h
    ? mediaArtDescriptor.header.h : MEDIA_ART_DIMENSION;
  lv_img_set_zoom(instance.mediaArt,
                  (uint16_t)((uint32_t)artHeight * 256UL / sourceHeight));
  lv_obj_center(instance.mediaArt);
  lv_obj_clear_flag(instance.mediaArt, LV_OBJ_FLAG_CLICKABLE);
  // A slow poster transfer is not an error and should not be represented by a
  // missing-image glyph. Until real artwork is available the complete frame is
  // hidden and the title/subtitle are enlarged into the freed space.
  instance.mediaPlaceholder = nullptr;
  // YouTube and SmartTube expose rich text through Cast but commonly omit an
  // image. Draw their familiar mark locally so the fallback costs no Wi-Fi
  // or SD space and stays sharp at either widget size.
  instance.mediaYoutubeLogo = lv_obj_create(art);
  lv_obj_remove_style_all(instance.mediaYoutubeLogo);
  lv_obj_set_size(instance.mediaYoutubeLogo,
                  expanded ? 84 : 48, expanded ? 56 : 32);
  lv_obj_set_style_radius(instance.mediaYoutubeLogo, expanded ? 14 : 8, 0);
  lv_obj_set_style_bg_color(instance.mediaYoutubeLogo, lvRgb(255, 0, 0), 0);
  lv_obj_set_style_bg_opa(instance.mediaYoutubeLogo, LV_OPA_COVER, 0);
  lv_obj_clear_flag(instance.mediaYoutubeLogo, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(instance.mediaYoutubeLogo, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_center(instance.mediaYoutubeLogo);
  lv_obj_t *youtubePlay = makeLabel(
    instance.mediaYoutubeLogo, LV_SYMBOL_PLAY, 0, 0,
    expanded ? &lv_font_montserrat_24 : &lv_font_montserrat_16,
    lv_color_white());
  lv_obj_center(youtubePlay);
  bool showArt = widgetSettings.mediaArtwork && haveMedia && artSource;
  bool showYoutube = widgetSettings.mediaArtwork && haveMedia && !artSource &&
                     widgetMediaIsYoutube();
  if (showArt) {
    lv_img_set_src(instance.mediaArt, artSource);
    lv_obj_clear_flag(instance.mediaArt, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_add_flag(instance.mediaArt, LV_OBJ_FLAG_HIDDEN);
  }
  if (showYoutube) lv_obj_clear_flag(instance.mediaYoutubeLogo, LV_OBJ_FLAG_HIDDEN);
  else lv_obj_add_flag(instance.mediaYoutubeLogo, LV_OBJ_FLAG_HIDDEN);

  int textX = expanded ? pad : pad + artWidth + 10;
  int textWidth = expanded ? width - pad * 2 : width - textX - pad;
  int textY = expanded ? pad + artHeight + 12 : artY + 2;
  lv_text_align_t align = expanded ? LV_TEXT_ALIGN_CENTER : LV_TEXT_ALIGN_LEFT;

  instance.primary = makeWidgetLabel(parent,
    haveMedia && nowPlaying.title[0] ? nowPlaying.title : "Nothing playing",
    textX, textY, expanded ? &lv_font_montserrat_20 : &lv_font_montserrat_16,
    textPrimary(), textWidth, align);
  lv_label_set_long_mode(instance.primary, LV_LABEL_LONG_SCROLL_CIRCULAR);
  lv_obj_set_style_anim_speed(instance.primary, 22, 0);

  Device *player = widgetMediaDevice();
  char idle[64];
  if (player) snprintf(idle, sizeof(idle), "Waiting for %s", player->name);
  else snprintf(idle, sizeof(idle), "No media device on this page");

  const char *secondary = "";
  if (haveMedia && nowPlaying.subtitle[0]) secondary = nowPlaying.subtitle;
  else if (haveMedia && nowPlaying.source[0]) secondary = nowPlaying.source;
  else secondary = idle;
  instance.secondary = makeWidgetLabel(parent, secondary, textX,
    textY + (expanded ? 28 : 21), &lv_font_montserrat_12, widgetMutedColour(),
    textWidth, align);

  int barY = textY + (expanded ? 58 : 41);
  int trackWidth = textWidth;
  lv_obj_t *track = lv_obj_create(parent);
  instance.mediaTrack = track;
  lv_obj_remove_style_all(track);
  lv_obj_set_pos(track, textX, barY);
  lv_obj_set_size(track, trackWidth, expanded ? 6 : 4);
  lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(track, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(track, LV_OPA_20, 0);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_SCROLLABLE);

  instance.fill = lv_obj_create(track);
  lv_obj_remove_style_all(instance.fill);
  lv_obj_set_pos(instance.fill, 0, 0);
  lv_obj_set_size(instance.fill, 0, expanded ? 6 : 4);
  lv_obj_set_style_radius(instance.fill, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(instance.fill, lv_color_white(), 0);
  lv_obj_set_style_bg_opa(instance.fill, LV_OPA_COVER, 0);
  lv_obj_clear_flag(instance.fill, LV_OBJ_FLAG_CLICKABLE);
  instance.fillTrackWidth = trackWidth;

  int timesY = barY + (expanded ? 12 : 9);
  instance.left = makeWidgetLabel(parent, "0:00", textX, timesY,
    &lv_font_montserrat_10, widgetMutedColour(), trackWidth / 2, LV_TEXT_ALIGN_LEFT);
  instance.right = makeWidgetLabel(parent, "0:00", textX + trackWidth / 2, timesY,
    &lv_font_montserrat_10, widgetMutedColour(), trackWidth - trackWidth / 2,
    LV_TEXT_ALIGN_RIGHT);
  instance.faceWidth = width;
  instance.faceHeight = height;
  applyWidgetMediaLayout(instance, showArt || showYoutube);
}

bool widgetMediaHasData() {
  return nowPlaying.valid && nowPlaying.title[0];
}
