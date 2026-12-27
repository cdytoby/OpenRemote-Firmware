#include "ui/backup_progress.h"

#include <Arduino.h>
#include <lvgl.h>

#include "ui/backup_overlay.h"
#include "ui/basic_controls.h"

char lcdBackupStatus[88] = "";
lv_obj_t *lcdBackupStatusLabel = nullptr;
lv_obj_t *lcdBackupAnimBar = nullptr;
lv_obj_t *lcdBackupTrack = nullptr;
static unsigned long lcdBackupAnimStartMs = 0;

/*
  Real progress for a backup or restore, instead of a bar that bounced.

  The old indicator was a 36px block sliding back and forth, and it only moved
  when a file finished - so on a backup with a handful of large wallpapers it
  sat still for seconds and then jumped, which is what made it look glitchy. It
  also never said how far along anything was.

  Both jobs are dominated by one countable thing: files. A restore knows its
  total exactly (the embedded array's length) and a backup can count the
  directories it is about to walk, so the bar can show genuine progress. When a
  total genuinely is not known the old bounce is still there as a fallback,
  because a moving bar is better than a frozen one.
*/
static uint16_t lcdBackupStepsDone = 0;
static uint16_t lcdBackupStepsTotal = 0;

/*
  A backup is not one job but three, and only the middle one counts files.

  The bar reached about 97% and then sat there with nothing to explain it,
  because after the last file is embedded the whole multi-megabyte document
  still has to be serialised to the card - the single longest step, and the one
  that was reporting nothing at all. Each phase now owns a band of the bar and
  names itself, so the percentage always means something and never stalls
  silently at the end.
*/
static float lcdBackupBandLow = 0.0f;
static float lcdBackupBandHigh = 1.0f;
float lcdBackupFraction = 0.0f;
char lcdBackupPhase[24] = "";

// Backup/restore run synchronously on the LVGL/touch core, so there's no
// background timer to drive a real lv_anim - instead this gets nudged from
// inside the SD copy/encode loops (copySdTree(), embedSdFilesAsBase64(),
// restoreEmbeddedFiles()) each time a file is done, which is frequent enough
// to read as smooth motion for the icon/theme-heavy backups this matters for.
static void stepLcdBackupAnim() {
  // LVGL is owned exclusively by the Arduino loop on core 1. The same SD
  // helpers now also run from the HTTP worker on core 0 (WebConfig-triggered
  // SD restore), where touching LVGL would be a cross-core call into objects
  // another task is rendering.
  if (xPortGetCoreID() != 1) return;
  if (!lcdBackupAnimBar || lv_obj_has_flag(lcdBackupAnimBar, LV_OBJ_FLAG_HIDDEN)) return;
  stepBackupOverlayMark();
  // The overlay's track is wider and thicker than the Backup/Restore page's,
  // so position and size are read from the track rather than assumed.
  const int trackX = lcdBackupTrack ? lv_obj_get_x(lcdBackupTrack) : 10;
  const int trackWidth = lcdBackupTrack ? lv_obj_get_width(lcdBackupTrack) : 204;
  const int barHeight = lv_obj_get_height(lcdBackupAnimBar);
  if (lcdBackupPhase[0]) {
    float f = lcdBackupFraction < 0.0f ? 0.0f : (lcdBackupFraction > 1.0f ? 1.0f : lcdBackupFraction);
    int width = (int)(trackWidth * f);
    if (width < barHeight) width = barHeight;   // a round dot, never a sliver
    lv_obj_set_x(lcdBackupAnimBar, trackX);
    lv_obj_set_width(lcdBackupAnimBar, width);
    if (lcdBackupStatusLabel) {
      char text[48];
      snprintf(text, sizeof(text), "%s %d%%", lcdBackupPhase, (int)(f * 100.0f + 0.5f));
      lv_label_set_text(lcdBackupStatusLabel, text);
    }
  } else {
    const uint32_t periodMs = 1200UL;
    const int barWidth = 36;
    uint32_t phase = (millis() - lcdBackupAnimStartMs) % periodMs;
    float ratio = (float)phase / (float)periodMs;
    float bounce = ratio < 0.5f ? (ratio * 2.0f) : (2.0f - ratio * 2.0f);
    lv_obj_set_width(lcdBackupAnimBar, barWidth);
    lv_obj_set_x(lcdBackupAnimBar, trackX + (int)(bounce * (trackWidth - barWidth)));
  }
  lv_refr_now(nullptr);
}

// A phase that counts files, occupying [low..high] of the bar.
void beginLcdBackupPhase(const char *phase, uint16_t total, float low, float high) {
  if (xPortGetCoreID() != 1) return;
  strlcpy(lcdBackupPhase, phase ? phase : "Working", sizeof(lcdBackupPhase));
  lcdBackupStepsTotal = total;
  lcdBackupStepsDone = 0;
  lcdBackupBandLow = low;
  lcdBackupBandHigh = high;
  lcdBackupFraction = low;
  if (lcdBackupTrack) lv_obj_clear_flag(lcdBackupTrack, LV_OBJ_FLAG_HIDDEN);
  stepLcdBackupAnim();
}

// A phase measured in bytes rather than files - the final write.
void setLcdBackupPhaseFraction(const char *phase, float within, float low, float high) {
  if (xPortGetCoreID() != 1) return;
  strlcpy(lcdBackupPhase, phase ? phase : "Working", sizeof(lcdBackupPhase));
  lcdBackupStepsTotal = 0;
  lcdBackupBandLow = low;
  lcdBackupBandHigh = high;
  if (within < 0.0f) within = 0.0f;
  if (within > 1.0f) within = 1.0f;
  lcdBackupFraction = low + (high - low) * within;
  if (lcdBackupTrack) lv_obj_clear_flag(lcdBackupTrack, LV_OBJ_FLAG_HIDDEN);
  stepLcdBackupAnim();
}

void advanceLcdBackupProgress() {
  if (xPortGetCoreID() != 1) return;
  if (lcdBackupStepsDone < 0xFFFF) lcdBackupStepsDone++;
  if (lcdBackupStepsTotal) {
    uint16_t done = lcdBackupStepsDone > lcdBackupStepsTotal ? lcdBackupStepsTotal
                                                            : lcdBackupStepsDone;
    lcdBackupFraction = lcdBackupBandLow +
      (lcdBackupBandHigh - lcdBackupBandLow) * ((float)done / (float)lcdBackupStepsTotal);
  }
  stepLcdBackupAnim();
}

void setLcdBackupStatus(const String &message) {
  strlcpy(lcdBackupStatus, message.c_str(), sizeof(lcdBackupStatus));
  if (lcdBackupStatusLabel) lv_label_set_text(lcdBackupStatusLabel, lcdBackupStatus);
  bool inProgress = message.endsWith("...");
  if (lcdBackupAnimBar) {
    if (inProgress) {
      lcdBackupAnimStartMs = millis();
      // Starts as a bounce and becomes a real bar the moment something counts
      // its work with beginLcdBackupProgress().
      lcdBackupStepsTotal = 0;
      lcdBackupStepsDone = 0;
      lcdBackupPhase[0] = '\0';
      lcdBackupFraction = 0.0f;
      lv_obj_set_width(lcdBackupAnimBar, 36);
      lv_obj_clear_flag(lcdBackupAnimBar, LV_OBJ_FLAG_HIDDEN);
    } else {
      lv_obj_add_flag(lcdBackupAnimBar, LV_OBJ_FLAG_HIDDEN);
      if (lcdBackupTrack) lv_obj_add_flag(lcdBackupTrack, LV_OBJ_FLAG_HIDDEN);
      lcdBackupStepsTotal = 0;
      lcdBackupStepsDone = 0;
      lcdBackupPhase[0] = '\0';
    }
  }
  lv_refr_now(nullptr);
}

// Thin bouncing bar shown under the backup/restore status line while a
// backup or restore is in progress (see stepLcdBackupAnim()) - hidden the
// rest of the time.
// A rounded progress track and its fill, hidden until a job shows them. The
// fill is WebConfig's #39a0ff; stepLcdBackupAnim() reads the track's own
// position and size, so any geometry works.
lv_obj_t *makeLcdProgressTrack(lv_obj_t *parent, int x, int y, int w, int h,
                               lv_color_t colour, lv_opa_t opa) {
  lv_obj_t *track = lv_obj_create(parent);
  lv_obj_remove_style_all(track);
  lv_obj_set_size(track, w, h);
  lv_obj_set_pos(track, x, y);
  lv_obj_set_style_radius(track, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(track, colour, 0);
  lv_obj_set_style_bg_opa(track, opa, 0);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(track, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(track, LV_OBJ_FLAG_HIDDEN);
  return track;
}

lv_obj_t *makeLcdProgressFill(lv_obj_t *parent, int x, int y, int h) {
  lv_obj_t *bar = lv_obj_create(parent);
  lv_obj_remove_style_all(bar);
  lv_obj_set_size(bar, 36, h);
  lv_obj_set_pos(bar, x, y);
  lv_obj_set_style_radius(bar, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_bg_color(bar, lvRgb(0x39, 0xA0, 0xFF), 0);
  lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_flag(bar, LV_OBJ_FLAG_HIDDEN);
  return bar;
}

// The Backup/Restore page's thin bar under its status line.
lv_obj_t *makeLcdBackupTrack(lv_obj_t *parent, int y) {
  return makeLcdProgressTrack(parent, 10, y, 204, 3, lvRgb(0x33, 0x3A, 0x45), LV_OPA_COVER);
}

lv_obj_t *makeLcdBackupAnimBar(lv_obj_t *parent, int y) {
  return makeLcdProgressFill(parent, 10, y, 3);
}
