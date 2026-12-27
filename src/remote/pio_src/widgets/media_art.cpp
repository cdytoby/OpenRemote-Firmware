#include "widgets/media_art.h"

#include <Arduino.h>
#include <lvgl.h>

#include "widgets/widget_media.h"

lv_img_dsc_t mediaArtDescriptor = {};
uint8_t *mediaArtPixels = nullptr;

void mediaArtRelease() {
  if (mediaArtPixels) { free(mediaArtPixels); mediaArtPixels = nullptr; }
  mediaArtDescriptor = lv_img_dsc_t{};
  nowPlaying.artworkPath[0] = '\0';
}

const void *mediaArtSource() {
  return mediaArtPixels ? (const void *)&mediaArtDescriptor : nullptr;
}
