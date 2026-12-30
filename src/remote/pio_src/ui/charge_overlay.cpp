#include "ui/charge_overlay.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "input/touch_input.h"
#include "power/battery_gauge.h"
#include "power/charging_state.h"
#include "power/display_sleep.h"
#include "ui/backup_overlay.h"
#include "ui/basic_controls.h"

// The charging overlay - see serviceChargeOverlay(). Declared this early
// because the sleep paths consult it.
lv_obj_t *chargeOverlay = nullptr;
bool chargeWakePending = false;
unsigned long chargeWakeStartedMs = 0;

/*
  Charging overlay.

  Plugging the remote in shows a large battery on its own full-screen layer for
  three seconds, whatever page is up and even when the screen was off. A tap
  anywhere closes it at once.

  Detection lives here rather than in refreshStatusPill(), which only runs
  while the status bar is being drawn - a charger connected with the screen off
  was never noticed until the next wake. The edge is taken from chargingState,
  which updateChargingState() already debounces, against the last value this
  service saw, so it does not matter which caller last updated it.

  Built on lv_layer_top() like the backup overlay: it belongs to no page, so it
  needs no navigation and leaves the page underneath exactly as it was.
*/
static const uint32_t CHARGE_OVERLAY_SHOW_MS = 7000UL;
static const uint32_t CHARGE_OVERLAY_POLL_MS = 100UL;
static const uint32_t CHARGE_WAKE_CONFIRM_MS = 1000UL;
unsigned long chargeOverlayShownMs = 0;
static unsigned long nextChargeOverlayPollMs = 0;
static bool chargeOverlaySeenCharging = false;
static bool chargeOverlayPrimed = false;
bool chargeOverlayWasSleeping = false;
static bool chargeOverlayTouchDismissed = false;

static void chargeOverlayHeightAnim(void *obj, int32_t value) {
  lv_obj_set_height((lv_obj_t *)obj, (lv_coord_t)value);
}

/*
  Breathes the fill between a bright and a softer green by colour, never by
  opacity. The first version faded bg_opa, and every translucent frame of a
  rounded gradient had to be alpha-blended through corner masks - frames that
  intermittently failed to draw at all and flashed the whole fill black. Solid
  colours at full cover draw straight to the buffer.
*/
static void chargeOverlayBreatheAnim(void *obj, int32_t value) {
  lv_color_t top = lv_color_mix(lvRgb(0x86, 0xEF, 0xAC), lvRgb(0x3F, 0xA8, 0x66), (uint8_t)value);
  lv_color_t bottom = lv_color_mix(lvRgb(0x22, 0xC5, 0x5E), lvRgb(0x13, 0x7A, 0x38), (uint8_t)value);
  lv_obj_set_style_bg_color((lv_obj_t *)obj, top, 0);
  lv_obj_set_style_bg_grad_color((lv_obj_t *)obj, bottom, 0);
}

// Text opacity, not the object's opa style: text alpha is drawn directly,
// while opa on an object renders it through an off-screen layer.
static void chargeOverlayTextOpaAnim(void *obj, int32_t value) {
  lv_obj_set_style_text_opa((lv_obj_t *)obj, (lv_opa_t)value, 0);
}

static void chargeOverlayPressed(lv_event_t *e) {
  (void)e;
  if (!touchHeldLongEnough()) return;
  // Swallow the rest of this touch, so lifting the finger cannot click
  // whatever sits underneath once the overlay has gone.
  lv_indev_t *indev = lv_indev_get_act();
  if (indev) lv_indev_wait_release(indev);
  // Closed from serviceChargeOverlay(), never from inside the object's own
  // event handler.
  chargeOverlayTouchDismissed = true;
}

static void hideChargeOverlay() {
  if (chargeOverlay && lv_obj_is_valid(chargeOverlay)) lv_obj_del(chargeOverlay);
  chargeOverlay = nullptr;
}

void showChargeOverlay() {
  hideChargeOverlay();
  float percent = readBatteryPercent();
  const lv_color_t ground = lvRgb(0x0B, 0x10, 0x18);
  const lv_color_t shell = lvRgb(0xE8, 0xEC, 0xF2);
  const lv_color_t green = lvRgb(0x22, 0xC5, 0x5E);
  const lv_color_t greenLight = lvRgb(0x86, 0xEF, 0xAC);

  chargeOverlay = lv_obj_create(lv_layer_top());
  lv_obj_remove_style_all(chargeOverlay);
  lv_obj_set_pos(chargeOverlay, 0, 0);
  lv_obj_set_size(chargeOverlay, LCD_W, LCD_H);
  lv_obj_set_style_bg_opa(chargeOverlay, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(chargeOverlay, ground, 0);
  lv_obj_clear_flag(chargeOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(chargeOverlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_add_event_cb(chargeOverlay, chargeOverlayPressed, LV_EVENT_PRESSED, nullptr);
  lv_obj_add_event_cb(chargeOverlay, chargeOverlayPressed, LV_EVENT_PRESSING, nullptr);

  // The battery: a rounded terminal cap, then the rounded shell drawn over its
  // lower edge so the two read as one piece.
  const int bodyW = 104, bodyH = 172, bodyY = 44, border = 5, inset = 9;
  lv_obj_t *cap = lv_obj_create(chargeOverlay);
  lv_obj_remove_style_all(cap);
  lv_obj_set_size(cap, 40, 16);
  lv_obj_set_pos(cap, (LCD_W - 40) / 2, bodyY - 11);
  lv_obj_set_style_radius(cap, 6, 0);
  lv_obj_set_style_bg_opa(cap, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(cap, shell, 0);

  lv_obj_t *body = lv_obj_create(chargeOverlay);
  lv_obj_remove_style_all(body);
  lv_obj_set_size(body, bodyW, bodyH);
  lv_obj_set_pos(body, (LCD_W - bodyW) / 2, bodyY);
  lv_obj_set_style_radius(body, 24, 0);
  lv_obj_set_style_border_width(body, border, 0);
  lv_obj_set_style_border_color(body, shell, 0);
  lv_obj_set_style_border_opa(body, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_opa(body, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(body, ground, 0);
  lv_obj_set_style_pad_all(body, inset, 0);
  lv_obj_clear_flag(body, LV_OBJ_FLAG_SCROLLABLE);

  // Green charge, rising from empty to the real level and then breathing.
  // LVGL 8 measures the content area inside the border AND the padding. Using
  // the padding alone made a full battery 10px too tall, so its top ran into
  // the shell while the bottom kept its gap.
  const int innerH = bodyH - (border + inset) * 2;
  int level = percent < 0.0f ? innerH : (int)((float)innerH * percent / 100.0f + 0.5f);
  if (level < 16) level = 16;   // always a visible sliver of green
  lv_obj_t *fill = lv_obj_create(body);
  lv_obj_remove_style_all(fill);
  lv_obj_set_width(fill, lv_pct(100));
  lv_obj_set_height(fill, 0);
  lv_obj_align(fill, LV_ALIGN_BOTTOM_MID, 0, 0);
  lv_obj_set_style_radius(fill, 24 - border - inset + 2, 0);   // concentric with the shell
  lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
  lv_obj_set_style_bg_color(fill, greenLight, 0);
  lv_obj_set_style_bg_grad_color(fill, green, 0);
  lv_obj_set_style_bg_grad_dir(fill, LV_GRAD_DIR_VER, 0);

  lv_anim_t rise;
  lv_anim_init(&rise);
  lv_anim_set_var(&rise, fill);
  lv_anim_set_exec_cb(&rise, chargeOverlayHeightAnim);
  lv_anim_set_values(&rise, 0, level);
  lv_anim_set_time(&rise, 900);
  lv_anim_set_path_cb(&rise, lv_anim_path_ease_out);
  lv_anim_start(&rise);

  lv_anim_t breathe;
  lv_anim_init(&breathe);
  lv_anim_set_var(&breathe, fill);
  lv_anim_set_exec_cb(&breathe, chargeOverlayBreatheAnim);
  lv_anim_set_values(&breathe, 255, 70);   // 255 = full brightness
  lv_anim_set_time(&breathe, 700);
  lv_anim_set_playback_time(&breathe, 700);
  lv_anim_set_delay(&breathe, 900);
  lv_anim_set_repeat_count(&breathe, LV_ANIM_REPEAT_INFINITE);
  lv_anim_set_path_cb(&breathe, lv_anim_path_ease_in_out);
  lv_anim_start(&breathe);

  // The bolt fades in over the fill.
  lv_obj_t *bolt = lv_label_create(body);
  lv_label_set_text(bolt, LV_SYMBOL_CHARGE);
  lv_obj_set_style_text_font(bolt, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(bolt, lvRgb(0xFF, 0xFF, 0xFF), 0);
  lv_obj_set_style_text_opa(bolt, LV_OPA_TRANSP, 0);
  lv_obj_center(bolt);
  lv_anim_t boltIn;
  lv_anim_init(&boltIn);
  lv_anim_set_var(&boltIn, bolt);
  lv_anim_set_exec_cb(&boltIn, chargeOverlayTextOpaAnim);
  lv_anim_set_values(&boltIn, LV_OPA_TRANSP, LV_OPA_COVER);
  lv_anim_set_time(&boltIn, 500);
  lv_anim_set_delay(&boltIn, 250);
  lv_anim_start(&boltIn);

  char text[8];
  if (percent < 0.0f) strlcpy(text, "--%", sizeof(text));
  else snprintf(text, sizeof(text), "%d%%", (int)(percent + 0.5f));
  lv_obj_t *percentLabel = lv_label_create(chargeOverlay);
  lv_label_set_text(percentLabel, text);
  lv_obj_set_style_text_font(percentLabel, &lv_font_montserrat_48, 0);
  lv_obj_set_style_text_color(percentLabel, lvRgb(0xFF, 0xFF, 0xFF), 0);
  lv_obj_align(percentLabel, LV_ALIGN_TOP_MID, 0, bodyY + bodyH + 12);

  lv_obj_t *caption = lv_label_create(chargeOverlay);
  lv_label_set_text(caption, "Charging");
  lv_obj_set_style_text_font(caption, &lv_font_montserrat_16, 0);
  lv_obj_set_style_text_color(caption, greenLight, 0);
  lv_obj_align(caption, LV_ALIGN_TOP_MID, 0, bodyY + bodyH + 68);
}

void serviceChargeOverlay(unsigned long now) {
  if (chargeOverlay) {
    bool timedOut = (uint32_t)(now - chargeOverlayShownMs) >= CHARGE_OVERLAY_SHOW_MS;
    if (chargeOverlayTouchDismissed || timedOut) {
      bool touched = chargeOverlayTouchDismissed;
      chargeOverlayTouchDismissed = false;
      // Also if it times out under a finger that was not down long enough yet.
      if (lvTouchDown) lv_indev_wait_release(touchInputDevice);
      hideChargeOverlay();
      // A tap is someone picking the remote up, so the screen stays on with a
      // fresh sleep timer. Left alone, it goes back to how it was - dark if it
      // was dark when the charger went in.
      lastWakeMs = millis();
      if (chargeOverlayWasSleeping && !touched) enterDisplaySleep();
      else lv_obj_invalidate(lv_scr_act());
    }
  }

  if (!chargeWakePending && (int32_t)(now - nextChargeOverlayPollMs) < 0) return;
  nextChargeOverlayPollMs = now + CHARGE_OVERLAY_POLL_MS;
  bool charging = updateChargingState();
  if (!chargeOverlayPrimed) {
    // Booting on the charger is not the charger being connected.
    chargeOverlayPrimed = true;
    chargeOverlaySeenCharging = charging;
    chargeWakePending = false;
    return;
  }
  bool connected = charging && !chargeOverlaySeenCharging;
  chargeOverlaySeenCharging = charging;
  if (!connected) {
    // A charge-pin wake from light sleep holds the remote out of sleep until
    // the debounce confirms it; a pin that never settles releases it again.
    if (chargeWakePending &&
        (uint32_t)(now - chargeWakeStartedMs) >= CHARGE_WAKE_CONFIRM_MS) {
      chargeWakePending = false;
    }
    return;
  }
  chargeWakePending = false;
  if (backupOverlay) return;   // a backup or restore owns the screen
  chargeOverlayWasSleeping = displaySleeping;
  if (displaySleeping) wakeDisplay();
  showChargeOverlay();
  chargeOverlayShownMs = millis();
  lastWakeMs = chargeOverlayShownMs;
  Serial.println("Charging: charger connected, showing the charging overlay");
}
