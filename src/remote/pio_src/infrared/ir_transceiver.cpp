#include "infrared/ir_transceiver.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#define USE_ACTIVE_LOW_OUTPUT_FOR_SEND_PIN
#define NO_LED_SEND_FEEDBACK_CODE
#define NO_LED_RECEIVE_FEEDBACK_CODE
#define IR_SEND_PIN 5
#define IR_RECEIVE_PIN 4
#define RAW_BUFFER_LENGTH 750
#include <IRremote.hpp>
#include "infrared/openremote_ir_extra_protocols.h"

#include "hardware/pins.h"
#include "model/device.h"
#include "power/display_sleep.h"
#include "storage/psram_json_allocator.h"
#include "ui/command_feedback.h"
#include "web/web_request.h"

/*
  IrReceiver.stop() only halts the 50 us sample timer's counter. The ESP32
  gptimer underneath stays enabled, and an enabled gptimer holds an
  APB_FREQ_MAX power-management lock - so from the boot-time begin()/stop()
  onwards the CPU could never auto light-sleep. In BLE-connected idle that
  was the whole drain: 5.99's log read sleep=0% in every stretch and the PM
  report showed gptimer_0_0 held 100% since boot, light_sleep_counts:0.
  Deleting the timer releases the lock; IrReceiver.start() (IR learning)
  creates a new one through timerConfigForReceive().
*/
void stopIrReceiver() {
  IrReceiver.stop();
  if (s50usTimer) {
    timerEnd(s50usTimer);
    s50usTimer = nullptr;
  }
}

static const uint32_t IR_LEARN_TIMEOUT_MS = 12000;
static const uint16_t IR_LEARN_MAX_TIMINGS = 749;

static bool irLearningActive = false;
static unsigned long irLearningStartedMs = 0;
static String irLearningResult;
static String irLearningError;

void startInfrared() {
  IrSender.begin();
  IrReceiver.begin(PIN_IR_RX, DISABLE_LED_FEEDBACK);
  stopIrReceiver();
}

bool transmitLocalIrCommand(const DeviceCommand &command) {
  if (command.kind == DeviceCommand::RAW && command.rawTimings && command.rawCount) {
    flashCommandFeedback();
    IrSender.sendRaw(command.rawTimings, command.rawCount,
                     command.frequencyKhz ? command.frequencyKhz : 38);
    return true;
  }
  if (command.kind != DeviceCommand::PARSED || !command.protocol[0]) return false;
  if (strcmp(command.protocol, "NEC") == 0) {
    flashCommandFeedback();
    IrSender.sendNEC((uint16_t)command.address, (uint16_t)command.command, 0);
  } else if (strcmp(command.protocol, "NECext") == 0 ||
             strcmp(command.protocol, "NEC1") == 0) {
    flashCommandFeedback();
    IrSender.sendOnkyo((uint16_t)command.address, (uint16_t)command.command, 0);
  } else if (strcmp(command.protocol, "Samsung32") == 0) {
    flashCommandFeedback();
    IrSender.sendSamsung((uint16_t)command.address, (uint16_t)command.command, 0);
  } else if (strcmp(command.protocol, "RC5") == 0 ||
             strcmp(command.protocol, "RC5X") == 0) {
    flashCommandFeedback();
    IrSender.sendRC5((uint8_t)command.address, (uint8_t)command.command, 0);
  } else if (strcmp(command.protocol, "RC6") == 0) {
    flashCommandFeedback();
    IrSender.sendRC6((uint8_t)command.address, (uint8_t)command.command, 0);
  } else if (strncmp(command.protocol, "SIRC", 4) == 0) {
    flashCommandFeedback();
    IrSender.sendSony((uint16_t)command.address, (uint8_t)command.command, 2,
                      command.sonyBits ? command.sonyBits : 12);
  } else {
    static uint16_t extraTimings[110];
    uint16_t extraKhz = 38;
    uint16_t extraCount = orIrEncodeExtraProtocol(
      command.protocol, command.address, command.command, extraTimings,
      (uint16_t)(sizeof(extraTimings) / sizeof(extraTimings[0])), extraKhz);
    if (!extraCount) {
      Serial.printf("IR protocol not yet supported: %s\n", command.protocol);
      return false;
    }
    flashCommandFeedback();
    IrSender.sendRaw(extraTimings, extraCount, extraKhz);
  }
  return true;
}

void serviceIrLearning(unsigned long now) {
  if (!irLearningActive) return;
  if ((int32_t)(now - irLearningStartedMs) >= (int32_t)IR_LEARN_TIMEOUT_MS) {
    stopIrReceiver();
    irLearningActive = false;
    irLearningError = "No IR signal received within 12 seconds";
    return;
  }
  if (!IrReceiver.decode()) return;

  if (IrReceiver.decodedIRData.flags & IRDATA_FLAGS_WAS_OVERFLOW) {
    stopIrReceiver();
    irLearningActive = false;
    irLearningError = "IR signal exceeded the receiver buffer";
    return;
  }
  IRRawlenType rawLength = IrReceiver.decodedIRData.rawlen;
  if (rawLength <= 2) {
    IrReceiver.resume();
    return;
  }

  String timings;
  timings.reserve(min((size_t)rawLength * 7U, (size_t)6144U));
  uint16_t captured = min((uint16_t)(rawLength - 1), IR_LEARN_MAX_TIMINGS);
  for (uint16_t i = 1; i <= captured; i++) {
    uint32_t duration = (uint32_t)IrReceiver.irparams.rawbuf[i] * MICROS_PER_TICK;
    if (i & 1) {
      duration = duration > MARK_EXCESS_MICROS ? duration - MARK_EXCESS_MICROS : duration;
    } else {
      duration += MARK_EXCESS_MICROS;
    }
    if (i > 1) timings += ' ';
    timings += String(min(duration, (uint32_t)65535));
  }

  JsonDocument capture(&psramJsonAllocator);
  capture["type"] = "raw";
  capture["frequency"] = 38000;
  capture["data"] = timings;
  capture["timingCount"] = captured;
  capture["protocol"] = getProtocolString(IrReceiver.decodedIRData.protocol);
  serializeJson(capture, irLearningResult);
  stopIrReceiver();
  irLearningActive = false;
  irLearningError = "";
  Serial.printf("IR learn: captured %u timing(s), protocol %s\n", captured,
                getProtocolString(IrReceiver.decodedIRData.protocol));
}

void handleIrLearnStart() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  irLearningResult = "";
  irLearningError = "";
  /*
    Power the receiver before listening to it.

    Display sleep cuts PIN_IR_VCC and calls IrReceiver.stop(), but it leaves
    Wi-Fi up - so a learn started from WebConfig against a remote whose screen
    had gone dark answered "listening" quite happily and then always timed out
    with "No IR signal received within 12 seconds". The receiver had no power
    the whole time. Nothing in the reply or the log said so, and the natural
    reading is that the transmitter is at fault, which is exactly the wrong
    place to look.

    The display is deliberately left asleep: learning from WebConfig has no
    reason to light the screen, and it comes back on its own on the next touch.
  */
  digitalWrite(PIN_IR_VCC, HIGH);
  delay(60);                    // A TSOP needs a few ms after power-up.
  irLearningStartedMs = millis();
  irLearningActive = true;
  // Keeps the idle timer from taking the remote into deep sleep - which does
  // drop Wi-Fi - in the middle of the twelve second window.
  lastWakeMs = millis();
  IrReceiver.start();
  sendJson(202, "{\"ok\":true,\"state\":\"listening\",\"timeoutMs\":12000}");
}

void handleIrLearnStatus() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  if (irLearningActive) {
    sendJson(200, "{\"ok\":true,\"state\":\"listening\"}");
  } else if (irLearningResult.length()) {
    sendJson(200, String("{\"ok\":true,\"state\":\"captured\",\"ir\":") +
                  irLearningResult + "}");
  } else if (irLearningError.length()) {
    sendJson(200, String("{\"ok\":true,\"state\":\"error\",\"error\":\"") +
                  irLearningError + "\"}");
  } else {
    sendJson(200, "{\"ok\":true,\"state\":\"idle\"}");
  }
}

void handleIrLearnCancel() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  stopIrReceiver();
  irLearningActive = false;
  irLearningResult = "";
  irLearningError = "";
  sendJson(200, "{\"ok\":true,\"state\":\"idle\"}");
}
