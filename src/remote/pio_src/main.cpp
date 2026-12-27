// OpenRemote remote firmware. What changed in each version: CHANGELOG.md

/*
  OpenRemote / OMOTE Rev 5 - LVGL cinematic runtime prototype

  This is the non-flickering version of the remote-side runtime. LVGL owns
  the UI objects and only flushes changed regions to the ILI9341. The static
  cinema wallpaper is stored in flash as RGB565 data.

  Hardware used:
    - ESP32-S3 OMOTE Rev 5 pin map
    - ILI9341 240x320 display, 8-bit parallel bus
    - FT6206/FT6236/CST026-compatible touch controller at 0x38
    - LIS3DH accelerometer at 0x19 for movement wake
    - MAX17048 fuel gauge at 0x36 for battery percentage

  Libraries:
    - LovyanGFX by lovyan03
    - lvgl, preferably v8.x for this sketch
*/

#include <Arduino.h>
#include <lvgl.h>
#include <SD.h>
#include <Wire.h>
#include <WiFi.h>
#include <driver/uart.h>
#include <esp_pm.h>
#include <esp_rom_sys.h>
#include <esp_sleep.h>

#include "audio/microphone.h"
#include "backup/backup_job.h"
#include "bluetooth/atvv_service.h"
#include "bluetooth/atvv_stream.h"
#include "bluetooth/bluetooth_connection.h"
#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/bluetooth_pairing.h"
#include "bluetooth/bluetooth_records.h"
#include "bluetooth/bluetooth_stack.h"
#include "clock/wall_clock.h"
#include "control/activity_sequence.h"
#include "control/held_commands.h"
#include "core/version.h"
#include "display/backlight.h"
#include "display/display_drivers.h"
#include "display/display_flush.h"
#include "display/lcd_panel.h"
#include "display/panel_presets.h"
#include "hardware/i2c_bus.h"
#include "hardware/pins.h"
#include "infrared/ir_transceiver.h"
#include "input/keypad.h"
#include "input/tca8418.h"
#include "input/touch_controller.h"
#include "input/touch_input.h"
#include "integrations/home_assistant.h"
#include "integrations/live_state.h"
#include "integrations/mqtt.h"
#include "irdb/irdb_metadata.h"
#include "model/runtime_config.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "network/network_stack.h"
#include "network/setup_access_point.h"
#include "network/wifi_keep_alive.h"
#include "network/wifi_profiles.h"
#include "network/wifi_scan.h"
#include "power/battery_history.h"
#include "power/battery_log.h"
#include "power/battery_statistics.h"
#include "power/bluetooth_idle.h"
#include "power/charging_state.h"
#include "power/deep_sleep.h"
#include "power/display_sleep.h"
#include "power/power_history.h"
#include "power/power_mode.h"
#include "power/reset_reason.h"
#include "power/restart_request.h"
#include "sensors/accelerometer.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"
#include "storage/sd_card.h"
#include "ui/backup_overlay.h"
#include "ui/bluetooth_pairing_overlay.h"
#include "ui/brightness_panel.h"
#include "ui/button_test.h"
#include "ui/charge_overlay.h"
#include "ui/command_feedback.h"
#include "ui/debug_overlay.h"
#include "ui/live_tiles.h"
#include "ui/lvgl_setup.h"
#include "ui/navigation.h"
#include "ui/page_snapshots.h"
#include "ui/page_strip.h"
#include "ui/page_transition.h"
#include "ui/pages.h"
#include "ui/physical_nav.h"
#include "ui/remote_identify.h"
#include "ui/settings/battery_card.h"
#include "ui/settings/battery_page.h"
#include "ui/settings/settings_navigation.h"
#include "ui/settings/wifi_qr_page.h"
#include "ui/status_bar.h"
#include "ui/ui_root.h"
#include "ui/usb_connected_screen.h"
#include "ui/voice_overlay.h"
#include "usb/usb_commands.h"
#include "usb/usb_requests.h"
#include "usb/usb_serial.h"
#include "weather/weather_service.h"
#include "web/web_control_requests.h"
#include "web/web_server.h"
#include "web/web_transfer.h"
#include "web/webconfig_page.h"
#include "widgets/power_widget.h"
#include "widgets/widget_power.h"
#include "widgets/widget_refresh.h"

static const uint32_t BRIGHTNESS_PANEL_TIMEOUT_MS = 4000;
static const uint32_t QR_PAGE_AWAKE_TIMEOUT_MS = 30UL * 60UL * 1000UL;
static const uint16_t STATUS_REFRESH_MS = 200;

static bool pendingBluetoothApply = false;

static unsigned long nextStatusRefreshMs = 0;

void setup() {
  uint32_t bootStartMs = millis();
  esp_sleep_wakeup_cause_t bootWakeCause = esp_sleep_get_wakeup_cause();
  scheduledNtpWake = bootWakeCause == ESP_SLEEP_WAKEUP_TIMER;
  // Must precede begin() - setRxBufferSize() is a no-op once the UART driver
  // is installed. See USB_SERIAL_RX_BUFFER_BYTES for why the default is far
  // too small for Studio's upload windows.
  Serial.setRxBufferSize(USB_SERIAL_RX_BUFFER_BYTES);
  Serial.begin(USB_STUDIO_BAUD);
  Serial.onReceiveError(usbSerialReceiveError);
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
  Serial0.setRxBufferSize(USB_SERIAL_RX_BUFFER_BYTES);
  Serial0.begin(USB_STUDIO_BAUD);
  Serial0.onReceiveError(usbSerialReceiveError);
#endif
  // Was 500ms, purely so a serial monitor attached after the fact could still
  // catch the boot banner. That was pure dead time on every cold boot and
  // deep-sleep wake. 10ms is enough for the CDC/UART line to settle without
  // meaningfully reintroducing the delay it existed to avoid.
  delay(10);

  Serial.println();
  Serial.printf("OpenRemote %s - Rev 5 LVGL Runtime\n", OPENREMOTE_VERSION_TEXT);
  Serial.println(OPENREMOTE_FIRMWARE_MARKER);
  Serial.printf("Reset reason: %s | Wake cause: %s\n",
                resetReasonText(esp_reset_reason()), wakeCauseText(bootWakeCause));
  Serial.println("---------------------------------------");
  if (bootWakeCause == ESP_SLEEP_WAKEUP_EXT1) {
    Serial.printf("Deep wake status: 0x%llX\n", esp_sleep_get_ext1_wakeup_status());
  }
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
  Serial0.println();
  Serial0.printf("OpenRemote %s - Rev 5 LVGL Runtime (UART0)\n", OPENREMOTE_VERSION_TEXT);
  Serial0.println(OPENREMOTE_FIRMWARE_MARKER);
  Serial0.println("---------------------------------------");
#endif

  if (!allocateRuntimeStorage()) {
    while (true) delay(1000);
  }

  loadSettings();
  activeDisplayDriver = displayDriverChoice;
  loadBatteryHistory();
  if (configureApplicationPowerMode(false)) {
    Serial.println("Power manager: 240 MHz awake; auto light sleep + BLE modem sleep in BLE idle");
  } else {
    Serial.println("Power manager: tickless, BLE modem sleep and safe 80 MHz idle ready");
  }
  lcdPowerOn();
  initBacklightPwm();
  // Bring the panel up and fill it solid black before anything else in
  // setup() runs, not after the SD card and runtime.json have loaded. Every
  // display setting used here (displayDriverChoice, lcdFreqHz, lcdBufferMode,
  // lcdDriveStrength) already comes from NVS via
  // loadSettings() above, not from the SD card, so nothing later in setup()
  // needs to run first. The backlight is still held off by lcdPowerOn()/
  // initBacklightPwm() until lcdBacklight(true) near the end of this
  // function, same as before - moving this earlier does not change when the
  // panel becomes visible, only how long it sits fully powered with
  // undefined GRAM content and (on hardware where the backlight isn't
  // perfectly gated) a chance of showing it. A raw fillScreen(0x0000) is
  // black under any gamma curve, so doing this before rebuildDisplayColourLut()
  // has applied the real theme's calibration (still done later, unchanged)
  // cannot show the wrong colour - black has no colour to get wrong.
  if (activeDisplayDriver == 1) {
    if (!agfx->begin()) {
      Serial.println("LCD init failed (Arduino_GFX)");
    } else {
      lcdControllerReady = true;
    }
    agfx->fillScreen(0x0000);
  } else {
    // Before setBusFrequency()/init(): LovyanGFX binds whichever panel is set
    // when the bus starts, so choosing it afterwards would have no effect.
    tft.selectPanel(displayModuleChoice);
    tft.setBusFrequency(effectiveLcdBusHz());
    tft.init();
    applyLcdDriveStrength();
    tft.initDMA();
    tft.setSwapBytes(true);
    tft.fillScreen(TFT_BLACK);
    lcdControllerReady = true;
  }
  Serial.printf("LCD driver: %s%s\n",
                displayDriverChoice == 1 ? "Arduino_GFX (synchronous)" : "LovyanGFX (DMA)",
                displayDriverChoice == 1 ? "" :
                  (String(", ") + String(effectiveLcdBusHz() / 1000000UL) + "MHz" +
                   (effectiveLcdBusHz() != lcdFreqHz ? " (locked for ST-7789)" : "") + ", " +
                   (lcdBufferMode ? "double buffer" : "single buffer") +
                   ", drive=" + String(lcdDriveStrength)).c_str());
  const char *moduleName = displayModuleChoice == DISPLAY_MODULE_ST7789 ? "ST-7789"
                         : displayModuleChoice == DISPLAY_MODULE_BUYDISPLAY ? "BuyDisplay"
                         : "Adafruit";
  Serial.printf("Display module: %s%s\n", moduleName,
                displayModuleChoice == DISPLAY_MODULE_ST7789 && displayDriverChoice == 0
                  ? " (LovyanGFX Panel_ST7789)" : "");
  Serial.printf("Touch: %s (Wire)\n", moduleName);
  uint32_t panelBlackMs = millis();
  startInfrared();
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  Wire.setClock(400000);
  initialiseChargingState();

  // Match firmware 2.09's proven touch startup. The controller comes up with
  // the shared LCD rail and needs only an address probe; writing FT5x06 mode
  // registers here can preserve/replay stale contacts on this Rev 5 panel.
  touchFound = i2cDevicePresent(ADDR_TOUCH);
  uint32_t sensorsStartMs = millis();
  initTca8418();
  initLIS3DH();
  uint32_t sdMountStartMs = millis();
  sdReady = initSdStorage();
  if (sdReady) diagnoseSdCardHealth();
  uint32_t webConfigCheckStartMs = millis();
  recoverWebConfigIfIncomplete();
  uint32_t irdbLoadStartMs = millis();
  clearStaleUploadStaging();
  loadIrdbMetadata();
  uint32_t runtimeConfigStartMs = millis();
  loadBluetoothPairingsFromCard();
  loadBatteryHistoryFromCard();
  const uint32_t startedDisplay[] = {
    displayDriverChoice, displayModuleChoice, lcdFreqHz, lcdBufferMode, lcdDriveStrength
  };
  bool runtimeConfigLoaded = loadRuntimeConfig();
  const uint32_t savedDisplay[] = {
    displayDriverChoice, displayModuleChoice, lcdFreqHz, lcdBufferMode, lcdDriveStrength
  };
  if (memcmp(startedDisplay, savedDisplay, sizeof(savedDisplay)) != 0) {
    // The display started from a copy that does not match the card: after a
    // complete installation, or with a card from another remote. Start again
    // with the right values, but only if the copy really holds them now.
    preferences.begin(PREFERENCES_NAMESPACE, true);
    bool copied = preferences.getUChar("dispDrv", 255) == displayDriverChoice &&
                  preferences.getUChar("dispMod", 255) == displayModuleChoice &&
                  preferences.getULong("lcdFreqHz", 0) == lcdFreqHz &&
                  preferences.getUChar("lcdBufMode", 255) == lcdBufferMode &&
                  preferences.getUChar("lcdDriveStr", 255) == lcdDriveStrength;
    preferences.end();
    if (copied) {
      Serial.println("Display settings on the SD card differ: restarting to apply them");
      Serial.flush();
      if (activeDisplayDriver == 0) tft.waitDMA();
      delay(100);
      esp_rom_software_reset_system();
      while (true) delay(1000);
    }
  }
  // Refresh an existing bonded Android TV device immediately so newly added
  // HID commands are visible in WebConfig without first opening a BLE page.
  if (bleBonded) bleDeviceProvisionPending = true;
  restoreDeepSleepRuntimeState(bootWakeCause);
  Serial.printf("Touch 0x38: %s\n", touchFound ? "found" : "not found");
  Serial.printf("LIS3DH 0x19: %s\n", lis3dhReady ? "ready" : "not found");
  Serial.printf("SD storage: %s\n", sdReady ? "ready" : "unavailable");
  // Sub-splits the "config" figure in the "Boot stages" line below, which
  // 3.00 could only report as one number. TCA8418/LIS3DH probing, the SD
  // mount handshake and card init, and the three SD-reading calls that follow
  // it are structurally very different costs (I2C bus timing vs. SPI mount
  // negotiation vs. file I/O + JSON work), so bundling them hid which one a
  // slow boot should actually be blamed on.
  Serial.printf("Config sub-stages (ms): sensors=%lu sd_mount=%lu webconfig_check=%lu "
                "irdb_load=%lu runtime_config=%lu\n",
                (unsigned long)(sdMountStartMs - sensorsStartMs),
                (unsigned long)(webConfigCheckStartMs - sdMountStartMs),
                (unsigned long)(irdbLoadStartMs - webConfigCheckStartMs),
                (unsigned long)(runtimeConfigStartMs - irdbLoadStartMs),
                (unsigned long)(millis() - runtimeConfigStartMs));
  uint32_t configLoadedMs = millis();

  // RTC memory survives only deep sleep, so this is true only when waking
  // from it with a clock that was real when the remote went to sleep.
  wallClockTrusted = rtcWallClockTrusted && time(nullptr) >= 1700000000;
  applyClockMode();
  powerSeriesSource = firmwarePowerSeries;
  powerRangeChosenHook = powerRangeChosenOnLcd;
  {
    char detail[64];
    snprintf(detail, sizeof(detail), "reset=%s wake=%s",
             resetReasonText(esp_reset_reason()), wakeCauseText(esp_sleep_get_wakeup_cause()));
    batteryLog("boot", detail);
  }

  ensureDisplayFlushBuffers();
  // A successful loadRuntimeConfig() already built this: loadRuntimeModel()
  // unconditionally ends with applySettingsJson(), which reads
  // displayGamma/displaySaturation and calls rebuildDisplayColourLut() itself.
  // Nothing between that call and this one can change either value, so
  // calling it again here recomputed an identical 65536-entry table - roughly
  // 393,000 powf() calls - for no reason, and measured as effectively the
  // entire ~520ms "calibrated" stage in the 3.00-3.02 boot logs. Only build it
  // here on the path where loadRuntimeModel() never ran at all (no SD card,
  // no runtime.json, or a parse failure), where this is the sole place left
  // that will ever build it from the NVS-loaded values.
  if (!runtimeConfigLoaded) rebuildDisplayColourLut();
  applyDisplayControllerSettings();
  uint32_t calibratedMs = millis();

  setupLvgl();
  setupUiRoot();
  rebuildPages();
  currentPage = activeDevice >= 0 ? pageCount - 1 :
                (activeActivity >= 0 ? 2 : 1);
  deviceReturnPage = activeActivity >= 0 ? 2 : 1;
  lastWakeMs = millis();
  nextStatusRefreshMs = millis() + STATUS_REFRESH_MS;
  nextBatteryHistoryCheckMs = millis() + 1000UL;
  uint32_t uiBuiltMs = millis();
  renderAllPageSlots();
  // Allocate the Voice Search overlay before any BLE interaction. During a
  // physical hold, displaying it requires no heap allocation or object tree
  // construction in Chromecast's time-sensitive MIC_OPEN handshake window.
  createPhysicalVoiceOverlay();
  // The LCD controller may power up white, which is why the panel is now
  // brought up and filled black at the very start of setup() (see the
  // panelBlackMs comment above) rather than here. The backlight itself is
  // still kept off until LVGL has flushed the real first frame after cold or
  // deep sleep - that part is unchanged.
  lv_refr_now(nullptr);
  uint32_t firstFrameMs = millis();
  if (!scheduledNtpWake) lcdBacklight(true);
  Serial.printf("Boot stages (ms from start): panel_black=%lu config=%lu calibrated=%lu "
                "ui_built=%lu first_frame=%lu\n",
                (unsigned long)(panelBlackMs - bootStartMs),
                (unsigned long)(configLoadedMs - bootStartMs),
                (unsigned long)(calibratedMs - bootStartMs),
                (unsigned long)(uiBuiltMs - bootStartMs),
                (unsigned long)(firstFrameMs - bootStartMs));
  // Deferred past the first rendered frame: BLEDevice::init() is a
  // synchronous, blocking Bluedroid stack bring-up (commonly a few hundred
  // ms) that previously ran before the LCD panel was even initialized,
  // adding pure invisible latency to every boot that wakes back into a
  // Bluetooth-bound activity/device - the common case after deep sleep.
  // applyBluetoothState() already no-ops when !scheduledNtpWake is false or
  // Bluetooth isn't actually needed yet, so this is a pure reordering.
  applyBluetoothState();
  // A movement wake from deep sleep keeps the retained RTC time and avoids a
  // needless radio burst. Cold boots and the scheduled 3am timer refresh NTP.
  if (clockUseInternetTime &&
      (bootWakeCause != ESP_SLEEP_WAKEUP_EXT1 || time(nullptr) < 1700000000)) {
    requestInternetTimeSync();
  }
  if (scheduledNtpWake) {
    lastWakeMs = millis() - (uint32_t)deepSleepMinutes * 60UL * 1000UL;
    enterDisplaySleep();
  }
  // Matches OMOTE's own "Setup finished in %lu ms." line, at the same point
  // (the very end of setup()), so the two are directly comparable. Note this
  // is after applyBluetoothState() above - if the last activity/device needs
  // BLE, that call can itself block for a few hundred ms bringing up
  // Bluedroid, so this number is "time to fully ready", not "time to visible
  // frame" (the LCD is already lit by lv_refr_now()/lcdBacklight() earlier).
  Serial.printf("Setup finished in %lu ms.\n", (unsigned long)(millis() - bootStartMs));
}

/*
  Loop timing probe (5.90). The screen redraws only when loop() reaches
  lv_timer_handler(), so one slow job anywhere in a pass freezes a swipe for
  that long - "starts, hesitates, continues". LOOP_TIMED() records the
  slowest job of each pass, and reportSlowLoopIteration() names it whenever a
  pass with the screen on took longer than SLOW_LOOP_MS.
*/
static const uint32_t SLOW_LOOP_MS = 25;
static uint32_t loopIterationStartMs = 0;
static const char *loopSlowestName = nullptr;
static uint32_t loopSlowestMs = 0;
#define LOOP_TIMED(name, call) do { \
    uint32_t _loopTimedStart = millis(); \
    call; \
    uint32_t _loopTimedMs = millis() - _loopTimedStart; \
    if (_loopTimedMs > loopSlowestMs) { loopSlowestMs = _loopTimedMs; loopSlowestName = name; } \
  } while (0)

static void reportSlowLoopIteration() {
  static uint32_t lastReportMs = 0;
  static uint32_t suppressed = 0;
  uint32_t now = millis();
  uint32_t total = now - loopIterationStartMs;
  if (total >= SLOW_LOOP_MS && !displaySleeping) {
    // At most four lines a second, so the probe cannot become the stall.
    if ((uint32_t)(now - lastReportMs) >= 250UL) {
      Serial.printf("Loop: %lu ms pass, slowest %s %lu ms%s\n",
                    (unsigned long)total,
                    loopSlowestName ? loopSlowestName : "(untimed code)",
                    (unsigned long)loopSlowestMs,
                    suppressed ? " (+more)" : "");
      lastReportMs = now;
      suppressed = 0;
    } else {
      suppressed++;
    }
  }
  loopSlowestName = nullptr;
  loopSlowestMs = 0;
}

void loop() {
  LOOP_TIMED("serviceWallClockSteps", serviceWallClockSteps());
  unsigned long now = millis();
  loopIterationStartMs = now;
  // LVGL reads millis() itself (LV_TICK_CUSTOM, 5.90). Feeding it the loop's
  // elapsed time once per pass stood its clock still for as long as a pass
  // took, so an animation jumped after every slow one and lvMonitor() timed
  // every frame as 0 ms.

  // Service touch, scrolling and animation before storage, radio and command
  // work so input cadence remains smooth even when those subsystems are busy.
  if (!displaySleeping) {
    LOOP_TIMED("lv_timer_handler", lv_timer_handler());
    LOOP_TIMED("servicePageStripChange", servicePageStripChange());
    LOOP_TIMED("serviceRemoteIdentify", serviceRemoteIdentify(now));
    LOOP_TIMED("serviceFrameRateLog", serviceFrameRateLog(millis()));
    LOOP_TIMED("servicePageSnapshots", servicePageSnapshots(millis()));
    if (pageFlickPending) {
      int target = (int)currentPage + pageFlickPending;
      pageFlickPending = 0;
      if (target >= 0 && target < pageCount) {
        LOOP_TIMED("startPageTransition", startPageTransition((uint8_t)target));
      }
    }
  }

  if (dnsServerStarted) dnsServer.processNextRequest();
  now = millis();
  // UART traffic can wake automatic light sleep, but the application must
  // regain its PM locks before the USB parser writes a response or touches SD.
  if (bleConnectedIdleActive &&
      (Serial.available()
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
       || Serial0.available()
#endif
      )) {
    leaveBleConnectedIdle();
  }
  LOOP_TIMED("serviceUsbSerialImport", serviceUsbSerialImport(Serial, usbCdcSession));
#if defined(ARDUINO_USB_CDC_ON_BOOT) && ARDUINO_USB_CDC_ON_BOOT
  LOOP_TIMED("serviceUsbSerialImport", serviceUsbSerialImport(Serial0, uart0Session));
#endif
  LOOP_TIMED("serviceIrLearning", serviceIrLearning(now));
  LOOP_TIMED("serviceKeypad", serviceKeypad(now));
  LOOP_TIMED("serviceHardwarePowerHold", serviceHardwarePowerHold(now));
  LOOP_TIMED("serviceDisplayRescueCombo", serviceDisplayRescueCombo(now));
  LOOP_TIMED("serviceHeldIrRepeat", serviceHeldIrRepeat(now));
  LOOP_TIMED("serviceButtonTest", serviceButtonTest(now));
  LOOP_TIMED("serviceActivitySequence", serviceActivitySequence(now));
  LOOP_TIMED("serviceCommandFeedback", serviceCommandFeedback(now));
  LOOP_TIMED("serviceButtonTestFeedback", serviceButtonTestFeedback(now));
  LOOP_TIMED("serviceBluetooth", serviceBluetooth(now));
  LOOP_TIMED("serviceBluetoothConnectionProfile", serviceBluetoothConnectionProfile(now));
  LOOP_TIMED("servicePhysicalNavIdleHide", servicePhysicalNavIdleHide(now));
  LOOP_TIMED("serviceFaceDownSleep", serviceFaceDownSleep(now));
  LOOP_TIMED("serviceChargeOverlay", serviceChargeOverlay(millis()));
  now = millis();
  LOOP_TIMED("serviceAtvvVoice", serviceAtvvVoice(now));
  if (microphoneStopPending && !atvvAudioStarted) {
    microphoneStopPending = false;
    stopRealMicrophoneCapture();
    now = millis();
  }
  LOOP_TIMED("servicePhysicalVoiceOverlay", servicePhysicalVoiceOverlay());
  LOOP_TIMED("serviceBlePairingOverlay", serviceBlePairingOverlay(millis()));
  LOOP_TIMED("serviceAtvvDebug", serviceAtvvDebug(now));
  if (!displaySleeping) {
    serviceDebugOverlay(now);
    updateSplitDiagnostic();
  }
  LOOP_TIMED("serviceInternetTime", serviceInternetTime(now));
  LOOP_TIMED("serviceNetworkPower", serviceNetworkPower(now));
  LOOP_TIMED("serviceKeepWifiConnected", serviceKeepWifiConnected(now));
  LOOP_TIMED("serviceBatteryHistory", serviceBatteryHistory(now));
  LOOP_TIMED("serviceBatteryLog", serviceBatteryLog(now));
  servicePowerHistory(now);
  servicePowerSeed();
  serviceDeferredBleStart();
  serviceBluetoothLinkLog();
  serviceSettingsBatteryCard(now);
  if (!displaySleeping) LOOP_TIMED("serviceWidgets", serviceWidgets(now));
  LOOP_TIMED("serviceWeatherWidget", serviceWeatherWidget(now));
  LOOP_TIMED("serviceMqtt", serviceMqtt(now));
  LOOP_TIMED("serviceHomeAssistantLive", serviceHomeAssistantLive(now));
  if (liveStateDirty && !displaySleeping) {
    liveStateDirty = false;
    LOOP_TIMED("refreshLiveTiles", refreshLiveTiles());
  }
  if (pendingRuntimeReload && (int32_t)(now - runtimeReloadAfterMs) >= 0) {
    pendingRuntimeReload = false;
    bool wasSleeping = displaySleeping;
    bool loaded = loadRuntimeConfig();
    if (!loaded && runtimeReloadCanRollback &&
        SD.exists(RUNTIME_CONFIG_BACKUP_PATH)) {
      Serial.println("Runtime sync: new config failed to load; restoring previous file");
      SD.remove(RUNTIME_CONFIG_PATH);
      if (SD.rename(RUNTIME_CONFIG_BACKUP_PATH, RUNTIME_CONFIG_PATH)) {
        loaded = loadRuntimeConfig();
      }
    }
    runtimeReloadCanRollback = false;
    if (loaded && wasSleeping) wakeDisplay();
    if (restoreReloadRestartsSleepTimer) {
      restoreReloadRestartsSleepTimer = false;
      lastWakeMs = millis();
    }
    now = millis();
  }
  if (pendingNetworkApply) {
    pendingNetworkApply = false;
    if (wifiOn) startNetworkStack();
    else stopNetworkStack();
  }
  if (pendingBluetoothApply) {
    pendingBluetoothApply = false;
    applyBluetoothState();
  }
  // All Off, for one, opens another page without closing WebConfig, which would
  // keep running and hold Bluetooth off.
  if (settingsView == SETTINGS_WIFI_QR && !webConfigQrPageActive()) {
    openSettingsView(SETTINGS_HOME);
  }
  LOOP_TIMED("serviceUsbWebConfigRequest", serviceUsbWebConfigRequest());
  LOOP_TIMED("serviceQueuedBackup", serviceQueuedBackup());
  now = millis();
  LOOP_TIMED("serviceSettingsSave", serviceSettingsSave(now));
  now = millis();

  LOOP_TIMED("serviceWebControlRequests", serviceWebControlRequests(now));
  now = millis();
  LOOP_TIMED("serviceWifiScan", serviceWifiScan(now));

  if (settingsView == SETTINGS_WIFI_QR && setupApStatusLabel &&
      (int32_t)(now - nextSetupApStatusRefreshMs) >= 0) {
    refreshSetupApStatusLabel();
    nextSetupApStatusRefreshMs = now + 1000UL;
  }

  bool stationUiNeedsReconnect =
    pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
    (settingsView == SETTINGS_WIFI || settingsView == SETTINGS_WIFI_QR) &&
    !setupApActive && !wifiScanPending && !wifiConnectPending && wifiOn &&
    selectedWifiSsid.length() && findWifiProfile(selectedWifiSsid) >= 0 &&
    WiFi.status() != WL_CONNECTED;
  if (stationUiNeedsReconnect) {
    networkShutdownAtMs = 0;
    if (!networkStackActive) startNetworkStack();
    else {
      String password = savedWifiPassword(selectedWifiSsid);
      setWifiSleepForBluetooth();
      WiFi.setAutoReconnect(true);
      WiFi.mode(WIFI_STA);
      WiFi.begin(selectedWifiSsid.c_str(), password.c_str());
    }
    wifiConnectPending = true;
    wifiConnectStartedMs = now;
    stationFallbackToSetupAp = settingsView == SETTINGS_WIFI_QR;
    pendingUiRefresh = true;
  }

  if (wifiConnectPending) {
    if (WiFi.status() == WL_CONNECTED || (uint32_t)(now - wifiConnectStartedMs) > 15000UL) {
      bool connected = WiFi.status() == WL_CONNECTED;
      wifiConnectPending = false;
      selectedWifiSsid = connected ? WiFi.SSID() : selectedWifiSsid;
      snprintf(webWifiStatusText, sizeof(webWifiStatusText),
               connected ? "Connected to %s" : "Could not connect to %s",
               selectedWifiSsid.c_str());
      if (webConfigQrPageActive()) {
        if (!connected && stationFallbackToSetupAp) {
          stationFallbackToSetupAp = false;
          startSetupAccessPoint();
        } else if (connected) {
          stationFallbackToSetupAp = false;
          requestWebServerListen(true);
        }
      } else if (connected && clockUseInternetTime) {
        requestInternetTimeSync();
      } else {
        scheduleNetworkShutdown();
      }
      pendingUiRefresh = settingsView == SETTINGS_WIFI ||
                         settingsView == SETTINGS_WIFI_QR;
    }
  }

  if (restartPending) {
    flushSettingsToCard();
    delay(600);
    ESP.restart();
  }
  if (restoreNeedsRestart && !pendingRuntimeReload) {
    // Not at once: Studio still asks for the result, and WebConfig loads the
    // restored configuration.
    static unsigned long restoreRestartAtMs = 0;
    if (!restoreRestartAtMs) restoreRestartAtMs = now + 10000UL;
    else if ((int32_t)(now - restoreRestartAtMs) >= 0) hardRestartPending = true;
  }
  if (hardRestartPending) {
    flushSettingsToCard();
    if (activeDisplayDriver == 0) tft.waitDMA();
    delay(100);
    esp_rom_software_reset_system();
    while (true) delay(1000);
  }

  if (displaySleeping) {
    // Settings > Debug "Bluetooth Sleep": once the screen has been off for
    // the Deep Sleep interval, stop letting a selected BLE activity hold the
    // remote out of sleep. Off by default - see bluetoothSleepEnabled's own
    // comment. Pairing and an in-flight voice capture are real work and are
    // left alone.
    if (bluetoothSleepEnabled && !bleActivitySessionReleased &&
        displaySleepStartedMs && !blePairingMode && !atvvAudioStarted &&
        !webConfigQrPageActive() && !webConfigTransferBusy() &&
        !usbSdTransferActive() && !usbStudioLinkActive() && !ntpSyncPending &&
        !wifiConnectPending && bluetoothActivitySessionRequired() &&
        (uint32_t)(now - displaySleepStartedMs) >=
          (uint32_t)deepSleepMinutes * 60UL * 1000UL) {
      releaseBleActivitySessionForSleep();
      now = millis();
    }
    bool connectedActivityIdle = !webConfigQrPageActive() &&
      !webConfigTransferBusy() &&
      !usbSdTransferActive() && !usbStudioLinkActive() &&
      !ntpSyncPending && !wifiConnectPending &&
      connectedIdleRequired();
    if (connectedActivityIdle) {
      enterBleConnectedIdle();
    }
    if (!connectedActivityIdle && !webConfigQrPageActive() &&
        !webConfigTransferBusy() && !usbSdTransferActive() && !usbStudioLinkActive() &&
        !ntpSyncPending && !wifiConnectPending) {
      if (awaitingButtonWake) {
        // A motion-only wake already got the MCU out of light sleep while
        // Wake = Button; hold off going straight back into
        // esp_light_sleep_start() for a short window so a follow-up button
        // press is serviced immediately instead of paying the full sleep/
        // wake round trip again. serviceKeypad() itself calls wakeDisplay()
        // (which clears awaitingButtonWake) the moment a real press lands.
        if ((int32_t)(now - buttonWakeWindowEndMs) >= 0) {
          awaitingButtonWake = false;
        } else {
          serviceKeypad(now);
          delay(5);
          return;
        }
      }
      enterLowPowerWait();
      return;
    }
    if (!connectedActivityIdle ||
        (int32_t)(now - nextBleConnectedIdleMotionMs) >= 0) {
      nextBleConnectedIdleMotionMs = now + BLE_CONNECTED_IDLE_POLL_MS;
      float angle = bleIdleAccelerometerWake ? movementAngleDegrees() : 0.0f;
      if (raiseToWake && angle >= motionWakeAngleDegrees()) {
        if (bleIdleMotionAboveSinceMs == 0) bleIdleMotionAboveSinceMs = now;
        else if ((uint32_t)(now - bleIdleMotionAboveSinceMs) >=
                 BLE_CONNECTED_IDLE_MOTION_CONFIRM_MS) {
          // BLE-connected idle already keeps the HID link up continuously
          // regardless of wake mode, so there's no "not ready" gap to close
          // here - only actually light the LCD for motion when Wake = Motion.
          if (wakeMode == WAKE_MODE_BUTTON) {
            bleIdleMotionAboveSinceMs = 0;
          } else {
            Serial.printf("BLE idle motion wake: angle=%.1f threshold=%u deg\n",
                          angle, motionWakeAngleDegrees());
            wakeDisplay();
            return;
          }
        }
      } else {
        bleIdleMotionAboveSinceMs = 0;
      }
    }
    if (webConfigQrPageActive() && nextDeepSleepAttemptMs &&
        (int32_t)(now - nextDeepSleepAttemptMs) >= 0) {
      nextDeepSleepAttemptMs = now + 5000UL;
      // No deep sleep with "Stay connected" on, so end the forgotten WebConfig
      // session instead; the remote then idles with Wi-Fi up.
      if (wifiKeepAliveWanted()) openSettingsView(SETTINGS_HOME);
      else enterDeepPowerSleep(true);
    }
#if CONFIG_PM_PROFILING
    // Test builds: once a minute in BLE-connected idle, print how the time
    // since the last report divided between active, 80 MHz and light sleep.
    // On USB the battery is charging, so this is the only evidence the CPU
    // is really sleeping.
    static uint32_t nextPmReportMs = 0;
    if (bleConnectedIdleActive && powerManagementReady &&
        (int32_t)(now - nextPmReportMs) >= 0) {
      if (nextPmReportMs) {
        // Stay awake until the UART has sent it: otherwise the CPU light-
        // sleeps again mid-line and the report is lost.
        esp_pm_lock_acquire(awakeNoLightSleepLock);
        Serial.println("Power manager: time per mode since the last report");
        Serial.flush();
        esp_pm_dump_locks(stdout);
        fflush(stdout);
        uart_wait_tx_idle_polling(UART_NUM_0);
        esp_pm_lock_release(awakeNoLightSleepLock);
      }
      nextPmReportMs = now + 60000UL;
    }
#endif
    delay(connectedActivityIdle ? BLE_CONNECTED_IDLE_POLL_MS : 30);
    return;
  }

  // The old IR heartbeat is disabled. Bound tiles call the real transmitter
  // directly, so GPIO5 is quiet unless the user sends a command.

  // LVGL may update lastWakeMs while handling a touch above. Refresh `now`
  // afterwards; otherwise subtracting the newer touch timestamp from the old
  // loop timestamp underflows and immediately sends the display to sleep.
  now = millis();
  bool pageUiSettled = !touchWasDown && !lvTouchDown &&
    !pageStripChangePending &&
    (!pageStrip || !lv_obj_is_scrolling(pageStrip));

  if (pendingDeviceOpen >= 0 && pageUiSettled) {
    int8_t deviceIndex = pendingDeviceOpen;
    pendingDeviceOpen = -1;
    LOOP_TIMED("openDevice", openDevice((uint8_t)deviceIndex));
    now = millis();
  }

  if (pendingActivityOpen >= 0 && pageUiSettled) {
    int8_t activityIndex = pendingActivityOpen;
    pendingActivityOpen = -1;
    LOOP_TIMED("activateActivity", activateActivity((uint8_t)activityIndex));
    now = millis();
  }

  if (pendingUiRefresh && pageUiSettled) {
    pendingUiRefresh = false;
    LOOP_TIMED("bindPageUi", bindPageUi(currentPage));
    LOOP_TIMED("renderCurrentPage", renderCurrentPage());
    now = millis();
  }

  if (pageStripRebuildPending && pageUiSettled) {
    pageStripRebuildPending = false;
    LOOP_TIMED("renderAllPageSlots", renderAllPageSlots());
    now = millis();
  }

  if (brightnessOverlay && brightnessLastActivityMs != 0 &&
      (uint32_t)(now - brightnessLastActivityMs) >= BRIGHTNESS_PANEL_TIMEOUT_MS) {
    closeBrightnessPanel();
  }

  // Return the Activities page to normal once the USB link goes quiet. The
  // appearing edge is handled in handleUsbCommand(); this covers the lapse,
  // which has no event of its own.
  if (usbConnectedScreenShown != usbStudioLinkActive()) {
    // Repaint wherever we are: leaving the check to the Activities page meant
    // unplugging on another screen left the flag stale, so returning to
    // Activities still showed "USB Connected" until a sleep/wake cycle.
    if (pages[currentPage].kind == PAGE_ACTIVITIES) pendingUiRefresh = true;
    else usbConnectedScreenShown = usbStudioLinkActive();
  }

  if (now >= nextStatusRefreshMs) {
    LOOP_TIMED("refreshStatusPill", refreshStatusPill());
    nextStatusRefreshMs = now + STATUS_REFRESH_MS;
  }

  // Only the Battery page shows these figures now that About no longer does.
  bool liveBatteryPage = pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
                         settingsView == SETTINGS_BATTERY;
  if (liveBatteryPage && (int32_t)(now - nextBatteryPageRefreshMs) >= 0) {
    LOOP_TIMED("updateBatteryMetricLabels", updateBatteryMetricLabels(currentBatteryMetrics()));
    nextBatteryPageRefreshMs = now + 1000UL;
  }

  bool qrPageActive = pages[currentPage].kind == PAGE_REMOTE_SETTINGS &&
                      settingsView == SETTINGS_WIFI_QR;
  // Same treatment for the Bluetooth page. Pairing is a two-handed job - the
  // user is looking at the TV, not the remote - and the screen going dark
  // there previously took the radio down with it.
  // The QR page ignores the user's normal (usually short) screen timeout -
  // it should stay lit for as long as the user is looking at it, only
  // sleeping after a flat 30 minutes of inactivity, not whatever brief
  // timeout is configured for everyday remote use.
  uint32_t activeSleepMs = (qrPageActive || bluetoothSettingsPageActive())
                             ? QR_PAGE_AWAKE_TIMEOUT_MS
                             : (uint32_t)timeoutSeconds * 1000UL;
  // Never while a backup, restore or the charging overlay is on screen; each
  // restarts the timer as it closes.
  if (!activitySequenceActive && !usbSdTransferActive() && !usbStudioLinkActive() &&
      !sdBusyWithBackupJob() && !backupOverlay && !chargeOverlay &&
      (uint32_t)(now - lastWakeMs) > activeSleepMs) {
    enterDisplaySleep();
  }

  reportSlowLoopIteration();
  delay(5);
}
