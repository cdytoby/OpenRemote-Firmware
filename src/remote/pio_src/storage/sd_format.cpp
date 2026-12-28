#include "storage/sd_format.h"

#include <Arduino.h>
#include <SD.h>

#include "hardware/pins.h"
#include "storage/sd_card.h"

// Puts a new, empty FAT file system on the card. Everything on it is lost.
//
// The SD library only formats a card it finds no FAT file system on, which is
// what an exFAT, NTFS or GPT card looks like to it. A card that does mount is
// brought to the same state first, by clearing sector 0: the partition table,
// or the boot sector of a card without one. FatFs then writes a Master Boot
// Record with one partition, FAT32 except on very small cards.
//
// With onlyIfUnreadable, a card that does mount is left exactly as it is.
//
// The card is left unmounted; the caller restarts the remote.
bool formatSdCard(bool onlyIfUnreadable, bool &formatted, String &error) {
  formatted = false;
  pinMode(PIN_SD_EN, OUTPUT);
  digitalWrite(PIN_SD_EN, LOW);
  delay(120);
  sdSpi.begin(PIN_SD_SCK, PIN_SD_MISO, PIN_SD_MOSI, PIN_SD_CS);

  const uint32_t speeds[] = {20000000, 10000000, 4000000, 1000000};
  bool mounted = SD.cardType() != CARD_NONE;
  for (uint8_t i = 0; !mounted && i < sizeof(speeds) / sizeof(speeds[0]); i++) {
    SD.end();
    delay(20);
    mounted = SD.begin(PIN_SD_CS, sdSpi, speeds[i]);
  }
  if (mounted && onlyIfUnreadable) {
    sdReady = false;
    SD.end();
    return true;
  }
  if (mounted) {
    // Read back, because a worn-out card can accept writes and ignore them.
    uint8_t sector[512] = {};
    bool cleared = SD.writeRAW(sector, 0);
    memset(sector, 0xFF, sizeof(sector));
    cleared = cleared && SD.readRAW(sector, 0);
    for (size_t i = 0; cleared && i < sizeof(sector); i++) cleared = sector[i] == 0;
    if (!cleared) {
      error = "The SD card does not accept changes. It may be worn out or write-protected";
      return false;
    }
  }

  sdReady = false;
  for (uint8_t i = 0; !formatted && i < sizeof(speeds) / sizeof(speeds[0]); i++) {
    SD.end();
    delay(20);
    formatted = SD.begin(PIN_SD_CS, sdSpi, speeds[i], "/sd", 5, true);
  }
  SD.end();
  if (!formatted) {
    error = mounted ? "The SD card was erased, but could not be formatted"
                    : "No usable SD card found in the remote";
  }
  return formatted;
}
