#include "dashboard/devices_panel.h"

#include <Arduino.h>

#include "dashboard/dashboard_layout.h"
#include "dashboard/panel_drawing.h"
#include "display/colours.h"
#include "hardware/i2c_bus.h"

struct ExpectedDevice {
  uint8_t address;
  const char *name;
};

static const ExpectedDevice EXPECTED_DEVICES[] = {
  {ADDR_LIS3DH,   "ACCEL"},
  {ADDR_TCA8418,  "KEYPAD"},
  {ADDR_MAX17048, "BATTERY"},
  {ADDR_TOUCH,    "TOUCH"}
};

void drawDevicesPanel() {
  drawPanel(DASH_DEV_Y, 62, "I2C / I2S DEVICES");
}

static void updateI2cDevices() {
  for (uint8_t i = 0; i < 4; i++) {
    const ExpectedDevice &device = EXPECTED_DEVICES[i];
    int col = i % 2, row = i / 2;
    int x = DASH_TEXT_X + col * 112;
    int y = DASH_DEV_Y + 18 + row * 12;
    bool present = i2cDevicePresent(device.address);
    char text[24];
    snprintf(text, sizeof(text), "%02X %-7s %s", device.address, device.name,
             present ? "OK" : "--");
    drawValue(x, y, 108, text, present ? C_GREEN : C_RED);
  }
}

// I2S has no address to probe, so the mic is reported by whether its channel
// actually started and is delivering samples.
static void updateMicrophoneStatus(const MicrophoneMeter &meter) {
  const char *status = "NOT STARTED";
  uint16_t colour = C_RED;
  if (meter.running()) {
    status = meter.hearsSound() ? "STREAMING" : "SILENT";
    colour = meter.hearsSound() ? C_GREEN : C_YELLOW;
  }
  char text[30];
  snprintf(text, sizeof(text), "I2S MIC   %s", status);
  drawValue(DASH_TEXT_X, DASH_DEV_Y + 42, DASH_TEXT_W, text, colour);
}

// Rescanned periodically so hot-plugging the touch flex or the SD card shows
// up without a reboot.
void updateDevicesPanel(const MicrophoneMeter &meter) {
  updateI2cDevices();
  updateMicrophoneStatus(meter);
}
