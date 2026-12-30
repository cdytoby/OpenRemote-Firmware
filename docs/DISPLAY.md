> **Note:** this documentation was generated and summarized by AI, from the source code,
> the linked pages and the project's earlier notes. Nothing in it was measured for this
> document. Check the linked sources before you buy or solder anything.

# Display hardware

Which screens fit the remote, how they are connected, and what is known about ghost
touches: the screen reacting although nobody touches it. As of 2026-12-30.

For the boards themselves, see [Hardware compatibility](HARDWARE.md).

## Known screens

| Screen | Fits | Ghost touches reported? | Display chip | Touch chip |
|---|---|---|---|---|
| **BuyDisplay / EastRising ER-TFT028A2-4**, with capacitive touch panel | Rev 6. Rev 5 with soldering | **No.** The Rev 6 author calls it free of them; not tested independently | ILI9341 | FT6206, according to the shop's datasheet list |
| **Adafruit 2770** (CH280QV10-CT, CH280QV10A-CT) | Rev 5 and Rev 6 | **Yes, by many users.** Not every unit has them | ILI9341 | FT6206; FT6236U since March 2021 |
| **2.8" panel with ST7789V** | The firmware has a setting for it. The exact model is not recorded | Unknown | ST7789V | Unknown |
| Adafruit 1774 | **No**: resistive touch, which the board cannot read | - | ILI9341 | None |

All are 2.8 inches with 240 x 320 pixels. Not listed does not mean incompatible, only that
nobody is known to have tried it.

Before buying the ER-TFT028A2-4:

- Choose the option **capacitive touch panel**. Without it, the screen has no touch.
- It is about 0.8 mm thicker than the Adafruit one and needs its own
  [front cover](https://github.com/LORDSn1per/OpenRemote-Hardware/tree/main/CAD).
- Its touch cable goes into connector J6, which only Rev 6 has. For older boards, the
  [OMOTE wiki](https://github.com/OMOTE-Community/OMOTE-Firmware/wiki/How-to-understand-and-modify-the-firmware#option-3-use-a-different-display)
  shows where to solder it.

The similar ER-TFT028A3-4 has an ST7789V, but the shop lists it as an SPI screen. Whether
it has the parallel interface this board needs is not known.

## Interface

| | Picture | Touch |
|---|---|---|
| Name | 8-bit parallel, "8080" or "i80" (also MCU or DBI type B interface) | I2C, address `0x38` |
| Standard? | Yes, a common interface for small screens | Yes. The commands are those of FocalTech's FT6x06 chips |
| Cable | 50 pins, 0.5 mm apart | Adafruit: in the display cable. BuyDisplay: its own, 6 pins, 0.5 mm apart |
| Pins on the ESP32-S3 | data 48, 47, 21, 14, 13, 12, 11, 10; WR 41, RD 42, CS 39, DC 40 | SDA 20, SCL 19, shared with the buttons, motion sensor and battery gauge |

**The order of the pins in the cable is not a standard.** Another screen with 50 pins does
not have to fit, even with the same chips. Compare its datasheet with that of a screen
above, pin by pin.

GPIO 38 switches the power of the display and the touch chip together.

## Display drivers

All three use the same pins, so each works on OMOTE Rev 5 and OpenRemote Rev 6. Choose one
on the remote under *Settings > Debug > LCD Driver*; it needs a restart. Debug is hidden
until you switch on *Debug Menu* under *Settings > About*.

| Driver | Speed | Ghost touches |
|---|---|---|
| **LovyanGFX** (default) | Fastest: 39 frames per second | Most likely to cause them |
| **Arduino DMA** | Almost as fast: 32 at a 20 MHz clock, 36 at 40 MHz | OMOTE reports that it can make them disappear. The picture is confirmed on a remote with this firmware, the effect on ghost touches not yet |
| **Arduino_GFX** | Slow: 13 | The original author had none with it |

Arduino_GFX looks paler than the other two: it does not set the display's contrast curves,
so that it works on every screen. With an ST7789V, this also applies to Arduino DMA.

The speeds were measured by OMOTE on a Rev 5 board with its own test firmware, LovyanGFX
at 40 MHz.

### If the screen stays dark or unreadable

1. Hold **Red + Blue for 7 seconds**. The remote switches to the Arduino_GFX driver with
   the Adafruit settings and restarts. Nothing else changes. On a BuyDisplay screen the
   colours are then inverted, but readable; choose the right screen under
   *Settings > Display > LCD*.
2. If *Arduino DMA* keeps the remote from starting, it goes back to Arduino_GFX by itself
   after two failed starts. If the remote hangs instead of restarting, press its Reset
   button; after the second time it starts with Arduino_GFX.
3. If neither helps, put the SD card into a computer and set `"displayDriver"` to `1` in
   `/config/settings.json`. Installing the firmware again does not help: the remote takes
   its display settings from the card.

## Ghost touches

### What is known

- **They come from redrawing the screen.** The original author counted 288 in 5 minutes
  while the screen was redrawn, and none while it stood still. That high rate never came
  back in later tests, so something else has to come together with it.
- **Most are very short:** about 73% lasted for a single reading.
- **The touch chip reports them like real touches**, with the same strength and size. They
  cannot be told apart by that.
- **It depends on the unit.** According to OMOTE, a screen either has the problem or not,
  and cold may make it worse.

### What is not known

The exact way the noise gets in. OMOTE suspects the I2C wires next to the display's data
wires. The original author suspects the touch sensor itself, and that it calibrates badly
if the screen is already drawing when it gets its power.

### What to do

In this order:

1. Set a **minimum touch time** of about 50 ms in WebConfig, under *Settings > Touchscreen
   and Buttons*. Raise it if needed.
2. Try the driver **Arduino DMA**.
3. Lower the **LCD Clock** in *Settings > Debug*.
4. Try the driver **Arduino_GFX**, if the lower speed is acceptable.
5. Replace the screen with an ER-TFT028A2-4.

The firmware also waits 300 ms after switching the touch chip on before it draws, and with
the Adafruit setting it accepts a touch only when two readings agree.

### Already ruled out

By the original author, on a Rev 5 board: the frequency of the backlight, the LED on
GPIO 45, errors on the I2C bus, the strength of the display signals, charging over USB, and
a hand near the remote.

## References

| Source | What it holds |
|---|---|
| [Phantom touch findings](https://github.com/LORDSn1per/OpenRemote-Firmware/blob/main/archive/remote-2.0-port/PHANTOM_TOUCH_FINDINGS.md) | The original author's measurements, August 2026 |
| [OMOTE wiki, "Ghost touches"](https://github.com/OMOTE-Community/OMOTE-Firmware/wiki/How-to-understand-and-modify-the-firmware#ghost-touches) | Affected screens, drivers with speeds, soldering the BuyDisplay screen. Links to discussions on OMOTE's Discord |
| [OpenRemote Hardware](https://github.com/LORDSn1per/OpenRemote-Hardware#new-buydisplay-lcd) | Why Rev 6 changed the screen, parts to print |
| [Adafruit forum: ghost touches from 2.8" screens](https://forums.adafruit.com/viewtopic.php?t=205693) | User reports. The page could not be opened for this document |
| [FT6x06 on another board](https://github.com/Amperstrand/embassy-stm32f469i-disco/issues/16) | Ghost touches at the screen's edges with the same family of touch chips |
| [FT6x06 application note](https://cdn-shop.adafruit.com/datasheets/FT6x06_AN_public_ver0.1.3.pdf) | The touch chip's registers, sensitivity included |
| [Adafruit 2770](https://www.adafruit.com/product/2770), [Adafruit 1774](https://www.adafruit.com/product/1774), [ER-TFT028A2-4](https://www.buydisplay.com/2-8-inch-240x320-ips-tft-lcd-display-panel-optional-touch-panel-wide-view) | Product pages with datasheets |
