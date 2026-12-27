#include "ui/backup_overlay.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "ui/backup_progress.h"
#include "ui/basic_controls.h"

/*
  The progress bar for a backup or restore that WebConfig asked for, drawn over
  whatever page happens to be on screen.

  Switching to the Backup/Restore page would have been simpler, but
  openSettingsView() treats leaving the WebConfig QR page as "the user is done"
  and calls requestWebServerStop() and scheduleNetworkShutdown() - it would tear
  down the very session that asked for the backup. An overlay on the top layer
  belongs to no page, so it needs no navigation and has no side effects.

  It also replaces the bar 5.25 put under the QR code, which depended on being
  on that particular screen.
*/
lv_obj_t *backupOverlay = nullptr;

/*
  The mark above the text, animated by hand.

  LVGL's own animations - a spinner, or anything driven by lv_anim - advance
  inside lv_timer_handler(), and the Arduino loop is sitting inside the backup
  for the whole minute-plus, so none of them would ever tick. stepLcdBackupAnim()
  is already called whenever progress moves and already forces a redraw, so the
  ring is advanced from there instead and moves exactly when the work does.

  Eight dots around a circle with a comet tail: the brightest dot leads and the
  three behind it fade out, which reads as rotation without needing a real
  animation timer.
*/
#define BACKUP_OVERLAY_DOTS 8
static lv_obj_t *backupOverlayDots[BACKUP_OVERLAY_DOTS] = {nullptr};

void stepBackupOverlayMark() {
  if (!backupOverlay || !lv_obj_is_valid(backupOverlay)) return;
  uint8_t lead = (uint8_t)((millis() / 110UL) % BACKUP_OVERLAY_DOTS);
  for (uint8_t i = 0; i < BACKUP_OVERLAY_DOTS; i++) {
    if (!backupOverlayDots[i]) continue;
    uint8_t behind = (uint8_t)((lead + BACKUP_OVERLAY_DOTS - i) % BACKUP_OVERLAY_DOTS);
    lv_opa_t opa = behind == 0 ? LV_OPA_COVER
                 : behind == 1 ? LV_OPA_70
                 : behind == 2 ? LV_OPA_40
                 : behind == 3 ? LV_OPA_20
                               : LV_OPA_10;
    lv_obj_set_style_bg_opa(backupOverlayDots[i], opa, 0);
  }
}

void showBackupOverlay(bool restoring, const char *note) {
  if (xPortGetCoreID() != 1) return;
  hideBackupOverlay();
  /*
    A rounded box over a faded page, in the brightness panel's style, rather
    than a full-screen sheet. The fade is black at 100 of 255 over the whole
    screen, title bar included; the box is 230 of 255 and fills the screen
    below the 42px title bar. The fade is set rather than eased in: the loop
    is inside the job, so no LVGL animation would ever tick.
  */
  backupOverlay = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(backupOverlay);
  lv_obj_set_pos(backupOverlay, 0, 0);
  lv_obj_set_size(backupOverlay, LCD_W, LCD_H);
  lv_obj_set_style_bg_color(backupOverlay, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(backupOverlay, (lv_opa_t)100, 0);
  lv_obj_clear_flag(backupOverlay, LV_OBJ_FLAG_SCROLLABLE);

  const int boxX = 8, boxY = 46, boxW = LCD_W - 16, boxH = LCD_H - boxY - 8;
  lv_obj_t *box = lv_obj_create(backupOverlay);
  lv_obj_remove_style_all(box);
  lv_obj_set_pos(box, boxX, boxY);
  lv_obj_set_size(box, boxW, boxH);
  lv_obj_set_style_radius(box, 22, 0);
  lv_obj_set_style_bg_color(box, lvRgb(18, 22, 30), 0);
  lv_obj_set_style_bg_opa(box, (lv_opa_t)230, 0);
  lv_obj_set_style_border_width(box, 1, 0);
  lv_obj_set_style_border_color(box, lv_color_white(), 0);
  lv_obj_set_style_border_opa(box, LV_OPA_30, 0);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(box, LV_OBJ_FLAG_CLICKABLE);

  // The ring, centred near the top of the box and well clear of the text.
  const int cx = boxW / 2, cy = 74, radius = 36, dot = 11;
  for (uint8_t i = 0; i < BACKUP_OVERLAY_DOTS; i++) {
    float angle = (float)i * (2.0f * 3.14159265f / (float)BACKUP_OVERLAY_DOTS) - 1.5707963f;
    lv_obj_t *d = lv_obj_create(box);
    lv_obj_remove_style_all(d);
    lv_obj_set_size(d, dot, dot);
    lv_obj_set_pos(d, cx + (int)(cosf(angle) * radius) - dot / 2,
                      cy + (int)(sinf(angle) * radius) - dot / 2);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(d, lvRgb(0x21, 0x96, 0xF3), 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_20, 0);
    lv_obj_clear_flag(d, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(d, LV_OBJ_FLAG_CLICKABLE);
    backupOverlayDots[i] = d;
  }
  stepBackupOverlayMark();

  // Larger text than the old sheet's 14/10pt, which was hard to read at a
  // glance while a job ran.
  lv_obj_t *title = makeLabel(box, restoring ? "Restoring backup" : "Creating backup",
                              0, 132, &lv_font_montserrat_20, textPrimary());
  lv_obj_set_width(title, boxW);
  lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_t *noteLabel = makeLabel(box, note ? note : "", 0, 162,
                                  &lv_font_montserrat_14, lvRgb(155, 165, 180));
  lv_obj_set_width(noteLabel, boxW);
  lv_obj_set_style_text_align(noteLabel, LV_TEXT_ALIGN_CENTER, 0);

  // WebConfig's progress bar: a faint white track (9%) with a rounded
  // #39a0ff fill, here 10px tall so it reads on the LCD.
  const int trackX = 20, trackY = 200, trackW = boxW - 40, trackH = 10;
  lcdBackupTrack = makeLcdProgressTrack(box, trackX, trackY, trackW, trackH,
                                        lv_color_white(), (lv_opa_t)23);
  lcdBackupAnimBar = makeLcdProgressFill(box, trackX, trackY, trackH);
  lcdBackupStatusLabel = makeLabel(box, "", 0, 224, &lv_font_montserrat_16,
                                   lvRgb(169, 186, 209));
  lv_obj_set_width(lcdBackupStatusLabel, boxW);
  lv_obj_set_style_text_align(lcdBackupStatusLabel, LV_TEXT_ALIGN_CENTER, 0);
  lv_refr_now(nullptr);
}

void hideBackupOverlay() {
  if (xPortGetCoreID() != 1) return;
  if (backupOverlay && lv_obj_is_valid(backupOverlay)) lv_obj_del(backupOverlay);
  backupOverlay = nullptr;
  for (uint8_t i = 0; i < BACKUP_OVERLAY_DOTS; i++) backupOverlayDots[i] = nullptr;
  lcdBackupTrack = nullptr;
  lcdBackupAnimBar = nullptr;
  lcdBackupStatusLabel = nullptr;
}
