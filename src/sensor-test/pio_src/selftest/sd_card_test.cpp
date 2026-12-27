#include "selftest/sd_card_test.h"

#include <Arduino.h>
#include <SD.h>
#include <SPI.h>

#include "hardware/pins.h"

// ---------------------------------------------------------------------------
// microSD test
//
// The card sits behind Q7, a P-channel MOSFET whose gate is pulled to +3.3V by
// R24 and dragged down through R2 from SD_EN - so SD_EN LOW powers the card.
// This mirrors the main firmware's initSdStorage() rather than inventing a
// different sequence, including its 120ms settle and its speed fallback: a
// card that will not train at 20MHz on hand-soldered wiring often mounts
// perfectly at 4MHz, and reporting "no card" in that case would be wrong.
// ---------------------------------------------------------------------------

static const uint32_t MOUNT_SPEEDS_HZ[] = {20000000, 10000000, 4000000, 1000000};
static const char TEST_FILE[] = "/or_selftest.tmp";
// Studio recognises a Sensor Test image by this text.
static const char TEST_TEXT[] = "openremote-selftest";

static SPIClass sdSpi(HSPI);

static void powerOnCard() {
  pinMode(PIN_SD_EN, OUTPUT);
  digitalWrite(PIN_SD_EN, LOW);          // active-low power switch: ON
  delay(120);
}

// Returns the speed the card mounted at, or 0 if it did not.
static uint32_t mountCard() {
  for (uint32_t speed : MOUNT_SPEEDS_HZ) {
    if (SD.begin(PIN_SD_CS, sdSpi, speed)) return speed;
    SD.end();
    delay(40);
  }
  return 0;
}

static const char *cardTypeName(uint8_t type) {
  switch (type) {
    case CARD_MMC: return "MMC";
    case CARD_SD: return "SDSC";
    case CARD_SDHC: return "SDHC";
    default: return "unknown";
  }
}

static void printCard(uint32_t speed) {
  uint64_t sizeMB = SD.cardSize() / (1024ULL * 1024ULL);
  Serial.printf("      mounted at %lu MHz - type %s, %llu MB\n",
                (unsigned long)(speed / 1000000UL), cardTypeName(SD.cardType()), sizeMB);
}

static void printMountFailure() {
  Serial.println("      SD FAIL - no card responded at 20/10/4/1 MHz");
  Serial.println("      check: card inserted? J5 solder? SD_EN(GPIO16) -> Q7 -> /SD_3V3?");
  Serial.println("      probe TP17=SD_CS TP18=SD_MOSI TP19=SD_SCK TP20=SD_MISO TP23=SD_3V3");
}

static String readTestFile() {
  File file = SD.open(TEST_FILE, FILE_READ);
  return file ? file.readString() : String();
}

// Mounting proves the card answers; a write proves the bus is good in both
// directions and that the card is not write-protected or worn out.
static bool verifyReadWrite() {
  File file = SD.open(TEST_FILE, FILE_WRITE);
  if (!file) {
    Serial.println("      SD FAIL - card mounted but a test file could not be created");
    return false;
  }
  file.print(TEST_TEXT);
  file.close();

  String back = readTestFile();
  SD.remove(TEST_FILE);
  if (back != TEST_TEXT) {
    Serial.printf("      SD FAIL - wrote 19 bytes, read back %u\n", back.length());
    return false;
  }
  Serial.println("      read/write verified - pass");
  return true;
}

bool testSdCard() {
  Serial.println();
  Serial.println("[4/4] microSD card");

  powerOnCard();
  sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);

  bool passed = false;
  uint32_t speed = mountCard();
  if (speed) {
    printCard(speed);
    passed = verifyReadWrite();
    SD.end();
  } else {
    printMountFailure();
  }
  sdSpi.end();
  return passed;
}
