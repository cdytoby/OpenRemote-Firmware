#include "ui/bluetooth_pairing_overlay.h"

#include <Arduino.h>
#include <lvgl.h>
#include <BLEDevice.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "display/lcd_panel.h"
#include "ui/basic_controls.h"
#include "ui/pages.h"
#include "ui/settings/settings_navigation.h"

volatile uint8_t blePairUiRequest = BLE_PAIR_UI_OFF;
static volatile uint8_t blePairUiFailReason = BLE_PAIR_FAIL_NONE;
static lv_obj_t *blePairOverlay = nullptr;
static lv_obj_t *blePairPulse = nullptr;
static lv_obj_t *blePairGlyph = nullptr;
static lv_obj_t *blePairTitle = nullptr;
static lv_obj_t *blePairHint = nullptr;
static uint8_t blePairUiState = BLE_PAIR_UI_OFF;
static unsigned long blePairUiStateSinceMs = 0;

// Publishes a requested overlay state. Safe from either task: it writes two
// volatile bytes and nothing else. Callers on the BLE host task rely on that.
void requestBlePairingOverlay(BlePairUiState state, BlePairFailReason reason) {
  if (state == BLE_PAIR_UI_FAILED) blePairUiFailReason = (uint8_t)reason;
  blePairUiRequest = (uint8_t)state;
}

static const char *blePairFailText(uint8_t reason) {
  switch (reason) {
    case BLE_PAIR_FAIL_TIMEOUT:   return "No device responded in 3 minutes";
    case BLE_PAIR_FAIL_AUTH:      return "The TV rejected the pairing keys";
    case BLE_PAIR_FAIL_LINK_LOST: return "The TV disconnected before pairing finished";
    case BLE_PAIR_FAIL_STACK:     return "The Bluetooth radio could not start";
    case BLE_PAIR_FAIL_CANCELLED: return "Cancelled";
    default:                      return "Unknown error";
  }
}

static lv_color_t blePairStateColour(uint8_t state) {
  switch (state) {
    case BLE_PAIR_UI_ADVERTISING: return lvRgb(45, 143, 255);   // blue: waiting
    case BLE_PAIR_UI_CONNECTING:  return lvRgb(255, 176, 32);   // amber: working
    case BLE_PAIR_UI_SUCCESS:     return lvRgb(48, 209, 88);    // green: bonded
    case BLE_PAIR_UI_FAILED:      return lvRgb(255, 69, 58);    // red: failed
    default:                      return lvRgb(45, 143, 255);
  }
}

// Tapping the overlay cancels a pairing attempt, or dismisses a finished one.
// Without this a three minute advertising window would sit over the menu with
// no way past it.
static void blePairOverlayClicked(lv_event_t *e) {
  (void)e;
  if (blePairUiState == BLE_PAIR_UI_ADVERTISING ||
      blePairUiState == BLE_PAIR_UI_CONNECTING) {
    blePairingMode = false;
    if (bleReady && !bleConnected) BLEDevice::stopAdvertising();
    Serial.println("BLE HID: pairing cancelled from the overlay");
    pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
  }
  requestBlePairingOverlay(BLE_PAIR_UI_OFF, BLE_PAIR_FAIL_NONE);
}

static void createBlePairingOverlay() {
  if (blePairOverlay) return;

  blePairOverlay = lv_obj_create(lv_layer_top());
  lv_obj_set_pos(blePairOverlay, 0, 0);
  lv_obj_set_size(blePairOverlay, LCD_W, LCD_H);
  lv_obj_clear_flag(blePairOverlay, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(blePairOverlay, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_color(blePairOverlay, lv_color_black(), 0);
  lv_obj_set_style_bg_opa(blePairOverlay, LV_OPA_80, 0);
  lv_obj_set_style_border_width(blePairOverlay, 0, 0);
  lv_obj_set_style_radius(blePairOverlay, 0, 0);
  lv_obj_set_style_pad_all(blePairOverlay, 0, 0);
  lv_obj_add_event_cb(blePairOverlay, blePairOverlayClicked, LV_EVENT_CLICKED, nullptr);

  blePairPulse = lv_obj_create(blePairOverlay);
  lv_obj_set_size(blePairPulse, 88, 88);
  lv_obj_align(blePairPulse, LV_ALIGN_CENTER, 0, -16);
  lv_obj_clear_flag(blePairPulse, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_clear_flag(blePairPulse, LV_OBJ_FLAG_CLICKABLE);
  lv_obj_set_style_bg_opa(blePairPulse, LV_OPA_TRANSP, 0);
  lv_obj_set_style_border_color(blePairPulse, lvRgb(45, 143, 255), 0);
  lv_obj_set_style_border_width(blePairPulse, 4, 0);
  lv_obj_set_style_border_opa(blePairPulse, LV_OPA_80, 0);
  lv_obj_set_style_radius(blePairPulse, LV_RADIUS_CIRCLE, 0);
  lv_obj_set_style_pad_all(blePairPulse, 0, 0);

  blePairGlyph = makeLabel(blePairOverlay, LV_SYMBOL_BLUETOOTH, 0, 0,
                           &lv_font_montserrat_48, lvRgb(45, 143, 255));
  lv_obj_align(blePairGlyph, LV_ALIGN_CENTER, 0, -16);

  blePairTitle = makeLabel(blePairOverlay, "PAIRING", 0, 0,
                           &lv_font_montserrat_20, textPrimary());
  lv_obj_align(blePairTitle, LV_ALIGN_CENTER, 0, 78);

  blePairHint = makeLabel(blePairOverlay, "Select OpenRemote on your TV", 0, 0,
                          &lv_font_montserrat_10, lvRgb(135, 195, 255));
  lv_obj_align(blePairHint, LV_ALIGN_CENTER, 0, 105);
  lv_label_set_long_mode(blePairHint, LV_LABEL_LONG_WRAP);
  lv_obj_set_width(blePairHint, LCD_W - 40);
  lv_obj_set_style_text_align(blePairHint, LV_TEXT_ALIGN_CENTER, 0);
  lv_obj_align(blePairHint, LV_ALIGN_CENTER, 0, 105);

  lv_obj_add_flag(blePairOverlay, LV_OBJ_FLAG_HIDDEN);
}

// Applies a state change once, rather than restyling on every frame.
static void applyBlePairingOverlayState(uint8_t state) {
  createBlePairingOverlay();
  if (!blePairOverlay) return;

  lv_color_t colour = blePairStateColour(state);
  lv_obj_set_style_border_color(blePairPulse, colour, 0);
  lv_obj_set_style_text_color(blePairGlyph, colour, 0);

  switch (state) {
    case BLE_PAIR_UI_ADVERTISING:
      lv_label_set_text(blePairGlyph, LV_SYMBOL_BLUETOOTH);
      lv_label_set_text(blePairTitle, "PAIRING");
      lv_label_set_text(blePairHint, "Select OpenRemote on your TV\nTap to cancel");
      break;
    case BLE_PAIR_UI_CONNECTING:
      lv_label_set_text(blePairGlyph, LV_SYMBOL_BLUETOOTH);
      lv_label_set_text(blePairTitle, "CONNECTING");
      lv_label_set_text(blePairHint, "Exchanging keys with the TV");
      break;
    case BLE_PAIR_UI_SUCCESS:
      lv_label_set_text(blePairGlyph, LV_SYMBOL_OK);
      lv_label_set_text(blePairTitle, "PAIRED");
      lv_label_set_text(blePairHint, "Ready to use");
      break;
    case BLE_PAIR_UI_FAILED:
      lv_label_set_text(blePairGlyph, LV_SYMBOL_CLOSE);
      lv_label_set_text(blePairTitle, "PAIRING FAILED");
      lv_label_set_text(blePairHint, blePairFailText(blePairUiFailReason));
      break;
    default: break;
  }
  lv_obj_align(blePairHint, LV_ALIGN_CENTER, 0, 105);

  if (state == BLE_PAIR_UI_OFF) {
    lv_obj_add_flag(blePairOverlay, LV_OBJ_FLAG_HIDDEN);
  } else {
    lv_obj_clear_flag(blePairOverlay, LV_OBJ_FLAG_HIDDEN);
    lv_obj_move_foreground(blePairOverlay);
  }
}

void serviceBlePairingOverlay(unsigned long now) {
  uint8_t requested = blePairUiRequest;

  if (requested != blePairUiState) {
    blePairUiState = requested;
    blePairUiStateSinceMs = now;
    applyBlePairingOverlayState(requested);
  }
  if (blePairUiState == BLE_PAIR_UI_OFF || !blePairOverlay) return;

  unsigned long held = now - blePairUiStateSinceMs;

  switch (blePairUiState) {
    case BLE_PAIR_UI_ADVERTISING:
    case BLE_PAIR_UI_CONNECTING: {
      // Same breathing ring as the voice overlay, so the two read as one
      // family. Connecting breathes faster to show it has moved on.
      uint16_t divisor = blePairUiState == BLE_PAIR_UI_CONNECTING ? 4U : 6U;
      uint16_t phase = (now / divisor) % 140U;
      int32_t size = phase <= 70U ? 88 + phase : 158 - (phase - 70U);
      lv_obj_set_size(blePairPulse, size, size);
      lv_obj_align(blePairPulse, LV_ALIGN_CENTER, 0, -16);
      lv_obj_set_style_border_opa(
        blePairPulse, static_cast<lv_opa_t>(LV_OPA_80 - ((size - 88) * 56 / 70)), 0);
      break;
    }
    case BLE_PAIR_UI_SUCCESS: {
      // The tick rings outward once and settles, then hands the screen back.
      int32_t size = held < 360UL ? 88 + (int32_t)(held * 70UL / 360UL) : 158;
      lv_obj_set_size(blePairPulse, size, size);
      lv_obj_align(blePairPulse, LV_ALIGN_CENTER, 0, -16);
      lv_obj_set_style_border_opa(
        blePairPulse,
        static_cast<lv_opa_t>(held < 360UL ? LV_OPA_COVER : LV_OPA_60), 0);
      if (held > 1600UL) {
        requestBlePairingOverlay(BLE_PAIR_UI_OFF, BLE_PAIR_FAIL_NONE);
        pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
      }
      break;
    }
    case BLE_PAIR_UI_FAILED: {
      lv_obj_set_size(blePairPulse, 128, 128);
      lv_obj_align(blePairPulse, LV_ALIGN_CENTER, 0, -16);
      lv_obj_set_style_border_opa(blePairPulse, LV_OPA_60, 0);
      // Long enough to read the reason, and tappable to dismiss sooner.
      if (held > 6000UL) {
        requestBlePairingOverlay(BLE_PAIR_UI_OFF, BLE_PAIR_FAIL_NONE);
        pendingUiRefresh = settingsView == SETTINGS_BLUETOOTH;
      }
      break;
    }
    default: break;
  }
}
