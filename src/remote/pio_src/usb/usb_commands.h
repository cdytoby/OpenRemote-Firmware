#pragma once

#include <Arduino.h>

#include "usb/usb_serial.h"

void serviceUsbSerialImport(Stream &port, UsbSerialSession &session);
