#pragma once

#include <Arduino.h>

#include "usb/usb_serial.h"

void clearUsbDownload(UsbSerialSession &session);
void beginUsbSdFileDownload(Stream &port, UsbSerialSession &session, const String &path);
void serviceUsbDownload(Stream &port, UsbSerialSession &session);
