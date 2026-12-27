# Sensor Test changelog

Newest first. The version itself is set in `version.ini`.

## 3.0.1 - 2026-12-27

- Fixed: when the microphone check failed, the result said the microphone is
  "unpowered by design on Rev 6". It does have power, so a failure is a real
  fault. The result now points to the details above it.

## 3.0.0 - 2026-12-26

- Versions now have three numbers (major.minor.patch), following semantic
  versioning. The test itself is unchanged.

## 2.12 - 2026-12-26

- The released file is now called OpenRemote_SensorTest_2.12.bin, without
  _factory. It is still the complete image, and the test itself is unchanged.

## 2.11 - 2026-12-25

- The version now comes from version.ini and is shown on the dashboard and
  at the start of the serial log.

## 2.10 - 2026-08-29

- Replaced the seven-page carousel with a single live dashboard: I2C and
  I2S device status, accelerometer bars, microphone level, battery and
  touch are all on screen at once. A fault is now visible next to the
  things that work rather than having to be waited for.
- Auto-sleep removed. This is a bench instrument and blanking the screen
  mid-measurement was actively unhelpful.
- Drawing is split into a static pass plus per-region updates, because
  repainting the whole screen at 10Hz on this synchronous 8-bit bus
  tears and flickers.

## 2.00 - 2026-08-29

- Added a power-on self-test that PROVES each display bus pin can actually
  reach both levels, instead of trusting that a write succeeded. A white
  screen with "LCD init completed" in the log is the signature of a bus
  pin that is shorted or open: Arduino_GFX has no way to detect it, so
  this measures every pin by reading it back. If anything fails it prints
  SCREEN FAIL and names the pin, its GPIO and its J2 connector pad.
- Added a microSD test (power, mount with speed fallback, then a real
  write/read/delete round-trip) and an I2S microphone test. GPIO45
  powers the mic and also lights D3, so a lit D3 confirms mic power.
- Every pin number is verified against the Rev 6 KiCad netlist, not
  inherited from the Rev 5 demo. All 17 previously-used pins were checked
  and matched; the SD and mic pins are new here.
