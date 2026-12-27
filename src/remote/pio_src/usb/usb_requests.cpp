#include "usb/usb_requests.h"

#include <Arduino.h>
#include <lvgl.h>

#include "backup/backup_job.h"
#include "display/screenshot.h"
#include "model/runtime_pages.h"
#include "network/network_stack.h"
#include "power/display_sleep.h"
#include "ui/backup_overlay.h"
#include "ui/backup_progress.h"
#include "ui/brightness_panel.h"
#include "ui/charge_overlay.h"
#include "ui/device_picker.h"
#include "ui/page_strip.h"
#include "ui/page_ui.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/settings/display_page.h"
#include "ui/settings/settings_navigation.h"
#include "usb/usb_serial.h"
#include "widgets/widget_fullscreen.h"

/*
  WebConfig can be started and stopped over USB.

  It could only be reached by pressing through the LCD menu, so anything that
  needs the HTTP API - Studio, a test, a support session - needed someone
  standing at the remote to enable it first, and every firmware flash dropped
  it again. The request is a flag rather than the work itself because
  openSettingsView() deletes LVGL objects, and LVGL belongs to the Arduino loop
  on core 1 while USB commands are parsed elsewhere.
*/
volatile bool usbWebConfigStartRequest = false;

// ORUSB BRIGHTNESSPANEL and ORUSB SCREENSHOT - flagged here, done on the loop,
// which owns LVGL. The screenshot is raw little-endian RGB565 for ORUSB READ.
volatile bool usbBrightnessPanelRequest = false;
volatile bool usbScreenshotRequest = false;
unsigned long usbScreenshotAtMs = 0;

// ORUSB OVERLAYDEMO: shows the backup (1) or restore (2) overlay at a given
// percentage without a job, for screenshots; 0 hides it.
volatile bool usbOverlayDemoRequest = false;

// ORUSB CHARGEDEMO: shows the charging overlay as if a charger had just been
// connected, for screenshots - a real plug-in cannot be captured, because
// opening the USB port to take the screenshot resets the remote.
volatile bool usbChargeDemoRequest = false;

// ORUSB DEVICEPICKER: goes to Activities and opens the Devices picker, for
// screenshots.
volatile bool usbDevicePickerRequest = false;

// ORUSB WIDGETOPEN <n>: expands the n-th widget on the current page, as a tap
// would, for screenshots. -1 when nothing is asked for.
volatile int8_t usbWidgetOpenRequest = -1;
uint8_t usbOverlayDemoMode = 0;
uint8_t usbOverlayDemoPercent = 50;
static unsigned long usbOverlayDemoUntilMs = 0;

// ORUSB SETTINGS home|display|display-panel: jumps to a settings view for
// screenshots. display-panel also scrolls to the Panel card and opens the Wake
// dropdown once the page has rendered.
volatile bool usbSettingsNavRequest = false;
uint8_t usbSettingsNavTarget = 0;
uint8_t usbSettingsNavView = 0;   // the SettingsView to open
static unsigned long usbSettingsNavFollowUpMs = 0;
volatile bool usbWebConfigStopRequest = false;

/*
  Opens or closes the WebConfig page when USB asked for it. Runs from loop(),
  so openSettingsView() and the LVGL work it does are on the right core.
*/
void serviceUsbWebConfigRequest() {
  if (usbBrightnessPanelRequest) {
    usbBrightnessPanelRequest = false;
    if (displaySleeping) wakeDisplay();
    lastWakeMs = millis();
    if (!brightnessOverlay && !brightnessPanel) toggleBrightnessPanel();
  }
  if (usbSettingsNavRequest) {
    usbSettingsNavRequest = false;
    if (displaySleeping) wakeDisplay();
    lastWakeMs = millis();
    jumpToSettingsView((SettingsView)usbSettingsNavView);
    usbSettingsNavFollowUpMs = usbSettingsNavTarget >= 2 ? millis() + 700UL : 0;
  }
  // After the page has rendered: scroll to the bottom card and open Wake.
  if (usbSettingsNavFollowUpMs && (int32_t)(millis() - usbSettingsNavFollowUpMs) >= 0) {
    usbSettingsNavFollowUpMs = 0;
    if (content) {
      lv_obj_scroll_to_y(content, lv_obj_get_scroll_y(content) + lv_obj_get_scroll_bottom(content),
                         LV_ANIM_OFF);
      if (usbSettingsNavTarget == 2 && stormyWakeDropdown && lv_obj_is_valid(stormyWakeDropdown)) {
        lv_dropdown_open(stormyWakeDropdown);
      }
      lastWakeMs = millis();
    }
  }
  if (usbDevicePickerRequest) {
    usbDevicePickerRequest = false;
    if (displaySleeping) wakeDisplay();
    lastWakeMs = millis();
    // Activities is always page 1 of the strip, and its title opens the picker.
    if (pageCount > 1 && pageStrip) {
      currentPage = 1;
      bindPageUi(currentPage);
      lv_obj_set_tile(pageStrip, pageUi[currentPage].tile, LV_ANIM_OFF);
      configurePageStripDirections();
      if (!deviceModal) showDevicePicker();
    }
  }
  if (usbWidgetOpenRequest >= 0) {
    uint8_t index = (uint8_t)usbWidgetOpenRequest;
    usbWidgetOpenRequest = -1;
    if (displaySleeping) wakeDisplay();
    lastWakeMs = millis();
    openLiveWidgetForUsb(index);
  }
  if (usbChargeDemoRequest) {
    usbChargeDemoRequest = false;
    if (displaySleeping) wakeDisplay();
    // The same state serviceChargeOverlay() sets for a real connection, so the
    // overlay animates, times out after its seven seconds and closes on a tap.
    if (!backupOverlay) {
      showChargeOverlay();
      chargeOverlayWasSleeping = false;
      chargeOverlayShownMs = millis();
      lastWakeMs = chargeOverlayShownMs;
    }
  }
  if (usbOverlayDemoRequest) {
    usbOverlayDemoRequest = false;
    if (usbOverlayDemoMode == 0) {
      usbOverlayDemoUntilMs = 0;
      if (!sdBusyWithBackupJob()) hideBackupOverlay();
    } else if (!sdBusyWithBackupJob()) {
      if (displaySleeping) wakeDisplay();
      bool restoring = usbOverlayDemoMode == 2;
      // The same calls a real job makes, in the same order.
      showBackupOverlay(restoring, "Started from Studio");
      setLcdBackupStatus(restoring ? "Restoring full backup..." : "Creating full backup...");
      setLcdBackupPhaseFraction(restoring ? "Restoring files" : "Writing backup",
                                usbOverlayDemoPercent / 100.0f, 0.0f, 1.0f);
      usbOverlayDemoUntilMs = millis() + 20000UL;
      lastWakeMs = millis();
    }
  }
  // A demo overlay takes itself down; a real job's overlay is never touched.
  if (usbOverlayDemoUntilMs && (int32_t)(millis() - usbOverlayDemoUntilMs) >= 0) {
    usbOverlayDemoUntilMs = 0;
    if (!sdBusyWithBackupJob()) hideBackupOverlay();
  }
  if (usbScreenshotAtMs && (int32_t)(millis() - usbScreenshotAtMs) >= 0) {
    usbScreenshotAtMs = 0;
    usbScreenshotRequest = true;
  }
  if (usbScreenshotRequest) {
    usbScreenshotRequest = false;
    String error;
    size_t bytes = 0;
    uint16_t width = 0, height = 0;
    bool ok = saveLcdScreenshot(error, bytes, width, height);
    usbImportReply(Serial, ok
      ? String("{\"ok\":true,\"path\":\"") + LCD_SCREENSHOT_PATH + "\",\"width\":" +
        String(width) + ",\"height\":" + String(height) +
        ",\"format\":\"rgb565le\",\"bytes\":" + String((unsigned long)bytes) + "}"
      : String("{\"ok\":false,\"error\":\"") + error + "\"}");
  }
  if (usbWebConfigStartRequest) {
    usbWebConfigStartRequest = false;
    if (!webConfigQrPageActive()) {
      Serial.println("USB: opening WebConfig");
      /*
        jumpToWebConfigQr(), not openSettingsView() alone.

        webConfigQrPageActive() is true only when the settings PAGE is the one
        on screen AND its sub-view is the QR page. openSettingsView() sets the
        sub-view but leaves currentPage wherever it was, so on any normal page
        the request was accepted, the flag cleared, and nothing happened -
        active stayed false forever. This is the same helper the on-screen
        shortcut button uses, so the two paths land identically.
      */
      jumpToWebConfigQr(nullptr);
    }
  }
  if (usbWebConfigStopRequest) {
    usbWebConfigStopRequest = false;
    if (webConfigQrPageActive()) {
      Serial.println("USB: closing WebConfig");
      openSettingsView(SETTINGS_HOME);
    }
  }
}
