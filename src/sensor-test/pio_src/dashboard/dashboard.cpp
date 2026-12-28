#include "dashboard/dashboard.h"

#include <Arduino.h>
#include <string.h>

#include "core/version.h"
#include "dashboard/accelerometer_panel.h"
#include "dashboard/battery_panel.h"
#include "dashboard/dashboard_layout.h"
#include "dashboard/devices_panel.h"
#include "dashboard/microphone_meter.h"
#include "dashboard/microphone_panel.h"
#include "dashboard/touch_panel.h"
#include "display/colours.h"
#include "display/lcd.h"

// ---------------------------------------------------------------------------
// Live dashboard - every subsystem on one 240x320 screen
//
// Replaces the old page carousel. Everything that was spread over seven
// auto-advancing pages is visible at once, so a fault shows up next to
// everything that is working instead of having to be waited for.
//
// Drawing is split into a static pass and per-region updates. Redrawing the
// whole screen at 10Hz on a synchronous 8-bit parallel bus visibly tears and
// flickers, so the chrome is painted once and each value repaints only its own
// small rectangle.
// ---------------------------------------------------------------------------

static const char VERSION_LABEL[] = "v" SENSOR_TEST_VERSION;

static MicrophoneMeter microphoneMeter;

static void drawHeader() {
  gfx->fillRect(0, DASH_HEAD_Y, LCD_WIDTH, 20, C_HEADER);
  gfx->setTextSize(1);
  gfx->setTextColor(C_CYAN);
  gfx->setCursor(6, DASH_HEAD_Y + 6);
  gfx->print("OpenRemote Rev6 - live monitor");
  gfx->setCursor(LCD_WIDTH - 6 - 6 * (int)strlen(VERSION_LABEL), DASH_HEAD_Y + 6);
  gfx->print(VERSION_LABEL);
}

// Static chrome: painted once, then only values are repainted.
static void drawDashboardStatic() {
  gfx->fillScreen(C_BLACK);
  drawHeader();
  drawDevicesPanel();
  drawAccelerometerPanel();
  drawMicrophonePanel();
  drawBatteryPanel();
  drawTouchPanel();
}

void startDashboard() {
  microphoneMeter.start();
  drawDashboardStatic();
  updateDevicesPanel(microphoneMeter);
  updateAccelerometerPanel();
  updateBatteryPanel();
  updateMicrophonePanel(microphoneMeter);
}

// Touch is polled every pass so dragging stays smooth. Everything else is
// rate-limited: I2C reads and panel writes are the expensive part, and the
// numbers are unreadable if they update faster than the eye can follow.
void serviceDashboard() {
  unsigned long now = millis();
  microphoneMeter.sample();
  updateTouchPanel();

  static unsigned long nextMicMs = 0, nextAccMs = 0, nextBattMs = 0, nextDevMs = 0;
  if (now >= nextAccMs) {
    updateAccelerometerPanel();
    nextAccMs = now + 120;
  }
  if (now >= nextMicMs) {
    updateMicrophonePanel(microphoneMeter);
    nextMicMs = now + 100;
  }
  if (now >= nextBattMs) {
    updateBatteryPanel();
    nextBattMs = now + 1000;
  }
  if (now >= nextDevMs) {
    updateDevicesPanel(microphoneMeter);
    microphoneMeter.resetPeak();
    nextDevMs = now + 2000;
  }
}
