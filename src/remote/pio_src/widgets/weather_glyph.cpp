#include "widgets/weather_glyph.h"

#include <Arduino.h>
#include <lvgl.h>

#include "ui/basic_controls.h"

/* ---------------------------------------------------------------- *
   Weather icons

   Composed from plain LVGL objects - discs, rounded bars, and a stepped
   staircase for the lightning, since an object cannot be rotated. Nothing
   has to be shipped to the SD card or kept in step with a sync, and one set
   of fractions covers both the 40px tile icon and the 72px one on the
   expanded page.

   Proportions are held in thousandths of the icon's size so the integer
   maths stays exact at any size.
 * ---------------------------------------------------------------- */
static inline int gp(int size, int permille) {
  return (int)(((long)size * permille) / 1000L);
}

lv_obj_t *glyphBar(lv_obj_t *parent, int x, int y, int w, int h, int radius,
                   lv_color_t colour) {
  lv_obj_t *shape = lv_obj_create(parent);
  lv_obj_remove_style_all(shape);
  lv_obj_set_pos(shape, x, y);
  lv_obj_set_size(shape, w < 1 ? 1 : w, h < 1 ? 1 : h);
  lv_obj_set_style_radius(shape, radius, 0);
  lv_obj_set_style_bg_color(shape, colour, 0);
  lv_obj_set_style_bg_opa(shape, LV_OPA_COVER, 0);
  lv_obj_clear_flag(shape, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(shape, LV_OBJ_FLAG_SCROLLABLE);
  return shape;
}

static lv_obj_t *glyphDisc(lv_obj_t *parent, int x, int y, int diameter, lv_color_t colour) {
  return glyphBar(parent, x, y, diameter, diameter, LV_RADIUS_CIRCLE, colour);
}

static lv_color_t weatherSunColour() { return lvRgb(255, 196, 60); }

static lv_color_t weatherCloudColour() { return lvRgb(218, 228, 240); }

static lv_color_t weatherGreyColour() { return lvRgb(170, 182, 196); }

static lv_color_t weatherRainColour() { return lvRgb(90, 170, 255); }

static lv_color_t weatherSnowColour() { return lvRgb(235, 245, 255); }

static lv_color_t weatherBoltColour() { return lvRgb(255, 214, 64); }

static lv_color_t weatherHazeColour() { return lvRgb(150, 165, 180); }

static void drawGlyphSun(lv_obj_t *box, int size, bool full) {
  if (!full) {
    // Peeking out from behind a cloud drawn after it.
    glyphDisc(box, gp(size, 500), gp(size, 40), gp(size, 400), weatherSunColour());
    return;
  }
  int disc = gp(size, 460);
  int thick = gp(size, 90);
  int ray = gp(size, 150);
  lv_color_t colour = weatherSunColour();
  glyphBar(box, (size - thick) / 2, 0, thick, ray, thick / 2, colour);
  glyphBar(box, (size - thick) / 2, size - ray, thick, ray, thick / 2, colour);
  glyphBar(box, 0, (size - thick) / 2, ray, thick, thick / 2, colour);
  glyphBar(box, size - ray, (size - thick) / 2, ray, thick, thick / 2, colour);
  glyphDisc(box, (size - disc) / 2, (size - disc) / 2, disc, colour);
}

/* Returns the y of the cloud's underside, so rain can hang from it. */
static int drawGlyphCloud(lv_obj_t *box, int bx, int by, int bw, lv_color_t colour) {
  int bh = (bw * 600) / 1000;
  glyphBar(box, bx, by + (bh * 450) / 1000, bw, (bh * 550) / 1000,
           (bh * 280) / 1000, colour);
  glyphDisc(box, bx + (bw * 40) / 1000, by + (bh * 300) / 1000,
            (bh * 580) / 1000, colour);
  glyphDisc(box, bx + (bw * 260) / 1000, by, (bh * 800) / 1000, colour);
  glyphDisc(box, bx + (bw * 620) / 1000, by + (bh * 280) / 1000,
            (bh * 540) / 1000, colour);
  return by + bh;
}

static void drawGlyphFall(lv_obj_t *box, int size, int bx, int bw, int y, uint8_t count,
                          lv_color_t colour, bool flakes) {
  static const int offsets[3] = {180, 440, 700};
  for (uint8_t i = 0; i < count && i < 3; i++) {
    int x = bx + (bw * offsets[i]) / 1000;
    if (flakes) glyphDisc(box, x, y, gp(size, 110), colour);
    else glyphBar(box, x, y, gp(size, 70), gp(size, 160), gp(size, 35), colour);
  }
}

/*
  A lightning bolt as a staircase: down-left, jump right, down-left again.
  LVGL cannot rotate a plain object, so the diagonal is stepped. Three
  centred rectangles were tried first and drew a plus sign.
*/
static void drawGlyphBolt(lv_obj_t *box, int x, int y, int w, int h) {
  static const int steps[6][2] = {
    {560, 0}, {380, 140}, {200, 280}, {520, 440}, {340, 580}, {160, 720}
  };
  int bw = (w * 360) / 1000;
  int bh = (h * 200) / 1000;
  int radius = (bh * 250) / 1000;
  if (radius < 1) radius = 1;
  for (uint8_t i = 0; i < 6; i++) {
    glyphBar(box, x + (w * steps[i][0]) / 1000, y + (h * steps[i][1]) / 1000,
             bw, bh, radius, weatherBoltColour());
  }
}

/* WMO interpretation codes, grouped exactly as weatherConditionText groups
   them so the icon and the words can never describe different weather. */
void buildWeatherGlyph(lv_obj_t *box, int size, int code) {
  lv_obj_clean(box);
  int bottom = 0;

  if (code == 0) { drawGlyphSun(box, size, true); return; }

  if (code == 1 || code == 2) {
    drawGlyphSun(box, size, false);
    drawGlyphCloud(box, gp(size, 20), gp(size, 340), gp(size, 800), weatherCloudColour());
    return;
  }

  if (code == 3) {
    drawGlyphCloud(box, gp(size, 60), gp(size, 220), gp(size, 880), weatherGreyColour());
    return;
  }

  if (code == 45 || code == 48) {
    drawGlyphCloud(box, gp(size, 60), gp(size, 100), gp(size, 880), weatherGreyColour());
    glyphBar(box, gp(size, 120), gp(size, 620), gp(size, 760), gp(size, 80),
             gp(size, 40), weatherHazeColour());
    glyphBar(box, gp(size, 120), gp(size, 780), gp(size, 760), gp(size, 80),
             gp(size, 40), weatherHazeColour());
    return;
  }

  if (code >= 51 && code <= 57) {
    bottom = drawGlyphCloud(box, gp(size, 60), gp(size, 100), gp(size, 880),
                            weatherCloudColour());
    drawGlyphFall(box, size, gp(size, 60), gp(size, 880), bottom + gp(size, 60),
                  2, weatherRainColour(), false);
    return;
  }

  if (code >= 61 && code <= 67) {
    bottom = drawGlyphCloud(box, gp(size, 60), gp(size, 100), gp(size, 880),
                            weatherCloudColour());
    drawGlyphFall(box, size, gp(size, 60), gp(size, 880), bottom + gp(size, 60),
                  3, weatherRainColour(), false);
    return;
  }

  if (code >= 80 && code <= 82) {
    drawGlyphSun(box, size, false);
    bottom = drawGlyphCloud(box, gp(size, 20), gp(size, 260), gp(size, 780),
                            weatherCloudColour());
    drawGlyphFall(box, size, gp(size, 20), gp(size, 780), bottom + gp(size, 40),
                  3, weatherRainColour(), false);
    return;
  }

  if ((code >= 71 && code <= 77) || code == 85 || code == 86) {
    bottom = drawGlyphCloud(box, gp(size, 60), gp(size, 100), gp(size, 880),
                            weatherCloudColour());
    drawGlyphFall(box, size, gp(size, 60), gp(size, 880), bottom + gp(size, 60),
                  3, weatherSnowColour(), true);
    return;
  }

  if (code == 95 || code == 96 || code == 99) {
    bottom = drawGlyphCloud(box, gp(size, 60), gp(size, 80), gp(size, 880),
                            weatherGreyColour());
    drawGlyphBolt(box, gp(size, 300), bottom, gp(size, 400), gp(size, 400));
    return;
  }

  // No reading yet, or a code this build does not recognise.
  glyphBar(box, gp(size, 440), gp(size, 180), gp(size, 120), gp(size, 420),
           gp(size, 60), weatherHazeColour());
  glyphBar(box, gp(size, 440), gp(size, 680), gp(size, 120), gp(size, 120),
           gp(size, 60), weatherHazeColour());
}

lv_obj_t *makeWeatherGlyph(lv_obj_t *parent, int x, int y, int size, int code) {
  lv_obj_t *box = lv_obj_create(parent);
  lv_obj_remove_style_all(box);
  lv_obj_set_pos(box, x, y);
  lv_obj_set_size(box, size, size);
  lv_obj_set_style_bg_opa(box, LV_OPA_TRANSP, 0);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  buildWeatherGlyph(box, size, code);
  return box;
}
