#include "power/idle_power.h"

#include <Arduino.h>
#include <WiFi.h>
#include <driver/gpio.h>
#include <driver/uart.h>
#include <esp_sleep.h>

#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "display/backlight.h"
#include "hardware/i2c_bus.h"
#include "hardware/pins.h"
#include "input/keypad.h"
#include "input/tca8418.h"
#include "integrations/network_commands.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_profiles.h"
#include "power/battery_log.h"
#include "power/deep_sleep.h"
#include "power/display_sleep.h"
#include "power/power_mode.h"
#include "power/power_profiling.h"
#include "power/reset_reason.h"
#include "sensors/accelerometer.h"
#include "settings/user_settings.h"
#include "ui/charge_overlay.h"
#include "usb/usb_serial.h"
#include "web/web_transfer.h"

// Never below 80 MHz: it keeps APB at 80 MHz, so the Rev 5 UART remains exactly
// 460800 baud. A 40 MHz CPU floor changes the UART peripheral clock in this
// board/core combination.
static const uint32_t BLE_CONNECTED_IDLE_MAX_CPU_MHZ = 80;

bool tca8418Ready = false;

// True for a short window after a motion-only light-sleep wake while
// wakeMode is WAKE_MODE_BUTTON: the MCU stays fully running (not back in
// esp_light_sleep_start()) so a follow-up button press gets its usual
// instant response, but the LCD stays dark unless/until that press
// actually arrives. Cleared the moment a button lights the display, or
// when the window expires and normal light sleep resumes.
bool awaitingButtonWake = false;
unsigned long buttonWakeWindowEndMs = 0;
static const uint32_t BUTTON_WAKE_WINDOW_MS = 8000UL;

bool bleConnectedIdleActive = false;
bool bleIdleAccelerometerWake = false;
static bool bleIdleKeypadWake = false;
static bool bleIdleUartWake = false;
static uint32_t bleConnectedIdleRestoreCpuMhz = 240;
unsigned long nextBleConnectedIdleMotionMs = 0;
unsigned long bleIdleMotionAboveSinceMs = 0;

void enterBleConnectedIdle() {
  if (bleConnectedIdleActive || !displaySleeping ||
      !connectedIdleRequired() || webConfigQrPageActive() ||
      webConfigTransferBusy() ||
      usbSdTransferActive() || usbStudioLinkActive() || ntpSyncPending ||
      wifiConnectPending || networkTaskBusy()) return;

  // ESP-IDF's Bluetooth controller owns a power-management lock while radio
  // work is due. Between connection events, tickless idle may stop the CPU
  // without dropping HID or preventing an IR/button/motion wake.
  // "Stay connected" keeps the station up too: in modem sleep the Wi-Fi
  // driver holds the same kind of lock around each beacon.
  if (!(wifiKeepAliveWanted() && !setupApActive) &&
      (networkStackActive || WiFi.getMode() != WIFI_OFF)) stopNetworkStack();
  lcdBacklight(false);
  digitalWrite(PIN_SD_CS, HIGH);

  bleConnectedIdleRestoreCpuMhz = getCpuFrequencyMhz();
  bool accelerometerWake = configureLis3dhBleIdleOrientation();
  if (accelerometerWake) {
    delay(80);
    captureSleepBaseline();
  }
  bool keypadWake = tca8418Ready;
  bleIdleAccelerometerWake = accelerometerWake;
  bleIdleKeypadWake = keypadWake;
  bleIdleUartWake = false;

  bleConnectedIdleActive = true;
  nextBleConnectedIdleMotionMs = millis();
  bleIdleMotionAboveSinceMs = 0;
  batteryLog("ble-idle", powerManagementReady ? "auto-light-sleep" : "80MHz");
  pmLightSleepPercentSinceLast();   // starts the window the exit line reports
  if (powerManagementReady) {
    // Studio's first bytes must wake a light-sleeping CPU, as they already do
    // in enterLowPowerWait(). The keypad and accelerometer need no wake source
    // here: loop() polls both every BLE_CONNECTED_IDLE_POLL_MS, and that
    // delay's own timer is what wakes it. A level-triggered keypad wake would
    // only re-wake the CPU until loop() next read the keypad.
    uart_set_wakeup_threshold(UART_NUM_0, 3);
    bleIdleUartWake = esp_sleep_enable_uart_wakeup(UART_NUM_0) == ESP_OK;
  }
  Serial.printf("Connected idle: links retained, PM=%s, motion=%s angle=%u deg keypad=%s USB=on\n",
                powerManagementReady ? "auto light sleep" : "80MHz/modem",
                bleIdleAccelerometerWake ? "on" : "off",
                motionWakeAngleDegrees(),
                bleIdleKeypadWake ? "on" : "off");
  Serial.flush();

  // Slow the link down now that nobody is pressing anything. Slave latency is
  // what makes this safe for a remote: the peripheral may *skip* connection
  // events it has nothing to send on, but a keypress still goes out at the
  // very next event, so responsiveness is bounded by the interval (<=150 ms)
  // rather than by the latency.
  scheduleBluetoothConnectionProfile(true, BLE_CONN_PROFILE_IDLE_DELAY_MS);

  // The BLE controller independently enters modem sleep between its scheduled
  // connection windows. The application uses the proven fixed 80 MHz clock.
  if (!configureApplicationPowerMode(true)) {
    if (bleConnectedIdleRestoreCpuMhz > BLE_CONNECTED_IDLE_MAX_CPU_MHZ &&
        !setCpuFrequencyMhz(BLE_CONNECTED_IDLE_MAX_CPU_MHZ)) {
      Serial.println("BLE connected idle: CPU reduction unavailable");
    }
  }
}

void leaveBleConnectedIdle() {
  if (!bleConnectedIdleActive) return;
  char sleepDetail[16];
  snprintf(sleepDetail, sizeof(sleepDetail), "sleep=%d%%", pmLightSleepPercentSinceLast());
  batteryLog("ble-idle-exit", sleepDetail);
  bleIdleAccelerometerWake = false;
  bleIdleKeypadWake = false;
  if (bleIdleUartWake) esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_UART);
  bleIdleUartWake = false;

  uint32_t restoreMhz = bleConnectedIdleRestoreCpuMhz
    ? bleConnectedIdleRestoreCpuMhz : 240;
  if (!configureApplicationPowerMode(false) &&
      getCpuFrequencyMhz() != restoreMhz && !setCpuFrequencyMhz(restoreMhz)) {
    Serial.printf("BLE connected idle: could not restore %lu MHz\n",
                  (unsigned long)restoreMhz);
  }
  configureLis3dhAwake();
  // Put the responsive profile back now the user is awake and pressing things,
  // but queue it rather than issuing it here: renegotiating at the instant a
  // sleep transition happens can block Bluedroid's GAP task, which is the
  // hazard the previous comment in this spot was warning about. The flag is no
  // longer cleared blindly - it tracks what the controller was actually asked
  // for, so serviceBluetoothConnectionProfile() can tell if a change is due.
  scheduleBluetoothConnectionProfile(false, BLE_CONN_PROFILE_ACTIVE_DELAY_MS);

  // Keep both backlights hidden until wakeDisplay() reveals a complete frame.
  lcdBacklight(false);

  bleConnectedIdleActive = false;
  nextBleConnectedIdleMotionMs = 0;
  bleIdleMotionAboveSinceMs = 0;
  Serial.printf("BLE connected idle: awake, CPU=%lu MHz\n",
                (unsigned long)getCpuFrequencyMhz());
}

/*
  Whether Bluetooth and Wi-Fi have kept the remote out of deep sleep for long
  enough. The Deep Sleep setting is the floor: nothing gives way sooner.

  Two holds run with the screen off, because dropping a link interrupts
  something the user is using. Each has its own value, so either can change
  on its own:
  - a connected Bluetooth device, which can pause a Chromecast mid-film;
  - "Stay connected", which is the user asking for Wi-Fi to stay up.
  A Bluetooth device that is not connected instead gets the Deep Sleep time
  to come back, counted from when it was last connected. Settings > Debug
  "Bluetooth Sleep" gives up every hold.
*/
// A connected Bluetooth device: dropping the link can pause a Chromecast.
static const uint32_t CONNECTED_BLE_HOLD_MS = 4UL * 60UL * 60UL * 1000UL;
// "Stay connected": the user asked for the Wi-Fi to stay up.
static const uint32_t WIFI_KEEP_ALIVE_HOLD_MS = 4UL * 60UL * 60UL * 1000UL;

bool connectionsHeldLongEnough(unsigned long now) {
  static unsigned long bleLastConnectedMs = 0;
  if (bleConnected) bleLastConnectedMs = now;
  const uint32_t deepSleepMs = (uint32_t)deepSleepMinutes * 60UL * 1000UL;
  const uint32_t darkMs = now - displaySleepStartedMs;
  if (!displaySleepStartedMs || darkMs < deepSleepMs) return false;
  if (bluetoothSleepEnabled) return true;
  if (wifiKeepAliveWanted()) return darkMs >= WIFI_KEEP_ALIVE_HOLD_MS;
  if (bluetoothActivitySessionRequired() && bleConnected) {
    return darkMs >= CONNECTED_BLE_HOLD_MS;
  }
  if (!bluetoothActivitySessionRequired()) return true;
  return (uint32_t)(now - bleLastConnectedMs) >= deepSleepMs;
}

// Lets go of Bluetooth and "Stay connected" so that the remote can sleep
// deeply. The remote is bonded, and wakeDisplay() or the start after deep sleep
// connects both again.
void releaseIdleConnections() {
  if (idleConnectionsReleased) return;
  idleConnectionsReleased = true;
  leaveBleConnectedIdle();
  // bluetoothActivitySessionRequired() now reports false, so this tears the
  // radio down instead of leaving it advertising or connected.
  applyBluetoothState();
  Serial.println("Idle connections released; deep sleep is next");
}

void enterLowPowerWait() {
  if (!displaySleeping || chargeWakePending || webConfigQrPageActive() || webConfigTransferBusy() ||
      usbSdTransferActive() || usbStudioLinkActive() || ntpSyncPending || wifiConnectPending ||
      networkTaskBusy() || connectedIdleRequired()) return;
  // The display may sleep during pairing - that costs nothing - but the radio
  // may not, and this path suspends it below.
  if (bluetoothPairingWindowOpen() || bluetoothSettingsPageActive()) {
    if (!blePairingSleepHeld) {
      blePairingSleepHeld = true;
      Serial.printf("Light sleep held off: %s\n",
                    bluetoothPairingWindowOpen()
                      ? "pairing window open, staying advertised"
                      : "Bluetooth menu open");
    }
    return;
  }
  blePairingSleepHeld = false;

  serviceKeypad(millis());
  bool accelerometerWake = configureLis3dhMotionWake();
  bool keypadWake = tca8418Ready;
  if ((!accelerometerWake && !keypadWake) ||
      !waitForWakeInputsIdle(accelerometerWake, keypadWake)) {
    configureLis3dhAwake();
    return;
  }
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
  esp_err_t accelerometerPinResult = ESP_OK;
  esp_err_t keypadPinResult = ESP_OK;
  esp_err_t gpioWakeResult = ESP_OK;
  if (accelerometerWake) {
    accelerometerPinResult = gpio_wakeup_enable(
      (gpio_num_t)PIN_ACC_INT, GPIO_INTR_HIGH_LEVEL);
  }
  if (keypadWake) {
    keypadPinResult = gpio_wakeup_enable(
      (gpio_num_t)PIN_TCA_INT, GPIO_INTR_LOW_LEVEL);
  }
  // Plugging in a charger wakes the remote so the charging overlay can show.
  // Level-triggered, so it is armed only while the pin reads "not charging":
  // armed while already charging it would wake again at once, every time.
  bool chargeWake = digitalRead(PIN_CHARGE_STATUS) == HIGH &&
    gpio_wakeup_enable((gpio_num_t)PIN_CHARGE_STATUS, GPIO_INTR_LOW_LEVEL) == ESP_OK;
  if (accelerometerPinResult == ESP_OK && keypadPinResult == ESP_OK) {
    gpioWakeResult = esp_sleep_enable_gpio_wakeup();
  }
  // Incoming serial must also wake the remote. Without this the CPU stops
  // servicing UART the moment the display sleeps, so OpenRemote Studio's
  // very first ORUSB PING goes unanswered and every transfer fails with
  // "No OpenRemote USB response" until the remote is woken by hand. The
  // sleep guards added in 2.77 could not help: they keep the remote awake
  // once a link exists, but a link can never be established while it is
  // already asleep. Threshold 3 ignores single-edge line noise.
  uart_set_wakeup_threshold(UART_NUM_0, 3);
  esp_sleep_enable_uart_wakeup(UART_NUM_0);
  if (accelerometerPinResult != ESP_OK || keypadPinResult != ESP_OK ||
      gpioWakeResult != ESP_OK) {
    if (accelerometerWake) gpio_wakeup_disable((gpio_num_t)PIN_ACC_INT);
    if (keypadWake) gpio_wakeup_disable((gpio_num_t)PIN_TCA_INT);
    if (chargeWake) gpio_wakeup_disable((gpio_num_t)PIN_CHARGE_STATUS);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
    configureLis3dhAwake();
    Serial.printf("Light sleep wake setup failed: motionPin=%d keypadPin=%d gpioWake=%d\n",
                  (int)accelerometerPinResult, (int)keypadPinResult,
                  (int)gpioWakeResult);
    return;
  }

  if (bleReady) stopBluetoothRadio("light sleep");
  stopNetworkStack();
  uint32_t idleMs = millis() -
    (displaySleepStartedMs ? displaySleepStartedMs : lastWakeMs);
  uint32_t deepSleepAfterMs = (uint32_t)deepSleepMinutes * 60UL * 1000UL;
  // Retry a deferred deep-sleep transition calmly. A one-millisecond timer
  // loop wastes power while an accelerometer or keypad interrupt is settling.
  uint64_t remainingUs = idleMs >= deepSleepAfterMs
    ? 5000000ULL : (uint64_t)(deepSleepAfterMs - idleMs) * 1000ULL;
  esp_sleep_enable_timer_wakeup(remainingUs);
  {
    char detail[48];
    snprintf(detail, sizeof(detail), "timer=%lus", (unsigned long)(remainingUs / 1000000ULL));
    batteryLog("light-sleep", detail);
  }
  Serial.printf("Light sleep: motion=%s keypad=%s\n",
                accelerometerWake ? "on" : "off", keypadWake ? "on" : "off");
  esp_err_t result = ESP_OK;
  esp_sleep_wakeup_cause_t cause = ESP_SLEEP_WAKEUP_UNDEFINED;
  int accelerometerLevel = LOW;
  int keypadLevel = HIGH;
  uint8_t motionSource = 0;
  uint8_t keypadSource = 0;
  uint8_t startupEventsIgnored = 0;
  do {
    result = esp_light_sleep_start();
    cause = esp_sleep_get_wakeup_cause();
    accelerometerLevel = digitalRead(PIN_ACC_INT);
    keypadLevel = digitalRead(PIN_TCA_INT);
    motionSource = 0;
    keypadSource = 0;
    if (lis3dhReady) readReg8(ADDR_LIS3DH, 0x31, motionSource);
    if (tca8418Ready) tcaReadRegister(0x02, keypadSource);

    bool startupEvent = cause == ESP_SLEEP_WAKEUP_GPIO &&
                        motionSource == 0x55 && keypadLevel == HIGH &&
                        keypadSource == 0 && startupEventsIgnored < 3;
    if (!startupEvent) break;
    startupEventsIgnored++;
    Serial.printf("LIS3DH startup event ignored (%u)\n", startupEventsIgnored);
    if (!waitForWakeInputsIdle(accelerometerWake, keypadWake, 600)) break;
  } while (true);
  batteryLog("light-wake", wakeCauseText(cause));

  if (accelerometerWake) gpio_wakeup_disable((gpio_num_t)PIN_ACC_INT);
  if (keypadWake) gpio_wakeup_disable((gpio_num_t)PIN_TCA_INT);
  if (chargeWake) gpio_wakeup_disable((gpio_num_t)PIN_CHARGE_STATUS);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_UART);
  configureLis3dhAwake();
  Serial.printf("Light sleep wake: result=%d cause=%d acc=%d lis=0x%02X keypad=%d tca=0x%02X\n",
                (int)result, (int)cause, accelerometerLevel, motionSource,
                keypadLevel, keypadSource);

  if (cause == ESP_SLEEP_WAKEUP_UART) {
    Serial.println("Light sleep wake: USB serial");
    lastUsbStudioActivityMs = millis();
    wakeDisplay();
    return;
  }
  if (cause == ESP_SLEEP_WAKEUP_TIMER) {
    enterDeepPowerSleep();
    // This timer is an internal power-management event, not user activity. If
    // deep sleep is deferred, remain dark and retry instead of lighting the LCD
    // and restarting the user's normal display-sleep timer.
    nextDeepSleepAttemptMs = millis() + 5000UL;
    return;
  }
  bool keypadTriggered = keypadWake && keypadLevel == LOW;
  bool chargerTriggered = chargeWake && cause == ESP_SLEEP_WAKEUP_GPIO &&
    digitalRead(PIN_CHARGE_STATUS) == LOW;
  if (chargerTriggered && !keypadTriggered &&
      !(accelerometerWake && accelerometerLevel == HIGH)) {
    // Stay dark here. serviceChargeOverlay() confirms the charger through the
    // normal debounce and lights the screen only for the overlay itself.
    Serial.println("Light sleep wake: charger connected");
    chargeWakePending = true;
    chargeWakeStartedMs = millis();
    return;
  }
  bool motionOnlyTriggered = !keypadTriggered && accelerometerWake && accelerometerLevel == HIGH;
  if (motionOnlyTriggered && wakeMode == WAKE_MODE_BUTTON) {
    // Stay dark: hold the MCU awake (out of esp_light_sleep_start()) for a
    // short window instead of lighting the LCD, so a follow-up button press
    // is serviced at full speed. See awaitingButtonWake's handling in loop().
    Serial.println("Motion wake held: awaiting a button press (Wake = Button)");
    awaitingButtonWake = true;
    buttonWakeWindowEndMs = millis() + BUTTON_WAKE_WINDOW_MS;
    return;
  }
  wakeDisplay();
}
