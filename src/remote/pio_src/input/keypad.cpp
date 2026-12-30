#include "input/keypad.h"

#include <Arduino.h>
#include <lvgl.h>

#include "bluetooth/bluetooth_hid.h"
#include "control/activity_sequence.h"
#include "control/leave_activity.h"
#include "control/held_commands.h"
#include "hardware/pins.h"
#include "input/physical_buttons.h"
#include "input/tca8418.h"
#include "model/device.h"
#include "model/physical_binding.h"
#include "model/runtime_storage.h"
#include "power/bluetooth_idle.h"
#include "power/display_sleep.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"
#include "ui/button_test.h"
#include "ui/navigation.h"
#include "ui/physical_nav.h"
#include "ui/settings/settings_navigation.h"
#include "ui/voice_overlay.h"

static bool hardwarePowerHeld = false;
static bool hardwarePowerLongTriggered = false;
static unsigned long hardwarePowerPressedMs = 0;

static bool physicalStopHeld = false;
static bool physicalForwardHeld = false;

// Red + Blue held together restores a known-good display configuration and
// reboots - the way back from a panel setting that made the screen unreadable,
// which is exactly the state in which the on-screen menus cannot be used to
// undo it. Seven seconds, matching the hardware power button's own long hold,
// because two adjacent colour keys are easy to catch by accident.
bool physicalRedHeld = false;
bool physicalBlueHeld = false;

// Power (S17) is not in the matrix, see initTca8418().
static const uint8_t POWER_SWITCH_NUMBER = 17;

void serviceHardwarePowerHold(unsigned long now) {
  if (!hardwarePowerHeld || hardwarePowerLongTriggered ||
      (uint32_t)(now - hardwarePowerPressedMs) < 7000UL) return;
  // The release may still be unread, or lost: the keypad chip keeps only ten
  // events while the loop is held up. So ask whether the button is down now.
  uint8_t unreadEvents = 0;
  uint8_t rowLevels = 0;
  if (!tcaReadRegister(0x03, unreadEvents) || (unreadEvents & 0x0F) ||
      !tcaReadRegister(0x14, rowLevels)) return;
  if (rowLevels & 0x20) {   // ROW5, low while pressed
    hardwarePowerHeld = false;
    return;
  }
  hardwarePowerLongTriggered = true;
  Serial.println("Hardware power held for seven seconds: rebooting");
  flushSettingsToCard();
  Serial.flush();
  delay(40);
  ESP.restart();
}

// Who a physical button belongs to: an open device page first, then the
// activity's active device button if that device has the button assigned, then
// the activity itself.
static PhysicalBinding *activePhysicalBinding(uint8_t buttonIndex) {
  if (activeDevice >= 0 && activeDevice < DEVICE_COUNT) {
    return &devices[activeDevice].physicalBindings[buttonIndex];
  }
  if (activeActivity < 0 || activeActivity >= ACTIVITY_COUNT) return nullptr;
  if (activeDeviceButton >= 0 && activeDeviceButton < DEVICE_COUNT) {
    PhysicalBinding &binding = devices[activeDeviceButton].physicalBindings[buttonIndex];
    if (binding.assigned()) return &binding;
  }
  return &activities[activeActivity].physicalBindings[buttonIndex];
}

static DeviceCommand *boundCommand(const PhysicalBinding *binding) {
  if (!binding || binding->deviceIndex >= DEVICE_COUNT ||
      binding->commandIndex >= devices[binding->deviceIndex].commandCount) return nullptr;
  return &devices[binding->deviceIndex].commands[binding->commandIndex];
}

// Does what a button is assigned to. Its release ends it, see serviceKeypad().
static void startButtonAction(uint8_t buttonIndex, uint8_t key, unsigned long now) {
  PhysicalBinding *binding = activePhysicalBinding(buttonIndex);
  DeviceCommand *command = boundCommand(binding);
  if (heldVoiceSearchCommand && !heldVoiceSearchFromTouch &&
      heldVoiceSearchPhysicalKey && heldVoiceSearchPhysicalKey != key) {
    Serial.printf("Voice Search: physical key %u replaced by key %u\n",
                  heldVoiceSearchPhysicalKey, key);
    endVoiceSearchHold();
  }
  if (binding && binding->leavesActivity) {
    leaveActivity();
    return;
  }
  if (binding && binding->macroIndex < MACRO_COUNT) {
    activateMacro(binding->macroIndex);
    return;
  }
  beginHeldIrCommand(command, false);
  if (heldVoiceSearchCommand == command && !heldVoiceSearchFromTouch) {
    heldVoiceSearchPhysicalKey = key;
    physicalVoiceOverlayShowAfterMs = now + 180UL;
    Serial.printf("Voice Search: physical key %u pressed\n", key);
  }
}

// A button that is down but has not done anything yet, because of the minimum
// or maximum press time.
struct WaitingPress {
  bool waiting;
  uint8_t key;
  unsigned long readMs;     // when the press was read
  unsigned long beforeMs;   // the last look at the keypad before that
};
static WaitingPress waitingPresses[PHYSICAL_BUTTON_COUNT];

// With a maximum, only the release tells whether the press was too long. Voice
// search is held for as long as one speaks, so the maximum does not apply.
static bool actsOnRelease(uint8_t buttonIndex) {
  return buttonMaxPressMs && !isVoiceSearchCommand(boundCommand(activePhysicalBinding(buttonIndex)));
}

// Starts the buttons that have been down for long enough. Without a minimum and
// maximum that is at once.
static void serviceWaitingPresses(unsigned long now) {
  for (uint8_t i = 0; i < PHYSICAL_BUTTON_COUNT; i++) {
    WaitingPress &press = waitingPresses[i];
    if (!press.waiting) continue;
    if (physicalSettingsPageActive()) {
      press.waiting = false;   // opened meanwhile, such as by Stop + Forward
    } else if (!actsOnRelease(i) && (uint32_t)(now - press.readMs) >= buttonMinPressMs) {
      press.waiting = false;
      startButtonAction(i, press.key, now);
    }
  }
}

// Whether a button released before it did anything still counts. The keypad chip
// does not say when a button went down. If the remote was asleep or busy, the
// press may be older than its reading, so it gets the benefit of the doubt.
static bool releasedInTime(uint8_t buttonIndex, unsigned long now) {
  const WaitingPress &press = waitingPresses[buttonIndex];
  uint32_t held = now - press.readMs;
  bool longEnough = (uint32_t)(now - press.beforeMs) >= buttonMinPressMs;
  bool tooLong = actsOnRelease(buttonIndex) && held > buttonMaxPressMs;
  if (longEnough && !tooLong) return true;
  Serial.printf("Button: press of %lu ms ignored, too %s\n",
                (unsigned long)held, tooLong ? "long" : "short");
  return false;
}

void serviceKeypad(unsigned long now) {
  if (!tca8418Ready) return;
  static unsigned long lastLookMs = 0;
  unsigned long previousLookMs = lastLookMs;
  lastLookMs = now;
  bool pollPhysicalVoice = heldVoiceSearchCommand &&
                           !heldVoiceSearchFromTouch &&
                           heldVoiceSearchPhysicalKey;
  if (digitalRead(PIN_TCA_INT) != LOW && !pollPhysicalVoice) {
    serviceWaitingPresses(now);
    return;
  }
  uint8_t eventCount = 0;
  if (!tcaReadRegister(0x03, eventCount)) return;
  eventCount &= 0x0F;
  if (!eventCount) {
    if (digitalRead(PIN_TCA_INT) == LOW) clearTca8418Interrupts();
    serviceWaitingPresses(now);
    return;
  }
  for (uint8_t i = 0; i < eventCount; i++) {
    uint8_t event = 0;
    if (!tcaReadRegister(0x04, event)) break;
    bool pressed = (event & 0x80) != 0;
    uint8_t key = event & 0x7F;
    if (key == 0) continue;
    uint8_t switchNumber = POWER_SWITCH_NUMBER;
    if (key != 102) {
      uint8_t row = (key - 1) / 10;
      uint8_t col = (key - 1) % 10;
      if (row >= 5 || col >= 5) continue;
      switchNumber = (4 - row) * 5 + col + 1;
    }
    int8_t buttonIndex = physicalButtonIndexForSwitch(switchNumber);
    if (buttonIndex < 0) continue;
    if (buttonTestModeActive()) {
      if (displaySleeping && pressed) wakeDisplay();
      if (pressed) beginButtonTest(buttonIndex, PHYSICAL_BUTTON_NAMES[buttonIndex]);
      else endButtonTest(buttonIndex);
      continue;
    }

    // Holding Power also reboots, see serviceHardwarePowerHold(). The press
    // still does what the button is assigned to.
    if (key == 102) {
      hardwarePowerHeld = pressed;
      if (pressed) {
        hardwarePowerLongTriggered = false;
        hardwarePowerPressedMs = now;
      }
    }

    // Stop (0) + Forward (3) held together, from anywhere, jumps straight
    // into Settings and locks touch out - see enterPhysicalSettingsNav().
    // This does not delay or suppress either button's own normal press
    // below: holding both together still fires whatever Stop and Forward
    // are each individually bound to, exactly as if pressed separately, in
    // addition to triggering the combo. Buffering the individual presses to
    // avoid that would add latency to every ordinary Stop/Forward press,
    // which is worse than the combo also firing two harmless commands.
    if (buttonIndex == 0) physicalStopHeld = pressed;
    if (buttonIndex == 3) physicalForwardHeld = pressed;
    // Red (19) + Blue (22), timed by serviceDisplayRescueCombo(). Tracked the
    // same way as the combo above and with the same consequence: both buttons
    // still fire whatever they are individually bound to. Buffering them to
    // suppress that would put latency on every ordinary colour-key press.
    // Both sit below the button-test branch, which `continue`s before reaching
    // here, so testing buttons cannot trip the rescue.
    if (buttonIndex == 19) physicalRedHeld = pressed;
    if (buttonIndex == 22) physicalBlueHeld = pressed;
    if (pressed && physicalStopHeld && physicalForwardHeld && !physicalSettingsPageActive()) {
      enterPhysicalSettingsNav();
    }

    bool settingsPageShowing = physicalSettingsPageActive();

    // While Settings is on screen - reached via the combo above, or a normal
    // touch tap into it - D-pad/OK/Back/Menu/Return navigate it instead.
    // This does not `continue`: it runs alongside the normal binding lookup
    // below, which is what stops these same buttons from also firing a
    // bound command - see the settingsPageShowing guard further down.
    if (settingsPageShowing) {
      if (pressed) physicalNavLastKeyMs = now;
      switch (buttonIndex) {
        // See physicalNavFocusedDropdownOpen()'s comment: an open dropdown
        // needs true LV_KEY_UP/DOWN to scroll its own list; everywhere else
        // NEXT/PREV moves between rows as normal.
        case 6:
          physicalNavCurrentKey = physicalNavFocusedDropdownOpen() ? LV_KEY_UP : LV_KEY_PREV;
          physicalNavCurrentPressed = pressed;
          break;  // D-pad Up
        case 7:
          physicalNavCurrentKey = physicalNavFocusedDropdownOpen() ? LV_KEY_DOWN : LV_KEY_NEXT;
          physicalNavCurrentPressed = pressed;
          break;  // D-pad Down
        case 8:
          physicalNavCurrentKey = physicalNavFocusedWantsLeftRight() ? LV_KEY_LEFT : LV_KEY_PREV;
          physicalNavCurrentPressed = pressed;
          break;  // D-pad Left
        case 9:
          physicalNavCurrentKey = physicalNavFocusedWantsLeftRight() ? LV_KEY_RIGHT : LV_KEY_NEXT;
          physicalNavCurrentPressed = pressed;
          break;  // D-pad Right
        case 10: physicalNavCurrentKey = LV_KEY_ENTER; physicalNavCurrentPressed = pressed; break;  // OK
        // Menu and Return are deliberately not wired to anything special -
        // Back alone does both jobs: one press per level, subpage -> Home,
        // then a second press from Home itself exits to Activities.
        case 11:
          if (pressed) {
            if (settingsView != SETTINGS_HOME) openSettingsView(SETTINGS_HOME);
            else exitPhysicalSettingsNav();
          }
          break;
        default: break;
      }
    }

    WaitingPress &press = waitingPresses[buttonIndex];
    if (pressed) {
      // Every physical button press resets the sleep countdown, not just
      // ones that actually wake an already-sleeping display - previously
      // lastWakeMs (the sleep-timeout reference point) was only touched
      // inside wakeDisplay(), so pressing buttons on an already-awake
      // remote did nothing to defer the timeout and it could sleep out
      // from under active use.
      lastWakeMs = now;
      if (displaySleeping) wakeDisplay();
      // Only the START of a new command is gated on settingsPageShowing -
      // the release side below always runs, so a command whose press fired
      // just before Settings opened (the combo's own Stop/Forward press,
      // above) still gets a clean release instead of being left "held".
      if (!settingsPageShowing) {
        press = {true, key, now, previousLookMs};
        serviceWaitingPresses(now);
      }
    } else {
      if (press.waiting) {
        press.waiting = false;
        if (settingsPageShowing || !releasedInTime((uint8_t)buttonIndex, now)) continue;
        startButtonAction((uint8_t)buttonIndex, key, now);
      }
      if (heldVoiceSearchCommand && !heldVoiceSearchFromTouch &&
          heldVoiceSearchPhysicalKey == key) {
        Serial.printf("Voice Search: physical key %u released\n", key);
        endVoiceSearchHold();
      } else {
        endHeldIrCommand(boundCommand(activePhysicalBinding((uint8_t)buttonIndex)));
      }
    }
  }
  serviceWaitingPresses(now);
  clearTca8418Interrupts();
}
