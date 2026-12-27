#include "usb/usb_serial.h"

#include <Arduino.h>

UsbSerialSession usbCdcSession;
UsbSerialSession uart0Session;

// Set whenever an ORUSB command arrives, so the UI can tell that OpenRemote
// Studio is actually talking to this remote. The CH340C bridge is powered
// from the cable, so a plugged-in USB lead alone proves nothing - only real
// traffic does.
unsigned long lastUsbStudioActivityMs = 0;

// Counted in the UART event task whenever the driver reports that it dropped
// incoming bytes. Reported by ORUSB PING and in the upload timeout message so
// a stalled transfer says whether data was lost on the wire rather than
// leaving "the remote stopped answering" to be guessed at again.
volatile uint32_t usbSerialRxOverflows = 0;

void usbSerialReceiveError(hardwareSerial_error_t error) {
  if (error == UART_BUFFER_FULL_ERROR || error == UART_FIFO_OVF_ERROR) {
    usbSerialRxOverflows++;
  }
}

// Also gates every sleep decision. usbSdTransferActive() is only true while
// a file is literally in flight, so the gaps between files - notably the
// long run of STAT checks that skips files already on the card - left the
// display sleep timer free to fire and drop the remote into light sleep,
// which kills the serial link mid-setup ("No OpenRemote USB response").
bool usbStudioLinkActive() {
  return lastUsbStudioActivityMs != 0 &&
         (uint32_t)(millis() - lastUsbStudioActivityMs) < USB_LINK_IDLE_MS;
}

bool usbSdTransferActive() {
  return usbCdcSession.uploadExpected > 0 || uart0Session.uploadExpected > 0 ||
    usbCdcSession.downloadTotal > 0 || uart0Session.downloadTotal > 0;
}

void usbImportReply(Print &port, const String &body) {
  port.print("ORUSB ");
  port.println(body);
}
