#pragma once

#include <Arduino.h>

#include "usb/usb_serial.h"

static const uint32_t USB_UPLOAD_IDLE_TIMEOUT_MS = 30000;

void clearUsbUpload(UsbSerialSession &session, bool removePartial);
bool beginUsbFileUpload(Stream &port, UsbSerialSession &session,
                        const String &finalPath, size_t length,
                        bool isIrFile, bool isRuntimeConfig);
bool beginUsbIrUpload(Stream &port, UsbSerialSession &session,
                      const String &fileName, size_t length);
bool uploadedIrFileLooksValid(const String &path);
bool usbWritableSdPath(const String &path);
bool serviceUsbUpload(Stream &port, UsbSerialSession &session);
