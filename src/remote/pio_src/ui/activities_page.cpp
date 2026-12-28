#include "ui/activities_page.h"

#include <Arduino.h>
#include <lvgl.h>

#include "display/lcd_panel.h"
#include "model/runtime_storage.h"
#include "model/runtime_theme.h"
#include "power/display_sleep.h"
#include "settings/user_settings.h"
#include "ui/basic_controls.h"
#include "ui/debug_overlay.h"
#include "ui/icon_cache.h"
#include "ui/navigation.h"
#include "ui/omote_controls.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/top_bar.h"
#include "ui/usb_connected_screen.h"
#include "ui/wallpaper.h"
#include "usb/usb_serial.h"
#include "widgets/widget_auto_hide.h"
#include "widgets/widget_tile.h"

char activitiesThemePath[72] = "";

ActivitiesWidget activitiesWidgets[MAX_ACTIVITIES_WIDGETS];
uint8_t activitiesWidgetCount = 0;

void activityCardEvent(lv_event_t *e) {
  // Opened from loop() once the finger is up: it rebuilds the page this card is on.
  pendingActivityOpen = (int8_t)(intptr_t)lv_event_get_user_data(e);
  lastWakeMs = millis();
}

uint8_t activityCardIconPixels() {
  return constrain((int)map(activityIconSize, 20, 64, 22, 40), 22, 40);
}

int activityCardPixels(uint8_t iconSize) {
  return max(44, (int)iconSize + 6);
}

// Where the Activities list starts, matching the tile pages' own content top
// so the clock pill sits above every page's scrollable area alike.
static const int ACTIVITIES_CONTENT_TOP = 42;

void renderActivitiesPage() {
  applyRuntimeTheme(activitiesThemePath);
  /*
    Below the title bar, not behind it.

    This page used to span the whole screen, which was harmless while it could
    not scroll - nothing was ever drawn up there. Once it could scroll, the
    cards and widgets slid straight under the clock pill, because LVGL clips a
    child to its parent and the parent covered the bar. Starting the content
    where every other page starts it makes the bar an edge the list disappears
    behind, which is what it looks like everywhere else.
  */
  configureContent(ACTIVITIES_CONTENT_TOP, LCD_H - ACTIVITIES_CONTENT_TOP, true);
  // configureContent() clears LV_OBJ_FLAG_SCROLLABLE, and unlike
  // renderActivityPage()/renderDevicePage() this function never put it back -
  // so the Activities list simply could not scroll, at any length. Add enough
  // activities (or a widget, which eats one or two rows before the first card) and
  // everything past the bottom of the screen was unreachable. Scrolling is
  // switched back off at the end by finaliseActivitiesPageScrolling() when the
  // page fits, so a short list still behaves as a fixed screen.
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLLABLE);
  lv_obj_add_flag(content, LV_OBJ_FLAG_SCROLL_MOMENTUM);
  lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLL_ELASTIC);
  lv_obj_set_scroll_dir(content, LV_DIR_VER);
  lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_ACTIVE);
  renderTopBar("Activities", true);

  if (usbStudioLinkActive()) {
    usbConnectedScreenShown = true;
    renderUsbConnectedScreen();
    return;
  }
  usbConnectedScreenShown = false;

  if (ACTIVITY_COUNT == 0) {
    makeOpenRemoteLogoEmblem(content, LCD_W / 2, 96, 76);

    lv_obj_t *heading = makeLabel(content, "No Activities Yet", 0, 150,
                                  &lv_font_montserrat_16, textPrimary());
    lv_obj_set_width(heading, LCD_W);
    lv_obj_set_style_text_align(heading, LV_TEXT_ALIGN_CENTER, 0);

    lv_obj_t *subtitle = makeLabel(content, "Set up your activities in WebConfig", 0, 178,
                                   &lv_font_montserrat_12, textPrimary());
    lv_obj_set_width(subtitle, LCD_W);
    lv_obj_set_style_text_align(subtitle, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_opa(subtitle, LV_OPA_60, 0);

    lv_obj_t *qrButton = makeOmoteButton(content, "Open WebConfig", (LCD_W - 168) / 2, 214, 168, 40,
                                        lvRgb(0x2F, 0x8C, 0xFF));
    lv_obj_add_event_cb(qrButton, jumpToWebConfigQr, LV_EVENT_CLICKED, nullptr);
    return;
  }

  /*
    Measured from the top of the content area now that it begins below the
    title bar, so the first row lands in exactly the same place on screen as
    it did before - the theme's split is still an absolute position, and this
    converts it. The floor of zero matters for a theme whose split sits above
    the bar: without it the first row would be pushed off the top of its own
    parent and clipped away entirely.
  */
  int activitiesOrigin = activeRuntimeThemeStyle
    ? max(0, (int)activeRuntimeThemeStyle->split + 4 - ACTIVITIES_CONTENT_TOP)
    : (104 - ACTIVITIES_CONTENT_TOP);

  /*
    Widgets first, then the sliders flow into whatever rows are left. A large
    widget covers two rows and a slim one a single row, so an activity never
    lands underneath one -
    which is what the designer draws.
  */
  bool rowTaken[24] = {};
  for (uint8_t w = 0; w < activitiesWidgetCount; w++) {
    uint8_t row = activitiesWidgets[w].row;
    if (row + 1 >= (uint8_t)(sizeof(rowTaken) / sizeof(rowTaken[0]))) continue;
    rowTaken[row] = true;
    if (!activitiesWidgets[w].slim) rowTaken[row + 1] = true;
    makeWidgetTile((uint8_t)(row * 3), activitiesWidgets[w].kind,
                   activitiesWidgets[w].custom, activitiesWidgets[w].slim, activitiesOrigin,
                   activitiesWidgets[w].autoHide);
  }

  uint8_t activityRow = 0;
  for (uint8_t i = 0; i < ACTIVITY_COUNT; i++) {
    while (activityRow < sizeof(rowTaken) / sizeof(rowTaken[0]) && rowTaken[activityRow]) {
      activityRow++;
    }
    uint8_t iconSize = activityCardIconPixels();
    int cardHeight = activityCardPixels(iconSize);
    int rowPitch = 52;
    lv_obj_t *card = lv_obj_create(content);
    int cardStart = activitiesOrigin;
    lv_obj_set_pos(card, 8, cardStart + activityRow * rowPitch);
    activityRow++;
    registerSplitDiagnosticAnchor(card);
    lv_obj_set_size(card, 224, cardHeight);
    lv_color_t cardColour = activeRuntimeThemeStyle
      ? lv_color_hex(activeRuntimeThemeStyle->glassColour) : lvRgb(92, 46, 28);
    lv_opa_t cardOpacity = activeRuntimeThemeStyle
      ? (lv_opa_t)activeRuntimeThemeStyle->glassOpacity : (lv_opa_t)58;
    bool themeAllowsBoundary = !activeRuntimeThemeStyle || activeRuntimeThemeStyle->glassEnabled;
    bool showCard = activities[i].boxMode == 1 ||
      (activities[i].boxMode == 0 && activityBoxesEnabled && themeAllowsBoundary);
    stylePanel(card, cardColour, lv_color_white(), cardOpacity);
    lv_obj_set_style_bg_opa(card, showCard ? cardOpacity : LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(card, showCard ? LV_OPA_50 : LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(card, showCard ? 1 : 0, 0);
    lv_obj_set_style_radius(card, 9, 0);
    lv_obj_set_style_pad_all(card, 0, 0);
    // Not scrollable, so a drag that starts on the card scrolls or swipes the
    // page, which also cancels the tap.
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *iconBox = lv_obj_create(card);
    lv_obj_remove_style_all(iconBox);
    lv_obj_set_pos(iconBox, 4, 3);
    lv_obj_set_size(iconBox, iconSize, iconSize);
    lv_obj_set_style_radius(iconBox, 8, 0);
    lv_obj_set_style_bg_opa(iconBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_opa(iconBox, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(iconBox, 0, 0);
    lv_obj_clear_flag(iconBox, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(iconBox, LV_OBJ_FLAG_SCROLLABLE);

    if (activities[i].iconPath && activities[i].iconPath[0]) {
      lv_obj_t *icon = lv_img_create(iconBox);
      lv_img_set_src(icon, cachedPageIconSource(activities[i].iconPath));
      lv_img_set_zoom(icon, (uint16_t)(256UL * max(14, (int)iconSize - 6) / 64UL));
      lv_obj_center(icon);
      lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    } else {
      lv_obj_t *icon = lv_label_create(iconBox);
      lv_label_set_text(icon, LV_SYMBOL_PLAY);
      lv_obj_set_style_text_font(icon, &lv_font_montserrat_16, 0);
      lv_obj_set_style_text_color(icon, textPrimary(), 0);
      lv_obj_center(icon);
      lv_obj_clear_flag(icon, LV_OBJ_FLAG_CLICKABLE);
    }

    lv_obj_add_event_cb(card, activityCardEvent, LV_EVENT_SHORT_CLICKED, (void *)(intptr_t)i);

    int textX = iconSize + 14;
    int nameY = max(3, (cardHeight - 36) / 2);
    lv_obj_t *name = makeLabel(card, activities[i].name, textX, nameY,
                               fontForSize(activityTextSize), textPrimary());
    lv_obj_set_width(name, max(72, 185 - textX));
    lv_label_set_long_mode(name, LV_LABEL_LONG_DOT);
    lv_obj_clear_flag(name, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_t *instruction = makeLabel(card, "Tap to activate", textX, nameY + 22,
                                      &lv_font_montserrat_10, textPrimary());
    lv_obj_set_style_text_opa(instruction, (lv_opa_t)166, 0);
    lv_obj_clear_flag(instruction, LV_OBJ_FLAG_CLICKABLE);

    lv_obj_t *chevron = makeLabel(card, LV_SYMBOL_RIGHT,
                                   205, (cardHeight - 16) / 2,
                                   &lv_font_montserrat_12, textPrimary());
    lv_obj_set_style_text_opa(chevron, LV_OPA_40, 0);
    lv_obj_clear_flag(chevron, LV_OBJ_FLAG_CLICKABLE);
  }

  captureAutoHideLayout();   // before scrolling is measured, so it sees the collapsed page
  finaliseActivitiesPageScrolling();
}

// The Activities list is a plain stack of cards, not the calibrated tile grid
// finaliseRemotePageScrolling() exists to reposition, so it gets the simple
// half: a little breathing room at the end of a real scroll, and no scrolling
// at all when everything already fits.
void finaliseActivitiesPageScrolling() {
  lv_obj_set_style_pad_bottom(content, 0, 0);
  lv_obj_update_layout(content);
  if (lv_obj_get_scroll_bottom(content) <= 0) {
    lv_obj_clear_flag(content, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_OFF);
    lv_obj_scroll_to_y(content, 0, LV_ANIM_OFF);
    return;
  }
  lv_obj_set_style_pad_bottom(content, 10, 0);
}
