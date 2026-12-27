#pragma once

#include <Arduino.h>

extern volatile bool usbWebConfigStartRequest;
extern volatile bool usbBrightnessPanelRequest;
extern volatile bool usbScreenshotRequest;
extern unsigned long usbScreenshotAtMs;
extern volatile bool usbOverlayDemoRequest;
extern volatile bool usbChargeDemoRequest;
extern volatile bool usbDevicePickerRequest;
extern volatile int8_t usbWidgetOpenRequest;
extern uint8_t usbOverlayDemoMode;
extern uint8_t usbOverlayDemoPercent;
extern volatile bool usbSettingsNavRequest;
extern uint8_t usbSettingsNavTarget;
extern uint8_t usbSettingsNavView;
extern volatile bool usbWebConfigStopRequest;

void serviceUsbWebConfigRequest();
