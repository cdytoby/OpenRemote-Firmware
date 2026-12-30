// Which display driver starts, and what the Arduino_GFX drivers send. See run.py.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <map>
#include <string>
#include <vector>

using std::min;

static int failures = 0;
static void check(bool ok, const char *what) {
  if (!ok) failures++;
  printf("%s %s\n", ok ? "ok  " : "FAIL", what);
}

struct {
  void println(const char *) {}
} Serial;

// Internal flash: survives a restart.
struct {
  std::map<std::string, uint8_t> values;
  void begin(const char *, bool) {}
  void end() {}
  uint8_t getUChar(const char *key, uint8_t other) { return values.count(key) ? values[key] : other; }
  void putUChar(const char *key, uint8_t value) { values[key] = value; }
} preferences;
static const char *const PREFERENCES_NAMESPACE = "openremote";

static uint8_t displayDriverChoice, activeDisplayDriver, displayModuleChoice, cardDriver;
static uint32_t lcdFreqHz;
static void saveSettings() { preferences.putUChar("dispDrv", displayDriverChoice); }
static void flushSettingsToCard() { cardDriver = displayDriverChoice; }

// A bus whose buffer must not be filled while it is being sent.
static bool sending, overwritten;
static int largestTransfer, waits;
static std::vector<uint16_t> screen(240 * 320);
struct Bus {
  void beginWrite() {}
  void writeCommand(uint8_t) { sending = false; waits++; }
  void endWrite() {}
};
struct Gfx {
  void draw16bitRGBBitmap(int x, int y, uint16_t *pixels, int w, int h) {
    if (sending) overwritten = true;
    sending = true;
    largestTransfer = std::max(largestTransfer, w * h);
    for (int row = 0; row < h; row++)
      for (int column = 0; column < w; column++) screen[(y + row) * 240 + x + column] = pixels[row * w + column];
  }
};
static Bus bus, *agfxBus = &bus;
static Gfx gfx, *agfx = &gfx;

#include "display.inc"

// A start of the remote. Returns the driver it ran with.
static uint8_t start(bool succeeds) {
  displayDriverFellBack = false;
  displayDriverChoice = preferences.getUChar("dispDrv", 0);
  beginDisplayStart();
  uint8_t ran = activeDisplayDriver;
  if (!succeeds && ran == DISPLAY_DRIVER_ARDUINO_DMA) return ran;
  displayDriverChoice = cardDriver;   // loadRuntimeConfig()
  keepFallbackDisplayDriver();
  finishDisplayStart();
  return ran;
}

static void choose(uint8_t driver) {
  preferences.values.clear();
  preferences.putUChar("dispDrv", driver);
  cardDriver = driver;
}

static void testStart() {
  choose(DISPLAY_DRIVER_ARDUINO_DMA);
  bool stays = true;
  for (int i = 0; i < 5; i++) stays = stays && start(true) == DISPLAY_DRIVER_ARDUINO_DMA;
  check(stays, "a driver that starts is kept");
  start(false);
  check(start(true) == DISPLAY_DRIVER_ARDUINO_DMA, "one failed start is tried again");
  start(false);
  check(start(false) == DISPLAY_DRIVER_ARDUINO_DMA, "a successful start resets the count");
  check(start(false) == DISPLAY_DRIVER_ARDUINO, "after two failed starts the driver without DMA starts");
  check(cardDriver == DISPLAY_DRIVER_ARDUINO && displayDriverChoice == DISPLAY_DRIVER_ARDUINO,
        "the fallback replaces the choice on the card");
  check(start(true) == DISPLAY_DRIVER_ARDUINO, "the fallback stays after a restart");
  for (uint8_t driver : {DISPLAY_DRIVER_LOVYAN, DISPLAY_DRIVER_ARDUINO}) {
    choose(driver);
    check(start(true) == driver && !preferences.values.count("dispStarts"), "the other drivers are not counted");
  }
}

static void testClock() {
  displayModuleChoice = 0;
  bool safe = true;
  for (uint32_t hz : {40000000UL, 27000000UL, 20000000UL, 16000000UL, 10000000UL}) {
    lcdFreqHz = hz;
    // What ESP-IDF makes of the request.
    uint32_t real = 80000000UL / (80000000UL / arduinoDmaBusHz());
    safe = safe && real <= hz && real > hz * 9 / 10;
  }
  check(safe, "the bus is never faster than chosen");
  displayModuleChoice = DISPLAY_MODULE_ST7789;
  lcdFreqHz = 40000000;
  check(arduinoDmaBusHz() == 20000000, "the ST-7789 stays at 20 MHz");
}

static void testDrawing() {
  activeDisplayDriver = DISPLAY_DRIVER_ARDUINO_DMA;
  bool complete = true;
  for (int w : {1, 7, 97, 240}) {
    for (int h : {1, 8, 31, 32}) {
      std::vector<uint16_t> picture(w * h);
      for (size_t i = 0; i < picture.size(); i++) picture[i] = (uint16_t)(i * 7 + 1);
      std::fill(screen.begin(), screen.end(), 0);
      drawArduinoBitmap(0, 100, picture.data(), w, h);
      for (int row = 0; row < h; row++)
        for (int column = 0; column < w; column++)
          complete = complete && screen[(100 + row) * 240 + column] == picture[row * w + column];
    }
  }
  check(complete, "every pixel is drawn in its place");
  check(!overwritten && !sending, "nothing is filled while it is being sent");
  check(largestTransfer <= 2044, "a transfer fits the buffer of the bus");
  activeDisplayDriver = DISPLAY_DRIVER_ARDUINO;
  waits = 0;
  uint16_t pixels[240 * 32] = {};
  drawArduinoBitmap(0, 0, pixels, 240, 32);
  check(waits == 0, "without DMA nothing waits");
}

int main() {
  testStart();
  testClock();
  testDrawing();
  printf("%d failed\n", failures);
  return failures ? 1 : 0;
}
