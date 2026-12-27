#include "ui/settings/bluetooth_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_hid.h"
#include "bluetooth/bluetooth_pairing.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/home_page.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

static void bluetoothForgetEvent(lv_event_t *e) {
  forgetBluetoothPairing();
  pendingUiRefresh = true;
}

static void renderBluetoothPageOmote() {
  // y=44, not 4 - the back button occupies (8,6)-(50,36) in this same
  // content object, and starting a card at y=4 drew over it and hid it.
  lv_obj_t *statusCard = makeOmoteCard(content, 44, 120);
  const char *state = !bluetoothOn ? "Bluetooth is off" :
    bleConnected ? "Connected to streamer" :
    (blePairingMode ? "Ready to pair" : (bleBonded ? "Paired - waiting to reconnect" : "Not paired"));
  lv_obj_t *stateLabel = makeLabel(statusCard, state, 14, 10, &lv_font_montserrat_16,
            bleConnected ? lvRgb(0x21, 0x96, 0xF3) : textPrimary());
  // "Paired - waiting to reconnect" doesn't fit the card width at 16pt and
  // was clipping off the right edge with no width/long-mode set at all.
  lv_obj_set_width(stateLabel, 196);
  lv_label_set_long_mode(stateLabel, LV_LABEL_LONG_DOT);
  makeLabel(statusCard, BLE_HID_NAME, 14, 42, &lv_font_montserrat_12, textPrimary());
  lv_obj_t *l1 = makeLabel(statusCard, "On Chromecast open Settings >", 14, 66,
                           &lv_font_montserrat_10, textPrimary());
  lv_obj_set_style_text_opa(l1, LV_OPA_60, 0);
  lv_obj_t *l2 = makeLabel(statusCard, "Remotes & Accessories > Pair", 14, 82,
                           &lv_font_montserrat_10, textPrimary());
  lv_obj_set_style_text_opa(l2, LV_OPA_60, 0);
  lv_obj_t *l3 = makeLabel(statusCard, "remote, then choose OpenRemote HID.", 14, 98,
                           &lv_font_montserrat_10, textPrimary());
  lv_obj_set_style_text_opa(l3, LV_OPA_60, 0);

  int y = 174;
  lv_obj_t *pair = makeOmoteButton(content, bleBonded ? "Pair another" : "Start pairing",
                                    12, y, 216, 42, lvRgb(0x21, 0x96, 0xF3));
  lv_obj_add_event_cb(pair, bluetoothPairEvent, LV_EVENT_CLICKED, nullptr);
  y += 50;

  // See the classic renderer: shown even when bleBonded is false, because the
  // stored bonds that fill NimBLE's 3-bond limit outlive that flag.
  {
    lv_obj_t *forget = makeOmoteButton(content,
                                       bleBonded ? "Forget pairing" : "Clear pairing data",
                                       12, y, 216, 38, lvRgb(115, 38, 45));
    lv_obj_add_event_cb(forget, bluetoothForgetEvent, LV_EVENT_CLICKED, nullptr);
  }
}

void renderBluetoothPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  renderTopBar("Bluetooth", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
  renderBluetoothPageOmote();
}
