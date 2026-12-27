#include "ui/settings/wifi_password_page.h"

#include <Arduino.h>
#include <lvgl.h>
#include <ctype.h>

#include "network/wifi_profiles.h"
#include "power/display_sleep.h"
#include "ui/basic_controls.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/settings/omote_rows.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/wifi_page.h"
#include "ui/top_bar.h"
#include "ui/wallpaper.h"

static bool customKeyboardCaps = false;
static bool customKeyboardSymbols = false;

lv_obj_t *wifiPasswordArea = nullptr;

/*
  What has been typed into the Wi-Fi password field.

  Shift and the symbols key rebuild the settings page to redraw the keyboard
  with the other character set, which destroys the text area and builds a new
  one. Keeping the text only inside the widget meant it died with it - so a
  mixed-case password lost everything entered before the first shift.
*/
String wifiPasswordDraft;

/*
  Whether the password is being shown. Kept beside the draft and for the same
  reason: shift and the symbols key rebuild the page, and the field and its
  eye would otherwise come back masked every time.
*/
bool wifiPasswordVisible = false;
static lv_obj_t *wifiKeyboard = nullptr;

static void wifiKeyboardEvent(lv_event_t *e) {
  if (lv_event_get_code(e) != LV_EVENT_CLICKED || !wifiPasswordArea) return;
  const char *key = (const char *)lv_event_get_user_data(e);
  if (!key) return;

  if (strcmp(key, "<OK>") == 0) {
    String password = lv_textarea_get_text(wifiPasswordArea);
    wifiPasswordDraft = "";
    wifiPasswordVisible = false;
    connectSelectedWifi(password, true);
  } else if (strcmp(key, "<CANCEL>") == 0) {
    wifiPasswordDraft = "";
    wifiPasswordVisible = false;
    openSettingsView(SETTINGS_WIFI);
  } else if (strcmp(key, "<DEL>") == 0) {
    lv_textarea_del_char(wifiPasswordArea);
    wifiPasswordDraft = lv_textarea_get_text(wifiPasswordArea);
  } else if (strcmp(key, "<SPACE>") == 0) {
    lv_textarea_add_text(wifiPasswordArea, " ");
    wifiPasswordDraft = lv_textarea_get_text(wifiPasswordArea);
  } else if (strcmp(key, "<CAPS>") == 0 || strcmp(key, "<SYM>") == 0) {
    // Both rebuild the page to redraw the keyboard, which destroys the text
    // area - so the draft must be current before that happens.
    wifiPasswordDraft = lv_textarea_get_text(wifiPasswordArea);
    if (strcmp(key, "<CAPS>") == 0) customKeyboardCaps = !customKeyboardCaps;
    else customKeyboardSymbols = !customKeyboardSymbols;
    pendingUiRefresh = true;
  } else {
    lv_textarea_add_text(wifiPasswordArea, key);
    wifiPasswordDraft = lv_textarea_get_text(wifiPasswordArea);
  }
  lastWakeMs = millis();
}

static void addOmoteKeyboardTextRow(const char *keys, int count, int x, int y, int keyW, bool letters) {
  char label[2] = {0, 0};
  for (int i = 0; i < count; i++) {
    char c = keys[i];
    if (letters && customKeyboardCaps) c = toupper((unsigned char)c);
    label[0] = c;
    static char keyStore[64][2];
    static uint8_t keyIndex = 0;
    keyStore[keyIndex][0] = c;
    keyStore[keyIndex][1] = '\0';
    makeOmoteKeyboardKey(wifiKeyboard, wifiKeyboardEvent, label, keyStore[keyIndex],
                         x + i * (keyW + 2), y, keyW, 24);
    keyIndex = (keyIndex + 1) % 64;
  }
}

// Layout matches a reference keyboard the user liked: title + password field
// with a show/hide eye toggle, Cancel/Join pills above the grid, a dedicated
// symbols/backspace header row, and a shift + dismiss key flanking the space
// bar - reskinned with this project's own flat palette (0x303030/0x505050/
// 0x2196F3) rather than that reference's colours.
static void renderCompactWifiKeyboardOmote() {
  wifiKeyboard = lv_obj_create(content);
  lv_obj_remove_style_all(wifiKeyboard);
  // y=114/height=164, not 104/174 - the last row (space bar) only ever used
  // 164 of that 174, so this reclaims the same unused 10px lower instead of
  // changing any row position below.
  lv_obj_set_pos(wifiKeyboard, 0, 114);
  lv_obj_set_size(wifiKeyboard, 240, 164);
  lv_obj_set_style_bg_color(wifiKeyboard, lvRgb(0x30, 0x30, 0x30), 0);
  lv_obj_set_style_bg_opa(wifiKeyboard, LV_OPA_COVER, 0);
  lv_obj_set_style_radius(wifiKeyboard, 8, 0);
  lv_obj_set_style_pad_all(wifiKeyboard, 0, 0);
  lv_obj_clear_flag(wifiKeyboard, LV_OBJ_FLAG_SCROLLABLE);

  makeOmoteKeyboardKey(wifiKeyboard, wifiKeyboardEvent, customKeyboardSymbols ? "ABC" : "&123", "<SYM>", 4, 2, 40, 22);
  makeOmoteKeyboardKey(wifiKeyboard, wifiKeyboardEvent, LV_SYMBOL_BACKSPACE, "<DEL>", 196, 2, 40, 22);

  addOmoteKeyboardTextRow("1234567890", 10, 4, 28, 21, false);
  addOmoteKeyboardTextRow(customKeyboardSymbols ? "!@#$%^&*()" : "qwertyuiop", 10, 4, 56, 21, !customKeyboardSymbols);
  addOmoteKeyboardTextRow(customKeyboardSymbols ? "-_=+[]{};" : "asdfghjkl", 9, 15, 84, 21, !customKeyboardSymbols);

  makeOmoteKeyboardKey(wifiKeyboard, wifiKeyboardEvent, LV_SYMBOL_UP, "<CAPS>", 4, 112, 36, 24,
                       customKeyboardCaps ? lvRgb(0x21, 0x96, 0xF3) : lvRgb(0x50, 0x50, 0x50));
  // x=46/keyW=19 (not 44/21 like the rows above) leaves the "m" key ending at
  // x=193, clear of the Enter key starting at x=195 - reusing the wider
  // pitch from the rows above overlapped the two by ~10px.
  addOmoteKeyboardTextRow(customKeyboardSymbols ? ".,:?/\\'" : "zxcvbnm", 7, 46, 112, 19, !customKeyboardSymbols);
  makeOmoteKeyboardKey(wifiKeyboard, wifiKeyboardEvent, LV_SYMBOL_NEW_LINE, "<OK>", 195, 112, 41, 24,
                       lvRgb(0x21, 0x96, 0xF3));

  makeOmoteKeyboardKey(wifiKeyboard, wifiKeyboardEvent, "Space", "<SPACE>", 4, 140, 232, 24);
}

static void wifiPasswordVisibilityEvent(lv_event_t *e) {
  if (!wifiPasswordArea) return;
  bool wasHidden = lv_textarea_get_password_mode(wifiPasswordArea);
  wifiPasswordVisible = wasHidden;      // Remembered across the next rebuild.
  lv_textarea_set_password_mode(wifiPasswordArea, !wasHidden);
  lv_obj_t *icon = (lv_obj_t *)lv_event_get_user_data(e);
  if (icon) lv_label_set_text(icon, wasHidden ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN);
}

static void renderWifiPasswordPageOmote() {
  wifiPasswordArea = nullptr;
  if (findWifiProfile(selectedWifiSsid) >= 0) {
    // y=48, not 44 - a little more clearance under the back button per
    // feedback that the box was still touching it.
    lv_obj_t *nameCard = makeOmoteCard(content, 48, 32);
    makeLabel(nameCard, selectedWifiSsid.c_str(), 14, 8, &lv_font_montserrat_12, textPrimary());
    // An open network is saved with an empty password (see chooseWifiNetwork()/
    // saveWifiCredentials(ssid, "")), so an empty saved password reliably means
    // "open network" here rather than a real (never blank in practice) one.
    bool savedIsOpen = savedWifiPassword(selectedWifiSsid).isEmpty();
    makeLabel(content, savedIsOpen ? "This is a saved open network - no password required."
                                   : "A password is saved for this network.",
              10, 88, &lv_font_montserrat_10, textPrimary());
    lv_obj_t *useSaved = makeOmoteButton(content, savedIsOpen ? "Reconnect" : "Use saved password",
                                        8, 116, 224, 42, lvRgb(0x21, 0x96, 0xF3));
    lv_obj_add_event_cb(useSaved, useSavedWifiEvent, LV_EVENT_CLICKED, nullptr);
    lv_obj_t *forget = makeOmoteButton(content, savedIsOpen ? "Forget this network" : "Forget & enter password",
                                      8, 170, 224, 42, lvRgb(115, 38, 45));
    lv_obj_add_event_cb(forget, forgetSavedWifiEvent, LV_EVENT_CLICKED, nullptr);
    return;
  }

  // The SSID sits beside the back button (same row, x=58+) rather than
  // stacked below it as its own centred block - that was overlapping/
  // printing over the button, and this page has very little vertical room
  // to spare above the keyboard.
  lv_obj_t *titleLabel = makeLabel(content, selectedWifiSsid.c_str(), 58, 13,
                                    &lv_font_montserrat_12, textPrimary());
  lv_obj_set_width(titleLabel, 174);
  lv_label_set_long_mode(titleLabel, LV_LABEL_LONG_DOT);

  wifiPasswordArea = lv_textarea_create(content);
  lv_obj_set_pos(wifiPasswordArea, 8, 44);
  lv_obj_set_size(wifiPasswordArea, 184, 30);
  lv_textarea_set_one_line(wifiPasswordArea, true);
  lv_textarea_set_password_mode(wifiPasswordArea, !wifiPasswordVisible);
  lv_textarea_set_placeholder_text(wifiPasswordArea, "Wi-Fi password");
  // Both survive the rebuild that shift and the symbols key cause.
  lv_textarea_set_text(wifiPasswordArea, wifiPasswordDraft.c_str());
  lv_obj_set_style_bg_color(wifiPasswordArea, lvRgb(0x30, 0x30, 0x30), 0);
  lv_obj_set_style_bg_opa(wifiPasswordArea, LV_OPA_COVER, 0);
  lv_obj_set_style_border_width(wifiPasswordArea, 1, 0);
  lv_obj_set_style_border_color(wifiPasswordArea, lvRgb(0x50, 0x50, 0x50), 0);
  lv_obj_set_style_radius(wifiPasswordArea, 8, 0);
  lv_obj_set_style_text_color(wifiPasswordArea, textPrimary(), 0);

  lv_obj_t *eyeIcon = makeOmoteButton(content,
    wifiPasswordVisible ? LV_SYMBOL_EYE_CLOSE : LV_SYMBOL_EYE_OPEN,
    196, 44, 36, 30, lvRgb(0x30, 0x30, 0x30));
  lv_obj_t *eyeLabel = lv_obj_get_child(eyeIcon, 0);
  lv_obj_add_event_cb(eyeIcon, wifiPasswordVisibilityEvent, LV_EVENT_CLICKED, eyeLabel);

  makeOmoteKeyboardKey(content, wifiKeyboardEvent, "Cancel", "<CANCEL>", 8, 80, 108, 30);
  makeOmoteKeyboardKey(content, wifiKeyboardEvent, "Join", "<OK>", 124, 80, 108, 30, lvRgb(0x21, 0x96, 0xF3));

  renderCompactWifiKeyboardOmote();
}

void renderWifiPasswordPage() {
  setCinematicBackground(false);
  configureContent(42, 278, false);
  renderTopBar("Password", false);
  renderSettingsBackButton();
  // OMOTE layouts, drawn Stormy in style 2
  renderWifiPasswordPageOmote();
}
