# To do

## Make the Media widget work with Chromecast

The widget shows the title, source, progress and poster of what is playing. Only the
dock supplied these, so since the dock was removed in firmware 7.1.0 it always shows
*Nothing playing*. Controlling a Chromecast over Bluetooth is not affected.

- **Remote**: find the Chromecast on the network and ask it over Wi-Fi what is playing,
  then fill in `nowPlaying` and set `nowPlayingDirty`. The widget's drawing code is still
  there; `ORUSB MEDIADEMO ON` shows it with sample data.
- Posters: download, scale and cache them in `/media/art`. The code that filled
  `mediaArtPixels` was removed with the dock.
- Battery: Wi-Fi is normally off. Decide when to ask, such as when the widget appears, on
  waking and after a command, and measure what it costs.
- **WebConfig**: a Chromecast's name on the network often differs from the device's name
  in OpenRemote, so a way to choose it is needed again.
- Texts: remove the notes that the widget does not work, in the main `README.md`,
  `src/remote/README.md`, `src/webconfig/README.md` and on WebConfig's Widgets page.

## Split the embedded images out of WebConfig.html

`src/webconfig/WebConfig.html` holds 11 images as base64 text, 0.9 of its 1.9 MB. That
makes the file hard to read, search and compare, and a careless search-and-replace
can damage an image.

- Move the images to files of their own, such as `src/webconfig/images/`.
- Studio, the remote and WebConfig's own update all install one `.html`. Simplest is
  to keep that: both release scripts put the images back in, so the released file
  stays the same. The source then no longer works on its own; check how to open it
  while developing.
- Check that the released file is identical to one made before the change.
- Texts: "For developers" in `src/webconfig/README.md`; its warning about editing with
  scripts can go.

## Correct the sensor test's monitor speed

`src/sensor-test/platformio.ini` sets `monitor_speed = 460800`, but the test prints at
115200, so PlatformIO's serial monitor shows unreadable text. Set it to 115200, and
remove the workaround under "Visual Studio Code and the command line" in
`src/sensor-test/README.md`.

## Formatting the SD card: what is not tested on a remote

Tested on a remote with an 8 GB FAT32 card (2026-12-26, firmware 6.16, Studio
2.91): *Setup New Remote* with **Format SD card** on. Formatting took 2 seconds,
the remote restarted, Studio reconnected and installed everything. `ORUSB FORMATSD
UNREADABLE` left the readable card alone.

Only simulated: a card the remote cannot read (exFAT, or none), and the question
Studio then asks. Not tried: a large card, where formatting takes longer, and
whether a computer reads the formatted card.
