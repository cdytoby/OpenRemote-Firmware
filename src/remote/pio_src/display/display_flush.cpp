#include "display/display_flush.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/display_drivers.h"
#include "display/lcd_panel.h"
#include "settings/user_settings.h"
#include "ui/page_snapshots.h"

// Every band lvFlush() sends to the LCD, kept as one LCD_W x LCD_H RGB565
// frame so a screenshot shows what is actually on the panel - lv_layer_top()
// included, which lv_snapshot_take() cannot see.
uint16_t *lcdFrameMirror = nullptr;

volatile uint32_t debugDisplayFrameCount = 0;

// lvFlush() fills the screenshot mirror only while this is set
// (saveLcdScreenshot()); copying every band during normal drawing cost about
// 150 KB of PSRAM writes per frame.
bool lcdFrameMirrorCapture = false;

// lvMonitor() totals for the once-a-second frame-rate line.
static uint32_t lvFrameStatCount = 0;
static uint32_t lvFrameStatTotalMs = 0;
static uint32_t lvFrameStatMaxMs = 0;

static uint16_t *displayColourLut = nullptr;
static uint16_t *displayFlush565 = nullptr;
static size_t displayFlushPixelCapacity = 0;
bool displayColourLutActive = false;

static void *allocateDisplayMemory(size_t bytes) {
  void *memory = psramFound() ? ps_malloc(bytes) : nullptr;
  return memory ? memory : malloc(bytes);
}

bool ensureDisplayFlushBuffers(size_t pixelCount) {
  if (displayFlush565 && displayFlushPixelCapacity >= pixelCount) return true;

  if (displayFlush565) {
    free(displayFlush565);
    displayFlush565 = nullptr;
    displayFlushPixelCapacity = 0;
  }

  // LVGL never emits more than one 32-row band with this partial draw buffer.
  // The calibrated source is passed directly to pushPixelsDMA(), so it must
  // live in internal DMA-capable memory rather than PSRAM.
  const size_t allocationPixels = max(pixelCount, (size_t)(LCD_W * 32));
  displayFlush565 = static_cast<uint16_t *>(
    heap_caps_malloc(allocationPixels * sizeof(uint16_t),
                     MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL));
  if (!displayFlush565) return false;
  displayFlushPixelCapacity = allocationPixels;
  Serial.printf("LCD DMA staging: %lu pixels, DMA=%s, internal=%s\n",
                (unsigned long)displayFlushPixelCapacity,
                esp_ptr_dma_capable(displayFlush565) ? "yes" : "no",
                esp_ptr_internal(displayFlush565) ? "yes" : "no");
  return true;
}

void rebuildDisplayColourLut() {
  displayColourLutActive = displayGamma != 100 || displaySaturation != 100;
  if (!displayColourLutActive) return;
  if (!displayColourLut) {
    displayColourLut = static_cast<uint16_t *>(allocateDisplayMemory(65536UL * sizeof(uint16_t)));
  }
  if (!displayColourLut) {
    displayColourLutActive = false;
    Serial.println("Display calibration LUT allocation failed");
    return;
  }

  const float saturation = displaySaturation / 100.0f;
  const float inverseGamma = 100.0f / displayGamma;
  uint32_t lutStartMs = millis();
  // The saturation mix below blends in luminance, which depends on all three
  // channels, so the value fed to pow() cannot be reduced to one lookup per
  // channel level - but that value is always a float in [0,1], and the final
  // result is rounded to 5 or 6 bits regardless (roundf(...*31/63)), so an
  // intermediate 8-bit (256-level) quantisation loses nothing the final
  // rounding was not already going to discard - 8 bits into a 5-6 bit output
  // is the same margin a standard sRGB gamma LUT relies on. Precomputing
  // pow() once at that resolution cuts what used to be 3 powf() calls per
  // RGB565 value - 196,608 across the full table - down to 256, measured on
  // this hardware as the difference between the entire "calibrated" boot
  // stage costing ~520ms and this printing well under 50ms.
  float gammaLut[256];
  for (int i = 0; i < 256; i++) gammaLut[i] = powf(i / 255.0f, inverseGamma);
  for (uint32_t colour = 0; colour < 65536UL; colour++) {
    float red = ((colour >> 11) & 0x1F) / 31.0f;
    float green = ((colour >> 5) & 0x3F) / 63.0f;
    float blue = (colour & 0x1F) / 31.0f;
    const float luminance = 0.2126f * red + 0.7152f * green + 0.0722f * blue;
    red = constrain(luminance + (red - luminance) * saturation, 0.0f, 1.0f);
    green = constrain(luminance + (green - luminance) * saturation, 0.0f, 1.0f);
    blue = constrain(luminance + (blue - luminance) * saturation, 0.0f, 1.0f);
    red = gammaLut[(uint8_t)roundf(red * 255.0f)];
    green = gammaLut[(uint8_t)roundf(green * 255.0f)];
    blue = gammaLut[(uint8_t)roundf(blue * 255.0f)];
    displayColourLut[colour] =
      ((uint16_t)roundf(red * 31.0f) << 11) |
      ((uint16_t)roundf(green * 63.0f) << 5) |
      (uint16_t)roundf(blue * 31.0f);
  }
  Serial.printf("Display calibration: gamma %.2f, saturation %u%% (%lums)\n",
                displayGamma / 100.0f, displaySaturation,
                (unsigned long)(millis() - lutStartMs));
}

void lvFlush(lv_disp_drv_t *disp, const lv_area_t *area, lv_color_t *colour) {
  int32_t w = area->x2 - area->x1 + 1;
  int32_t h = area->y2 - area->y1 + 1;
  const uint32_t pixelCount = (uint32_t)w * h;
  uint16_t *source = reinterpret_cast<uint16_t *>(colour);

  // Fill the frame mirror for a screenshot, before any colour calibration
  // swaps the source for the corrected buffer. Only while one is being taken.
  if (lcdFrameMirrorCapture && !lcdFrameMirror) {
    lcdFrameMirror = static_cast<uint16_t *>(ps_malloc((size_t)LCD_W * LCD_H * sizeof(uint16_t)));
    if (lcdFrameMirror) memset(lcdFrameMirror, 0, (size_t)LCD_W * LCD_H * sizeof(uint16_t));
  }
  if (lcdFrameMirrorCapture && lcdFrameMirror && area->x1 >= 0 && area->y1 >= 0 &&
      area->x2 < LCD_W && area->y2 < LCD_H) {
    for (int32_t row = 0; row < h; row++) {
      memcpy(lcdFrameMirror + (area->y1 + row) * LCD_W + area->x1,
             source + row * w, (size_t)w * sizeof(uint16_t));
    }
  }

  if (activeDisplayDriver != DISPLAY_DRIVER_LOVYAN) {
    if (displayColourLutActive && ensureDisplayFlushBuffers(pixelCount)) {
      for (uint32_t i = 0; i < pixelCount; i++) displayFlush565[i] = displayColourLut[source[i]];
      source = displayFlush565;
    }
    drawArduinoBitmap(area->x1, area->y1, source, w, h);
    lv_disp_flush_ready(disp);
    return;
  }

  // Colour calibration uses one shared staging buffer. Keep it owned by the
  // display bus until each band has fully transferred before reusing it.
  tft.waitDMA();
  if (displayColourLutActive && ensureDisplayFlushBuffers(pixelCount)) {
    for (uint32_t i = 0; i < pixelCount; i++) displayFlush565[i] = displayColourLut[source[i]];
    source = displayFlush565;
  }

  tft.startWrite();
  tft.setAddrWindow(area->x1, area->y1, w, h);
  tft.pushPixelsDMA(source, pixelCount);
  tft.waitDMA();
  tft.endWrite();
  lv_disp_flush_ready(disp);
}

void lvMonitor(lv_disp_drv_t *disp, uint32_t time, uint32_t pixels) {
  (void)disp;
  (void)pixels;
  debugDisplayFrameCount++;
  lvFrameStatCount++;
  if (pageSnapshotsShown) lvFrameStatSnapshotCount++;
  lvFrameStatTotalMs += time;
  if (time > lvFrameStatMaxMs) lvFrameStatMaxMs = time;
}

// Once a second while the screen is animating: frames drawn and how long
// LVGL took to render and flush each (lvMonitor's time). Quiet otherwise.
void serviceFrameRateLog(unsigned long now) {
  static unsigned long windowStartMs = 0;
  if ((uint32_t)(now - windowStartMs) < 1000UL) return;
  uint32_t elapsed = now - windowStartMs;
  windowStartMs = now;
  if (lvFrameStatCount >= 5 && elapsed < 2000UL) {
    Serial.printf("LVGL: %lu fps, render+flush avg %lu ms, max %lu ms, %lu of %lu frames from snapshots\n",
                  (unsigned long)(lvFrameStatCount * 1000UL / elapsed),
                  (unsigned long)(lvFrameStatTotalMs / lvFrameStatCount),
                  (unsigned long)lvFrameStatMaxMs,
                  (unsigned long)lvFrameStatSnapshotCount,
                  (unsigned long)lvFrameStatCount);
  }
  lvFrameStatSnapshotCount = 0;
  lvFrameStatCount = 0;
  lvFrameStatTotalMs = 0;
  lvFrameStatMaxMs = 0;
}
