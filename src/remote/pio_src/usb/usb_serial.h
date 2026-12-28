#pragma once

#include <Arduino.h>
#include <SD.h>

static const size_t USB_IO_CHUNK_BYTES = 192;
static const size_t USB_UPLOAD_WINDOW_BYTES = 1024;
static const uint16_t USB_IO_BUDGET_BYTES = USB_UPLOAD_WINDOW_BYTES;
static const uint32_t USB_STUDIO_BAUD = 460800;

// The Arduino-ESP32 default UART receive buffer is 256 bytes, which is a
// quarter of one upload window. Studio writes a whole window in a single
// blocking burst and the CH340C link has no flow control, so every byte past
// the 256th had to be consumed by loop() within 5.5 ms at 460800 baud or the
// ring buffer overran and the bytes were gone. This must exceed
// USB_UPLOAD_WINDOW_BYTES - Studio never has more than one unacknowledged
// window in flight, so a buffer larger than a window cannot overflow no
// matter how long a single loop() pass takes.
static const size_t USB_SERIAL_RX_BUFFER_BYTES = 8192;

struct UsbSerialSession {
  String commandLine;
  File uploadFile;
  String uploadTempPath;
  String uploadFinalPath;
  size_t uploadExpected = 0;
  size_t uploadReceived = 0;
  size_t uploadNextAck = 0;
  uint32_t uploadLastDataMs = 0;
  // usbSerialRxOverflows counts since boot, so a stalled transfer reported a
  // total that included every earlier attempt in the same session - two
  // overflows from a previous failure read as two overflows in this one.
  // Snapshotting it at the start makes the timeout message say what this
  // transfer actually lost.
  uint32_t uploadOverflowBaseline = 0;
  bool uploadIsIrFile = false;
  bool uploadIsRuntimeConfig = false;
  File downloadFile;
  size_t downloadTotal = 0;
  size_t downloadSent = 0;
  size_t downloadChunk = 0;
  uint32_t downloadLastProgressMs = 0;
};

static const uint32_t USB_LINK_IDLE_MS = 12000UL;

extern UsbSerialSession usbCdcSession;
extern UsbSerialSession uart0Session;
extern unsigned long lastUsbStudioActivityMs;
extern volatile uint32_t usbSerialRxOverflows;

void usbSerialReceiveError(hardwareSerial_error_t error);
bool usbStudioLinkActive();
bool usbSdTransferActive();
void usbImportReply(Print &port, const String &body);
