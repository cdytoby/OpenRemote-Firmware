#include "display/screenshot.h"

#include <Arduino.h>
#include <lvgl.h>
#include <SD.h>

#include "display/display_flush.h"
#include "display/lcd_panel.h"
#include "power/display_sleep.h"
#include "storage/sd_card.h"
#include "web/web_transfer.h"

/*
  Writes what is on the LCD to the card as raw little-endian RGB565 for ORUSB
  READ. It saves lcdFrameMirror, which lvFlush() updates with every band it
  sends, rather than using lv_snapshot_take(): a snapshot renders one object
  tree and cannot see lv_layer_top(), where the backup and charging overlays
  live. Colours are LVGL's, before the panel calibration lvFlush() applies.
*/
bool saveLcdScreenshot(String &error, size_t &bytes, uint16_t &width, uint16_t &height) {
  if (displaySleeping) { error = "The screen is asleep"; return false; }
  if (!sdReady) { error = "SD card unavailable"; return false; }
  // The mirror is filled only while capturing, so redraw the whole screen -
  // the active screen and the top layer the overlays live on - into it.
  lcdFrameMirrorCapture = true;
  lv_obj_invalidate(lv_scr_act());
  lv_obj_invalidate(lv_layer_top());
  lv_refr_now(nullptr);
  lcdFrameMirrorCapture = false;
  if (!lcdFrameMirror) { error = "No frame has been drawn yet"; return false; }
  if (!SD.exists("/tmp")) SD.mkdir("/tmp");
  SD.remove(LCD_SCREENSHOT_PATH);
  File out = SD.open(LCD_SCREENSHOT_PATH, FILE_WRITE);
  bool ok = (bool)out;
  const size_t total = (size_t)LCD_W * LCD_H * sizeof(uint16_t);
  const uint8_t *pixels = reinterpret_cast<const uint8_t *>(lcdFrameMirror);
  size_t offset = 0;
  while (ok && offset < total) {
    size_t take = min((size_t)4096, total - offset);
    ok = writeUploadChunkToSd(out, offset, pixels + offset, take);
    offset += take;
  }
  if (out) out.close();
  width = LCD_W;
  height = LCD_H;
  if (!ok) {
    SD.remove(LCD_SCREENSHOT_PATH);
    error = "Could not write the screenshot to the card";
    return false;
  }
  bytes = total;
  Serial.printf("Screenshot: %ux%u, %u bytes to %s\n", (unsigned)width,
                (unsigned)height, (unsigned)total, LCD_SCREENSHOT_PATH);
  return true;
}
