#pragma once

#include <Arduino.h>

// Pairing progress overlay.
//
// Split deliberately across two owners. The BLE callbacks below run on the
// NimBLE host task, not the LVGL task, so they must never touch an lv_obj_t -
// that is the same cross-task mistake that corrupted the heap in 3.44. They
// only ever publish a requested state here; serviceBlePairingOverlay(), which
// runs from loop() on the LVGL task, is the sole owner of every widget.
//
// The reason is an enum rather than a string so there is nothing to tear
// between the two tasks; the UI side maps it to text.
enum BlePairUiState : uint8_t {
  BLE_PAIR_UI_OFF = 0,
  BLE_PAIR_UI_ADVERTISING,
  BLE_PAIR_UI_CONNECTING,
  BLE_PAIR_UI_SUCCESS,
  BLE_PAIR_UI_FAILED,
};

enum BlePairFailReason : uint8_t {
  BLE_PAIR_FAIL_NONE = 0,
  BLE_PAIR_FAIL_TIMEOUT,
  BLE_PAIR_FAIL_AUTH,
  BLE_PAIR_FAIL_LINK_LOST,
  BLE_PAIR_FAIL_STACK,
  BLE_PAIR_FAIL_CANCELLED,
};

extern volatile uint8_t blePairUiRequest;

void requestBlePairingOverlay(BlePairUiState state, BlePairFailReason reason);
void serviceBlePairingOverlay(unsigned long now);
