# Hardware compatibility

Which boards the remote firmware and the sensor test run on, and why.

| Board | Processor | Result |
|---|---|---|
| OpenRemote Rev 6 | ESP32-S3-WROOM-1-N16R8 | Supported |
| OMOTE Rev 5 | ESP32-S3-WROOM-1-N16R8 | Should work, without voice search |
| OMOTE Rev 4 | ESP32-PICO-D4 | Does not work |
| OMOTE Rev 3 | ESP32-PICO-D4 | Does not work |
| OMOTE Rev 1 and 2 | ESP32 | Does not work |

Checked on 2026-12-26 by comparing the KiCad board files of
[OMOTE](https://github.com/OMOTE-Community/OMOTE-Hardware) (Rev 3, 4 and 5) and
[OpenRemote](https://github.com/LORDSn1per/OpenRemote-Hardware) (Rev 6) with each
other and with the pins in the firmware. Rev 1 and 2 have no board files there;
the [OMOTE firmware](https://github.com/OMOTE-Community/OMOTE-Firmware) builds them
for the same ESP32 as Rev 3 and 4.

## OMOTE Rev 5

Every processor pin the firmware uses is connected to the same part as on Rev 6:
display, buttons, SD card, infrared, motion sensor, battery gauge and USB. Only
GPIO 45 differs: on Rev 6 it also powers the microphone, on Rev 5 it only drives
an LED.

The original author developed earlier versions of this firmware on a Rev 5. The
current versions have not been tested on one.

| | OMOTE Rev 5 | OpenRemote Rev 6 |
|---|---|---|
| Microphone | None, so no voice search. The sensor test's microphone check cannot pass | Yes |
| Display | Adafruit 2770 (CH280QV10-CT) only | The same, or BuyDisplay ER-TFT028A2-4, whose touch cable needs the added connector J6 |
| **Battery connector J3** | **Pin 1 plus, pin 2 minus** | **Pin 1 minus, pin 2 plus** |
| Charging | About 0.25 A, 500 mA fuse | About 1 A, 1 A fuse |
| Dock charging input | None | Connector J7 |

**The battery connector is reversed.** It is the same connector in the same place,
so a battery that is right for one board is wrong for the other. Check the
markings on the board and the wires of the battery before plugging it in.

The screens that fit, their drivers and ghost touches are in [Display hardware](DISPLAY.md).

## Limits of Rev 5 and Rev 6

From the original author's notes, who checked them in the board files:

- **The remote cannot appear as a USB drive.** Its USB port goes to a CH340C serial chip.
  The processor's own USB pins, GPIO 19 and 20, are used for I2C.
- **The SD card is limited to the slower SPI mode.** The lines for the faster 4-bit mode are
  not connected, and the microphone shares three of the card's pins.
- **Display and touch chip share one power switch**, GPIO 38, so the touch chip restarts
  whenever the display is switched off and on.

## OMOTE Rev 4 and older

The firmware is built for the ESP32-S3. The original ESP32 on these boards cannot
run it, and Studio refuses that chip. Use the
[OMOTE firmware](https://github.com/OMOTE-Community/OMOTE-Firmware), which supports
Rev 1 to 5.

A port would be close to a rewrite:

| | OMOTE Rev 4 | OpenRemote Rev 6 |
|---|---|---|
| Processor | ESP32-PICO-D4 | ESP32-S3-WROOM-1-N16R8 |
| Flash | 4 MB | 16 MB |
| Extra memory (PSRAM) | none | 8 MB |
| Display connection | SPI: SCK 18, MOSI 23, CS 5, DC 9 | 8-bit parallel: data 48, 47, 21, 14, 13, 12, 11, 10; WR 41, RD 42, CS 39, DC 40 |
| Display power, backlight | GPIO 10, 4 | GPIO 38, 9 |
| Buttons | matrix wired directly to 10 GPIOs | TCA8418 keypad chip on I2C, interrupt on GPIO 8 |
| Button backlight | none | GPIO 46 |
| microSD card | none | yes |
| Microphone | none | yes, shares the SD card's pins |
| I2C (SDA, SCL) | GPIO 19, 22 | GPIO 20, 19 |
| Infrared: LED, receiver, receiver power | GPIO 33, 15, 25 | GPIO 5, 4, 6 |
| Motion interrupt, charge status | GPIO 13, 21 | GPIO 2, 1 |

- **No SD card**: configuration, WebConfig, icons, themes and the infrared database
  all live on it. This alone would mean a different design.
- **Memory**: the firmware counts on PSRAM for the screen, web server and backups.
- **Flash**: the firmware is 2.8 MB and its partition layout needs 16 MB.
