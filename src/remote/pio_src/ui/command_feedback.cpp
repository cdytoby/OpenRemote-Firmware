#include "ui/command_feedback.h"

#include <Arduino.h>
#include <lvgl.h>

#include "ui/status_bar.h"

static unsigned long commandFeedbackUntilMs = 0;
static bool commandFeedbackActive = false;

static volatile bool commandFeedbackWanted = false;

static void applyCommandFeedbackStyle(bool active) {
  lv_color_t red = lv_color_hex(0xFF453A);
  lv_color_t idle = lv_color_white();
  if (statusPill && lv_obj_is_valid(statusPill)) {
    lv_obj_set_style_bg_color(statusPill, active ? lv_color_hex(0x5A0000) : lv_color_black(), 0);
    lv_obj_set_style_bg_opa(statusPill, active ? LV_OPA_COVER : (lv_opa_t)115, 0);
    lv_obj_set_style_border_color(statusPill, active ? red : idle, 0);
    lv_obj_set_style_border_opa(statusPill, active ? LV_OPA_COVER : (lv_opa_t)64, 0);
  }
  if (clockLabel && lv_obj_is_valid(clockLabel)) {
    lv_obj_set_style_text_color(clockLabel, active ? red : lv_color_white(), 0);
  }
  for (lv_obj_t *icon : {statusWifiIcon, statusBluetoothIcon}) {
    if (icon && lv_obj_is_valid(icon)) {
      lv_obj_set_style_text_color(icon, active ? red : lv_color_white(), 0);
    }
  }
  if (statusBattery && lv_obj_is_valid(statusBattery)) {
    lv_obj_set_style_border_color(statusBattery, active ? red : idle, 0);
  }
  if (batteryFill && lv_obj_is_valid(batteryFill)) {
    lv_obj_set_style_bg_color(batteryFill, active ? red : lv_color_make(166, 255, 184), 0);
  }
  if (statusBatteryTerminal && lv_obj_is_valid(statusBatteryTerminal)) {
    lv_obj_set_style_bg_color(statusBatteryTerminal, active ? red : lv_color_white(), 0);
  }
}

/*
  Only records that the pill should flash. The LVGL work happens in
  serviceCommandFeedback(), on the Arduino loop, because this function is also
  reached from the HTTP task.

  It used to change the style and call lv_refr_now() inline, which was fine
  from a keypress but not from WebConfig: /api/command/test runs on core 0
  while lv_timer_handler() is running on core 1, so two tasks ended up inside
  LVGL at once. LVGL is not thread safe, and its scratch-buffer allocator was
  the casualty - a few commands sent from WebConfig and the remote died with

    CORRUPT HEAP: Bad head at 0x3c3849a4. Expected 0xabba1234 got 0x3c280014
    assert failed: multi_heap_free multi_heap_poisoning.c:279

  detected in lv_mem_buf_free_all() during the display refresh, nowhere near
  the code that actually caused it. The rule this broke is already written down
  beside serviceUiDuringLongHttpTransfer(): LVGL, touch and keypad belong
  exclusively to the loop on core 1.

  Deferring costs one loop iteration of latency, which is not perceptible.
*/
void flashCommandFeedback() {
  commandFeedbackWanted = true;
}

static const uint32_t COMMAND_FEEDBACK_MS = 240UL;

void serviceCommandFeedback(unsigned long now) {
  // The state change and the redraw, both on the LVGL task. lv_refr_now() is a
  // synchronous full-screen repaint, so it stays inside the "not already lit"
  // branch: a held repeat would otherwise pay for a complete redraw on every
  // press to paint a pill that already looks exactly right.
  if (commandFeedbackWanted) {
    commandFeedbackWanted = false;
    if (!commandFeedbackActive) {
      commandFeedbackActive = true;
      applyCommandFeedbackStyle(true);
      lv_refr_now(nullptr);
    }
    // Start the visible interval here, after the command path has returned to
    // the LVGL loop. IrSender.sendRaw() is synchronous and can occupy more
    // than the old entire 80 ms interval, leaving only a one-frame red blink.
    // A held repeat reaches this branch again and extends the same steady
    // indication without forcing another full-screen redraw.
    now = millis();
    commandFeedbackUntilMs = now + COMMAND_FEEDBACK_MS;
  }
  if (!commandFeedbackActive || (int32_t)(now - commandFeedbackUntilMs) < 0) return;
  commandFeedbackActive = false;
  applyCommandFeedbackStyle(false);
}
