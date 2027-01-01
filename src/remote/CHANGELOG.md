# Remote firmware changelog

Newest first. The version itself is set in `version.ini`.

## 7.5.0 - 2027-01-01

- "Stay connected" keeps Wi-Fi for up to four hours with the screen off, the same hold a
  connected TV gets, instead of giving way after the Deep Sleep time. The Deep Sleep
  setting stays the floor for everything else, and Settings > Debug > Bluetooth Sleep
  still gives up the hold. Wi-Fi connects again when the remote wakes up.

## 7.4.0 - 2026-12-30

- A minimum touch time against ghost touches: a shorter press on the screen does nothing.
  Set it in WebConfig 4.4.0 under Settings > Touchscreen and Buttons, up to 500 ms. It is
  off by default, which is how it was before. Swiping, scrolling and sliders are not
  affected. Voice search starts after this time instead of at once.
- The maximum touch time is a setting too: tiles and activities ignore a longer press. It
  was always 420 ms, which is still the default. It can also be switched off.
- The same two settings for the physical buttons, both off by default. With a maximum, a
  button acts when it is released and no longer repeats while held. Settings navigation and
  the button shortcuts are not affected, and voice search has no maximum.
- The log shows presses that were too short, and buttons held too long.
- A third display driver, Arduino DMA, under Settings > Debug > LCD Driver. OMOTE reports
  that it can make ghost touches disappear and is nearly as fast as LovyanGFX. LovyanGFX
  stays the default. The clock can be set for it as well.
- If the new driver does not start twice in a row, the remote uses Arduino_GFX without DMA
  from then on. Holding Red + Blue for 7 seconds resets the display settings as before.
- Longer battery life: an open Bluetooth activity and "Stay connected" no longer keep the
  remote out of deep sleep.
  - Wi-Fi, and a TV that is not connected, give way after the Deep Sleep time.
  - A TV that is connected gives way after 4 hours with the screen off, because
    disconnecting can pause a Chromecast. Settings > Debug > Bluetooth Sleep drops this
    exception.
  - Both connect again when the remote wakes up. Waking from deep sleep takes about 3
    seconds.
  - The same goes for a forgotten WebConfig page, and for the clock update at 3 am, which
    goes back to deep sleep at once.
- While a paired TV is not found, the remote advertises once a second, and every 10 seconds
  after two minutes, instead of 5 to 10 times a second for ever. Waking the remote starts
  again with once a second. Pairing is as fast as before.
- Wi-Fi connects faster: it starts on the channel used last, asks the router for the same
  address again after deep sleep (a restart forgets it), and skips fixed waiting times and a check of the address of 1 to 2 seconds.
- Wi-Fi stays on for 15 seconds after a command for Home Assistant, MQTT or Homebridge
  instead of about one, so that the next one is sent at once.
- Wi-Fi connects when the remote wakes up, if the open activity or device has such commands.
- Wi-Fi uses power saving except in WebConfig and transfers, and a deeper one with the
  screen off.
- Only the Home Assistant states on the current page are read. A tile on any page kept
  Wi-Fi on whenever the screen was on.
- Fewer attempts while Wi-Fi cannot be reached: "Stay connected" up to 30 minutes apart
  with the screen off, the weather up to an hour apart.
- Fixed: a clock update that failed at 3 am was repeated without a pause for up to an hour
  while a connection kept the remote out of deep sleep.
- Fixed: Bluetooth stayed off if the remote was picked up during the clock update at 3 am.

## 7.3.0 - 2026-12-29

- An active device button only takes over the physical buttons that are assigned
  on its device's page. The others keep what the activity assigned to them;
  before, they did nothing.
- One activity can be auto-active: it starts whenever the remote starts, with its
  commands, as if it was tapped. Mark it in WebConfig 4.3.0 under Activities.
  Waking up continues where the remote was, as before. After a crash the activity
  opens without sending commands.
- An activity can have a leave sequence: a macro that runs when you leave the activity.
  Leaving no longer turns off devices by itself.
- Entering another activity first runs the leave sequence of the old one. Its *Power Off*
  is left out for devices that the new activity turns on with *Power On*.
- Enter and leave sequences always send a device's own power commands. Only *Power On* and
  *Power Off* depend on what the remote remembers.
- *All Off* is now called *Leave activity*, no longer turns off devices, and can also be a button on the screen.
- Devices with power memory have two more commands, *Power On* and *Power Off*. They send
  the chosen command only if the device is not already on or off, and work on buttons and
  in macros.
- Links to another activity on an activity's page are no longer shown.
- Up to 48 macros instead of 24.
- Fixed: power memory did not work with a power command after the 128th of a device.
- Fixed: Bluetooth commands removed in WebConfig came back, with their buttons on
  the device's page and on the remote, at the next start or connection. Missing
  commands are now only added when a TV is paired, or if the paired TV has no
  Bluetooth device at all.
- Commands added by pairing work at once instead of after the next restart.
- Commands for Home Assistant, MQTT and Homebridge no longer hold up the remote. Buttons,
  screen, infrared and Bluetooth keep working while one is being sent. The status bar
  flashes when it is sent.
- Only one of these commands is sent at a time; others are ignored meanwhile. Macros and
  activities wait for their turn instead, and continue once a command is sent. How long
  the remote tries is a setting in WebConfig, 10 seconds by default.
- The remote no longer waits until Home Assistant has finished a command, such as a scene
  with a slow device.
- States shown on tiles are read in the background too.
- Fixed: the remote could restart by itself after pressing Power several times while Home
  Assistant did not answer. It missed the releases and took the presses for holding
  Power for seven seconds.
- Fixed: an upload to the remote's web address in the wrong format crashed it.
  WebConfig itself never sends one.

## 7.2.1 - 2026-12-27

- Fixed: every restart of Bluetooth, for example by opening WebConfig, lost about
  10 KB of internal RAM. After a few hours the WebConfig page did not open, Wi-Fi
  did not come back after leaving it, and the remote could crash.
- Leaving WebConfig no longer switches Wi-Fi off for a moment. Bluetooth started
  before the web server had given its memory back.
- If WebConfig cannot start for lack of memory, the remote says so instead of
  showing an address that does not answer.

## 7.2.0 - 2026-12-27

- Wi-Fi and Bluetooth can stay on together. They did not fit into internal RAM:
  starting Bluetooth switched Wi-Fi off, and Wi-Fi often could not start again
  while Bluetooth was loaded. Most of their buffers are in PSRAM now, and
  Bluetooth that nothing is using gives its memory back when Wi-Fi needs it.
  Wi-Fi still switches itself off when idle unless Settings > Wi-Fi > "Stay
  connected" is on.
- Wi-Fi always leaves Bluetooth its share of the radio. Connecting or scanning
  on the Wi-Fi page switched that off while Bluetooth was running.
- Fixed: Settings > Bluetooth showed "waiting to reconnect" for ever, because
  the remote was only findable while a Bluetooth activity or device was open.
- Fixed: a newly paired TV had no buttons until the next restart.
- Fixed: an activity that reaches its Bluetooth device only through a macro, or
  through the buttons of a device button, did not keep the TV connected.
- Fixed: a Bluetooth key press did not resume Bluetooth that was suspended.
- Fixed: pairing failed at once if the clock was being synchronised.
- The serial log says why a Bluetooth key press was not sent.
- With two or three paired TVs, the button subscriptions of one are no longer
  lost to another.
- Fixed: with 12 or more infrared devices, the Bluetooth device was missing on
  the remote. Only 12 devices were loaded, the .ir files first, and the rest was
  left out without a word, although WebConfig listed them all. A device button
  for a missing device looked like a plain button and did nothing. The same
  happened to learned, Homebridge, MQTT and Home Assistant devices.
- The remote loads 24 devices. Those that are not infrared files always get their
  place first. If some still do not fit, the Devices list says how many did.
- Bluetooth symbol in the status bar, beside the Wi-Fi symbol: bright while a TV
  is connected, dimmed while the remote waits for one.
- Leaving WebConfig ends its server completely. It kept its internal RAM, 12 KB
  for the task alone, until the next restart.
- Fixed: All Off on the WebConfig page left WebConfig running and Bluetooth off.

## 7.1.0 - 2026-12-26

- All settings are on the SD card, which decides. Internal flash only keeps a
  copy, renewed at every start, for the display and for a start without a card.
  New files: /config/settings.json, /config/credentials.json (Wi-Fi networks,
  Homebridge, MQTT and Home Assistant logins, in readable form) and
  /config/bluetooth.json. Each keeps its version before as .previous.json.
  runtime.json now holds devices, activities, macros and pages only.
- Bluetooth pairings are on the card, so they survive a complete installation
  of the firmware. They are kept per remote, since they only work with the one
  that made them.
- The battery history and learned average have a copy on the card,
  /logs/battery-history.json, also per remote. Written when a charger is
  connected, once a day and before deep sleep; read only if flash is empty.
- Moves the settings by itself at the first start. WebConfig, Studio and older
  backups work as before: a "settings" block that arrives in runtime.json is
  moved into the new files.
- Removed the dock: Settings > Dock, pairing, the ESP-NOW link, infrared and
  RF433 through it, Homebridge, Home Assistant and MQTT through it, and its web
  server commands (/api/dock, /api/espnow, /api/rf/learn, /api/cast/scan,
  /api/media/adb, /api/identify/dock). The remote always sends infrared itself
  and reaches smart home servers, weather and time over its own Wi-Fi.
- Saved RF433 commands stay in the configuration but do nothing.
- The Media widget got titles, progress and posters only from the dock, so it
  now always shows "Nothing playing".
- Fixed: a Wi-Fi network or a Homebridge, MQTT or Home Assistant login was
  written to the card only with the next change to another setting, and until
  then a restart brought the old one back. The same for a forgotten network.
- Fixed: the LCD driver, clock, buffering, pressure and backlight frequency
  chosen under Debug were undone by the second restart.
- Fixed: Home Assistant and MQTT on/off and "via dock" were on the card only
  after a WebConfig sync.
- If the display settings on the card differ from the ones the remote started
  with, it restarts once by itself to apply them.
- Restore Factory Settings also deletes the Bluetooth pairing records.
- /api/config and ORUSB READ of runtime.json no longer contain passwords;
  WebConfig never used them. ORUSB READ can read the three new files.
- Going back to older firmware: it takes the settings from internal flash, but
  paired docks and icon and text sizes have to be set again.
- Fixed: restoring a full backup lost the layout, button assignments, theme and
  power tracking of every device page, and the widgets on the Activities page.
  They were always in the backup, so older backups restore completely now.
- Fixed: restoring a single device, or a backup of one kind, did the same to the
  devices and widgets that were not in it.
- A full backup also has the Bluetooth pairings and the battery history. They are
  put back only if the remote has no pairing, or a shorter history. The remote
  restarts once after pairings were restored.
- A backup that would miss a file, because it could not be read or memory ran
  out, now fails instead of being saved incomplete.
- An activity starts with a tap anywhere on it, instead of sliding its icon to the
  right. This also applies to activities placed on an activity's page. A swipe that
  starts on an activity now changes the page.
- The Power button is assigned in WebConfig like the other buttons, per activity and
  per device. It no longer turns everything off and leaves the activity; unassigned, it
  does nothing. Assign *Remote > All Off* to any button to get that back. New devices
  with a command such as Power get it assigned automatically.
- Fixed: a macro assigned to a physical button did nothing. WebConfig offered it, but the
  firmware ignored it.
- WebConfig shows which devices the power memory has as on, and *Mark ON* and *Mark OFF*
  correct it (poweredOn in /api/status, and POST /api/devices/power).
- Holding Power for seven seconds still restarts the remote. Pressing it also sends
  what it is assigned to.
- New USB command ORUSB BACKUP, and ORUSB READ of backups in larger blocks, for
  *Backup* in Studio 3.1.0.

## 7.0.0 - 2026-12-26

- Versions now have three numbers (major.minor.patch), following semantic
  versioning. The firmware itself is unchanged.
- Needs Studio 3.0.0 or newer: older ones, the original's included, read the
  version as a decimal number, and refuse to work with the SD card of a
  remote that reports 7.0.0. They can still install the firmware.

## 6.17 - 2026-12-26

- Released as one file, OpenRemote_6.17.bin: the complete image that was
  called ..._factory.bin before. The application-only file is gone. Do not
  install it over Wi-Fi: firmware before 6.15 accepts it and writes it to
  the wrong place.
- The firmware itself is unchanged.

## 6.16 - 2026-12-26

- The firmware is no longer updated over Wi-Fi, only over USB with Studio.
  Removed /api/firmware, /api/firmware/stage, /api/firmware/install and the
  "firmware" target of /api/upload, so an older WebConfig cannot do it
  either, and USB file writes to /firmware/. Updating the dock and
  WebConfig itself is unchanged.
- New USB command ORUSB FORMATSD: formats the SD card, whatever it was
  formatted with before, and restarts. Studio 2.91's Prepare SD Card uses it.
  ORUSB FORMATSD UNREADABLE leaves a card alone that can be read; Setup New
  Remote uses that one. ORUSB PREPARESD says whether the card is unreadable.
- Removed /api/sd/format, WebConfig's "Format SD Card". It did not format
  the card, only delete most folders on it.

## 6.15 - 2026-12-25

- Updating over Wi-Fi refuses a complete image (..._factory.bin, for
  setting up a blank board) and says which file to choose instead. It
  was accepted before: it begins with the bootloader, itself a valid
  ESP32 image, so the checks passed and the bootloader would have been
  written where the firmware belongs.

## 6.14 - 2026-12-25

- Device buttons on activity pages (page item type "device", added in
  WebConfig 3.51). Tapping one hands every physical button to that device,
  using the assignments of the device's own page; tapping it again hands
  them back to the activity. One at a time: activating another switches
  over. A button the device leaves unassigned does nothing - it does not
  fall through to the activity.
  The state survives page swipes, screen-off and deep sleep. Starting an
  activity, All Off and a WebConfig sync reset it to inactive. While a
  device page is open, that page's device still has the buttons.
- A device button counts as the activity using that device, exactly as a
  command button does (Bluetooth connection, All Off, media widget).

## 6.13 - 2026-12-25

- Settings > Wi-Fi > "Stay connected" (off by default). On, the station is
  never shut down for being idle, is reconnected whenever it drops, and
  stays associated while the screen is off: the remote then uses the same
  connected idle a Bluetooth activity does (automatic light sleep between
  beacons) instead of explicit light sleep and deep sleep, both of which
  power the radio down. Costs standby battery life. Switching Wi-Fi off
  switches it off too. Saved in NVS (wifiKeep) and runtime.json
  (keepWifiConnected).
- A Wi-Fi symbol in the status pill, left of the time, while the station
  is connected - whatever brought it up. The pill widens for it with a
  12-hour clock or no clock; a 24-hour time leaves room already.

## 6.12 - 2026-11-17

- Device pages show exactly the screen designer's layout. A button
  deleted in the designer stayed on the remote after a sync, at its old
  position and under whatever was placed there - commands not in the
  layout were never moved off their list position, and every command
  was drawn. Commands a non-empty layout leaves out are now hidden from
  the page; they remain usable by activities and the physical buttons.
  An empty layout still shows every command, as WebConfig does.
  (Reported by a user on 5.96 / WebConfig 3.45: "doesn't remove buttons
  I've deleted and buttons I've placed are overlapping".)

## 6.11 - 2026-10-30

- Power widget off full screen: the headline is the charge used over the
  range ("29 mAh") rather than the average current. The large tile's
  small line reads "29 mA avg • 1 hour" (losing "avg", then the range,
  before ever being cut short); the slim tile and custom-widget cells say
  "in 1 hour". The headline has room for "9,240 mAh" at full size.
  Full screen is unchanged.

## 6.10 - 2026-10-30

- The brightness panel opens above a full-screen widget. It was built on
  the page's own root, and the full-screen widget is a later child of
  uiRoot drawn over every page, so it covered the panel; the panel is
  on uiRoot now.
- Power widget: the battery level where the graph starts and where it
  ends - in full screen beside "-1 h" and "now", on the large tile as a
  second line under the mAh. History points carry the level (packed into
  the same 8 bytes), a new point is kept whenever it moves a whole
  percent, the start is interpolated between the points around it, and
  the end is the gauge now. Rebuilt histories take it from the log.
- Charge figures are never cut short: "2,340 mAh" up to 9,999 mAh, then
  "10.34 Ah" (6.05's "1.40 Ah" from 1000 mAh is gone), and the
  full-screen figures and tile headlines step down a font size when a
  number would not fit - a week read "35..." on the large tile. If the
  large tile cannot fit the charge and the range, it drops the range.

## 6.09 - 2026-10-30

- Power graph colours are drawn solid under the line. At 65% opacity the
  widget's wallpaper showed through and shifted every chosen colour (an
  orange-red read as brick, cyan as teal, a dark purple almost vanished),
  so the chart no longer matched its own legend.

## 6.08 - 2026-10-30

- Power graph: nothing above the line. The state colours now fill only
  the area under it; the tint of the same colour above it, and the faint
  grey well behind the whole graph, are gone (Phillip's call).
- The charging strip is an eighth of the graph's height (at least 4 px)
  instead of 3 px.

## 6.07 - 2026-10-30

- The Power widget keeps the history length chosen in its full-screen
  menu. It used to apply to that one view only, so closing it and opening
  it again went back to the WebConfig setting. The choice now becomes the
  setting itself - the Power widget's, or the custom widget's it is part
  of - updates the tile behind it, and is saved to runtime.json
  (widgets.power.range / customWidgets[].powerRange), so it survives a
  reboot and WebConfig shows it.

## 6.06 - 2026-10-30

- Fixed: starting Chromecast within seconds of a cold boot restarted the
  remote (6.03-6.05). Wi-Fi was still up for the boot clock sync, the
  Bluetooth stack's ~72 KB start left 11 KB of internal RAM, and it
  asserted creating a queue. The Power widget's buffers (6 KB graph
  scratch, 8 KB log-rebuild chunk, 1.5 KB PM dump) had moved that close
  to the edge; they are in PSRAM now (RAM 134.6 KB, below 5.99's).
- And a margin: below 105 KB of free internal RAM with Wi-Fi up only for
  background work, Bluetooth waits up to 10 s for a clock sync in
  progress, then stops Wi-Fi before it starts. WebConfig, transfers and
  dock updates keep their Wi-Fi.

## 6.05 - 2026-10-30

- Power widget history of 1 day, 3 days and 1 week (WebConfig 3.48 and
  the full-screen menu). The history holds 32768 points (256 KB PSRAM,
  was 8192 - about 11 hours of BLE idle at one point per 5 s); BLE idle
  is now averaged over 30 s windows.
- After a reboot or deep sleep the week is rebuilt from battery.prev.csv
  and battery.csv 8 KB per loop pass, then joined ahead of the points
  recorded meanwhile, so the up-to-half-megabyte read never delays a wake.
- Long ranges redraw every 30 s; the graph skips straight to the range's
  first point. A charge of 1000 mAh or more reads in Ah ("1.40 Ah"), and
  the full-screen menu's nine rows fit without scrolling.

## 6.04 - 2026-10-30

- Power widget colours are chosen in WebConfig 3.47 (widgets.power.colours:
  inUse, light, deep, charging, line as "#rrggbb"); 6.03's colours remain
  the defaults for any that are not set.
- The charging strip is drawn over the graph's fill; underneath it, the
  fill tinted it (a green strip read as teal over light sleep).

## 6.03 - 2026-10-30

- Power widget (WebConfig 3.46 to place it): estimated current over the
  last 1, 5 or 10 minutes, 1, 6 or 12 hours, as a line over shading for
  in use (orange), light sleep including BLE idle (blue) and deep sleep
  (purple), with a green strip while charging. Slim, large and full
  screen, and as an element of a custom widget beside any other. Shows
  the average mA, mAh used and each state's share of time; full screen
  adds a history-length dropdown, mA gridlines and mAh per state. The
  drawing lives in power_widget.h, shared with tools/widget_preview,
  which renders it on a desktop for review.
- The history: a point per change in PSRAM (8192), sampled every second
  awake and every five in BLE idle - RAM only, never a wake-up - plus
  one per logged power event; rebuilt from the last 12 hours of
  /logs/battery.csv at boot, so a deep sleep keeps its place.
- The milliamps are a model (Rev 6 has no current sense): screen and
  backlight by brightness, Wi-Fi, the BLE link, and in BLE idle the
  power manager's own share of time asleep / at 80 / at 240 MHz.
- Battery widget option "percentInIcon": the level drawn inside the cell
  on the large tile and full screen, white over a dimmed fill.

## 6.02 - 2026-10-29

- Battery log "sleep=NN%" is right. The power manager prints the 80 MHz
  modes' frequency as "80 M" (padded before the M), which 5.99-6.01 read
  as one token, so SLEEP and APB rows never parsed and every line said
  sleep=0% - even on 6.00, where serial showed ~88% light sleep.

## 6.01 - 2026-10-29

- Battery log: "ble-link-up" / "ble-link-down" lines (detail: in
  ble-idle, screen off or awake). With 6.00's working light sleep the
  Chromecast dropped the link once after ~4 minutes of BLE idle, and
  nothing recorded it; tonight's log should say whether that repeats.

## 6.00 - 2026-10-29

- BLE-connected idle really light-sleeps now. IRremote's receive timer
  was created at boot and only ever stopped, never deleted, and an
  enabled ESP32 gptimer holds an APB_FREQ_MAX power lock, so automatic
  light sleep never happened once: 5.99's battery log read sleep=0% in
  every BLE-idle stretch, and the PM report over USB showed gptimer_0_0
  held 100% since boot with light_sleep_counts:0. The CPU sat at 80 MHz
  the whole time - the ~1-3 %/h (roughly 20-60 mA) seen with Chromecast.
  stopIrReceiver() now deletes the timer after every IrReceiver.stop();
  IR learning's IrReceiver.start() recreates it.

## 5.99 - 2026-10-29

- The battery figure at the top of Settings updates while you look at
  it. The Settings page has been built once and kept since 5.91 (for
  instant swipes), so its percentage, bar and charging chip stayed at
  whatever they were when it was built until a sub-page was opened and
  closed. They are now refreshed in place every 2 s when they change,
  and at once when a swipe lands on Settings or the screen wakes on it.
- "Until empty" shows a figure straight away. A discharge only counted
  once the battery fell below 3.97 V (5.85's guard against learning
  charger top-ups), which from full took most of a day, so it read
  "Collecting data" all day. The charging state already holds "charging"
  through a completed charge, so its drop is a real unplug: segments now
  count from then. Before the model has 0.3% over half an hour, the
  measured drop or the fuel gauge's own rate fills in. A segment saved
  as provisional by 5.98 is kept and counted.
- Battery log: BLE-idle samples and ble-idle-exit lines carry the share
  of time the CPU spent light-sleeping ("sleep=NN%", from the power
  manager's profiling counters). The 5.98 log showed 1-3%/h in BLE idle,
  far above what light sleep should cost, but not whether the CPU was
  failing to sleep or something drew current while it slept.

## 5.98 - 2026-10-29

- ORUSB READ now serves /logs/battery.csv and /logs/battery.prev.csv.
  5.97's note said it already did; it did not - USB reads are limited to
  an explicit list of paths, which held only WebConfig, runtime.json and
  the screenshot.

## 5.97 - 2026-10-29

- Battery log. Phillip saw 100% to 94% overnight with everything off
  and the remote had woken from deep sleep, but nothing on the remote
  recorded what it did in between. /logs/battery.csv on the SD card now
  gets one line per power event - boot (reset reason and wake cause),
  screen on/off, BLE-connected idle in/out, light sleep and its wake
  cause, deep sleep, charger in/out - plus a sample every 10 minutes
  while the firmware runs. Each line: trusted epoch (0 until the clock
  is real), uptime, event, percent, millivolts, gauge rate %/h, charging,
  detail. Rotated to battery.prev.csv at 256 KB.
- Readable over Wi-Fi while WebConfig's server is up: GET
  /api/battery/log (CSV) and /api/battery/history (the 49 samples kept in
  NVS), both behind the usual token. Over USB, ORUSB READ
  /logs/battery.csv already works.

## 5.96 - 2026-10-28

- Settings sliders can be dragged again. The left-to-right "back" swipe
  in a Settings sub-page is read from the raw touch-down and touch-up
  points (LVGL withholds the gesture on scrollable pages), and it never
  asked what the touch started on - so sliding any slider 60 px to the
  right left the page instead, which is most of every slider's travel.
  A touch that starts on a slider, arc, roller, switch or dropdown (or
  inside one) is now never a back swipe or a page flick.

## 5.95 - 2026-10-28

- Settings > Display "Swipe time", 50-800 ms in 10 ms steps (default
  350): how long Snap, Stack and Fade take. Replaces their fixed 350/400/
  300 ms; each keeps its own easing. None is instant and Glide follows
  the finger, so neither uses it. Saved to NVS ("swipeMs") and
  runtime.json ("pageSwipeMs").

## 5.94 - 2026-10-28

- FIXED: with a Page swipe style other than Glide, a flick did nothing on
  any page whose content can scroll - a device page, for one - so the
  remote could be stuck on it. 5.93 relied on LV_EVENT_GESTURE, which
  LVGL never sends once any scrollable ancestor has claimed the touch
  (the reason the Settings back-swipe reads raw touch points too). The
  flick is now recognised in lvTouchRead() from the raw points: 50 px
  sideways, mostly horizontal, not on an activity slide, a slider, an arc
  or a roller. lv_indev_wait_release() then stops the release from
  pressing whatever button the flick started on.
- The visible page is no longer retaken in the background every 2 s.
  Something on it redraws constantly, so it was always stale again and
  each retake cost ~40 ms of CPU. It is retaken only when a swipe or
  transition starts and needs it; neighbours are still kept ready in the
  background. A rate-limited log names the redrawing area.

## 5.93 - 2026-10-28

- New Settings > Display "Page swipe" choice, applied immediately:
    Glide  the page follows the finger, then glides into place (as before)
    None   the next page appears at once
    Snap   a flick sends the next page in, fast then easing, 350 ms
    Stack  the next page slides in over the old one, which dims behind
           it, with a small overshoot, 400 ms
    Fade   the old page fades into the new one, 300 ms
  Snap, Stack and Fade are flick gestures, not finger-following, and run
  on a transition layer of two page snapshots above the strip, so each
  frame is two image copies whatever the pages hold. The strip itself
  switches instantly underneath, and the page change is applied when the
  transition ends. Saved to NVS and runtime.json ("pageSwipeStyle").
- Neighbouring pages are now ready when a swipe starts. 5.92 logged most
  swipes sliding at least one live page (40-75 ms frames): leaving a
  device page rebuilds the whole strip, and every wake threw all
  snapshots away. A snapshot is now either invalid (the page really
  changed: re-render, rebuild, a visible redraw) or merely stale (a wake,
  a live-tile refresh, 20 s of age), and a stale one is still used. After
  a strip rebuild the visible page and its neighbours are retaken at once,
  while the screen is still, instead of waiting for the next idle passes.
  A swipe that still meets an invalid neighbour retakes it first.

## 5.92 - 2026-10-28

- 5.91 measured 10-14 fps: most swipes still slid live pages. Landing on
  a page re-rendered it, and renderCurrentPage() threw away every page's
  snapshot, not just its own; and something on the visible page redraws
  about once a second, so its snapshot was usually stale when the next
  swipe began.
- renderCurrentPage() now invalidates only the page it renders.
- A swipe that starts on a page whose snapshot is stale takes it there and
  then (one ~45 ms render at the start), so the whole slide uses
  snapshots. The visible page is otherwise retaken at most every 2 s.
- The frame-rate line says how many frames slid snapshots, and each swipe
  logs which pages it used and any snapshot it had to take.

## 5.91 - 2026-10-28

- Page swipes slide pictures of the pages instead of the live pages. 5.90
  measured a full-screen frame mid-swipe at 45-82 ms (7-12 fps): every
  pixel of the wallpaper, the translucent cards and their rounded corners
  was redrawn each frame, and RGB565 or calibration off made no visible
  difference. Each page slot now keeps a snapshot (240x320 RGB565, 150 KB
  of PSRAM, four at most). When the strip starts scrolling, slots with a
  current snapshot show it and hide their live content, so a frame is
  mostly a copy; when the scroll ends the live pages come straight back,
  so every button works as before.
- Snapshots are retaken in the background, one per loop pass, once the
  screen has been still for 250 ms: the visible page when anything on it
  is redrawn (spotted through the display driver's rounder_cb, which LVGL
  calls for every invalidated area), every page after a re-render, a live
  tile refresh or a wake, and the neighbouring pages every 20 s for
  changes made off screen. A page without a current snapshot still
  slides live, exactly as before.

## 5.90 - 2026-10-28  (swipe diagnostic)

- 5.89 measured on hardware: page swipes ran at 4-21 fps, nowhere near
  the new 66 fps cap, and hesitated mid-swipe. The screen redraws only
  when loop() reaches lv_timer_handler(), so the cause is a slow job
  somewhere else in the pass.
- LVGL now reads millis() itself (LV_TICK_CUSTOM). It used to be handed
  the loop's elapsed time once per pass, so its clock stood still during a
  slow pass - an animation jumped after every one - and lvMonitor() timed
  every frame as 0 ms, which is why 5.89's frame-rate line read 0 ms.
- Loop timing probe: the main loop's jobs are wrapped in LOOP_TIMED(), and
  any pass taking 25 ms or more with the screen on logs "Loop: N ms pass,
  slowest \<job> M ms", at most four times a second.

## 5.89 - 2026-10-28

- A hand-set clock no longer jumps back at every WebConfig sync.
  applySettingsJson() ends in applyClockMode(), whose manual branch wrote
  manualClockEpoch - the moment the user set, not the time now - into the
  clock every time it ran, so each sync, and each change on the Clock
  settings page, rewound a manual clock. It now sets the clock only when
  the user has just given a time (LCD picker, WebConfig "Set") or when a
  boot has no running clock to keep.
- Smoother page swipes. LVGL's display refresh and touch read periods were
  its 30 ms defaults: at most 33 frames a second, and the finger sampled
  33 times a second. Now 15 ms and 10 ms (lv_conf.h). A still screen
  draws nothing either way.
- lvFlush() no longer copies every band into the PSRAM screenshot mirror,
  about 150 KB a frame during a swipe. ORUSB SCREENSHOT now turns the
  mirror on, redraws the whole screen into it, and turns it off.
- New serial line while the screen animates: "LVGL: N fps, render+flush
  avg X ms, max Y ms", once a second, only when at least five frames were
  drawn in it - so a swipe can be measured rather than judged by eye.

## 5.88 - 2026-10-28

- The battery estimate no longer reads "12750d 13h" after a reboot. A
  cold boot seeds the clock with a placeholder (1pm 1 January 2026, or
  the last hand-set time) until the dock or NTP supplies the real one,
  and every battery check accepted any date after late 2023 as real. So
  a discharge segment opened on the placeholder, the real time then
  jumped the clock ~300 days forward, and the model saw ~2% used over
  ~7,200 hours. The battery model, its history and the since-full counter
  now use the clock only once it is known to be real
  (wallClockTrusted): set by NTP, by the dock, or by the user setting the
  time; kept across deep sleep in RTC memory; never by the boot seed or
  by re-applying a stale hand-set time.
- A clock step of more than two minutes while the clock is real (a manual
  change, a large NTP correction) moves the open segment, the since-full
  start and the power-mode window by the same amount, since they were
  measured correctly on the old timeline. A step from a real clock to an
  untrusted one drops them instead.
- The learned average is reset once on the first 5.88 boot, because any
  reboot before it may have stored a placeholder-length segment.
- Test builds: the once-a-minute power-manager report in BLE-connected
  idle holds off light sleep until it has been sent. Without that the CPU
  slept again before the UART finished and the report never arrived.

## 5.87 - 2026-10-28  (battery test build)

- The remote can now sleep with a Chromecast connected. The Arduino
  framework's prebuilt libraries have CONFIG_PM_ENABLE and the Bluetooth
  controller's modem sleep both off, so a selected BLE activity kept the
  CPU running at 80 MHz (about 20-30 mA) for as long as the screen was
  dark: the 1-3 day battery life. platformio.ini now rebuilds the
  framework with power management, tickless idle and controller modem
  sleep (main crystal as the sleep clock - Rev 6 has no 32 kHz crystal).
  configureApplicationPowerMode() configures DFS + automatic light sleep
  once at boot and holds two locks (CPU max, no light sleep) whenever the
  remote is awake, so everything outside BLE-connected idle behaves
  exactly as before. Entering BLE-connected idle releases them: the CPU
  light-sleeps between connection events and loop()'s 100 ms polls while
  the HID link stays up - no disconnect, so no Chromecast pause and no
  3 second cold-boot wake.
- FIXED: the idle Bluetooth connection profile was never requested on
  this build. serviceBluetoothConnectionProfile() required
  blePeerAddressValid, which only the Bluedroid onConnect sets; this build
  is NimBLE, so every queued request was dropped. The link therefore
  stayed on the voice profile it asks for at link setup (7.5-15 ms,
  latency 0) for its whole life - 66-133 radio events a second, screen on
  or off. The gate now checks the NimBLE connection handle, the profile
  actually requested is tracked, and the responsive profile is requested
  once link setup has settled. Voice still gets its fast interval for the
  duration of a stream.

## 5.86 - 2026-10-28

- Reads IRDB index format 3 from Studio 2.87, which merges the Logitech
  Harmony archive into OpenRemote.irdb: 271,761 devices where there were
  14,551, in a 129 MB file. Format 3's search lines are tab-separated and
  sorted by brand, with a brand directory beside them, so a query that
  names a brand ("sony kdl") reads only that brand's ~1 MB instead of the
  whole 15 MB index. A query naming no brand reads until it has 25
  matches, which for "tv" is the first few hundred lines; only a query
  matching almost nothing reads it all (about 7 s). Matching runs on the
  read buffer in place rather than building a String per line.
- A search stops reading when WebConfig drops it for the next keystroke.
- /api/irdb/detail sends a format 3 record compressed, exactly as stored,
  and goes straight to it when given the o and l its search result
  carried. WebConfig 3.45 inflates it. Format 2 databases still work as
  before.
- Search match counts are 32-bit; Sony alone has 19,560 devices.

## 5.85 - 2026-10-28

- The Battery widget's "Until empty" estimate no longer learns time spent
  on the charger. Rev 6 cannot see USB power, so after the TP4056 finished
  a charge the slow drain on the cable looked like an unplug, and the
  charger's top-up at about 4.05 V looked like a plug-in: hours on the
  charger were saved as very light use and the estimate read days too
  long. A discharge segment that starts above 3.97 V is now provisional.
  Charging again before the battery falls below 3.97 V throws it away;
  falling below 3.97 V (which the charger never lets happen) confirms it
  and it then counts in full from where it started. A provisional segment
  is left out of the live estimate.
- The learned discharge average is reset once on the first 5.85 boot,
  because what earlier firmware learned includes that charger time.

## 5.84 - 2026-09-28

- Added the 26 keyboard letters to the Chromecast device as assignable
  commands, "Keyboard a" to "Keyboard z" (HID usages 0x04-0x1D on the
  existing keyboard report, no modifier, so Android types the lowercase
  letter). They can be put on a tile or bound to a physical button.
- A preset now says whether it also belongs on the Chromecast page.
  Every preset before this one did, and still does; the letters do not,
  because ensureBluetoothRuntimeDevice() adds a page button for any
  preset the page is missing and would otherwise have dropped 26 new
  tiles onto an existing remote at its next boot.

## 5.83 - 2026-09-20

- A duration on a widget keeps its minutes: "15h 22m" rather than a bare
  "15h" while the Battery page showed 15h 22m at the same moment, which
  read as the widget disagreeing rather than abbreviating. Past a day it
  stays two units, "12d 15h", and under an hour "22 min". This is the
  format WebConfig's preview (compactLiveDuration) already produced, so
  the device now matches it instead of the other way round. Affects the
  estimate and time-since-full statistics on both the Battery widget and
  a custom widget's battery element.

## 5.82 - 2026-09-20

- Fixes the title left behind by 5.80. Swiping between already-rendered
  tiles re-binds the page without re-rendering it, which was fine while
  every tile carried its own title bar, but 5.80 made the bar shared: the
  name then stayed on whatever page last rendered, so starting an
  activity and swiping back to the home screen still read "Chromecast".
  Each slot now remembers the title it rendered, and a swipe applies the
  newly visible slot's own name.
- A changed title slides instead of fading: the old name leaves the way
  the pages are travelling and the new one slides in behind it, from the
  side the page came from, the way the dots move.

## 5.81 - 2026-09-20

- A battery element showing a chosen statistic no longer runs outside its
  cell. The two-column and expanded-row cases built the value with a
  plain makeLabel(), which auto-sizes with no width, so a 20pt
  "Collecting data" ran clear across the tile; they now use the same
  smaller, cell-width label the slim cases already did. Every statistic
  value also scrolls when it is longer than its cell instead of being cut
  short with dots, the way the media title does.
- The estimate statistic is compacted for a widget: "2d 5h" rather than
  the Battery page's "2 days 5 hours", and "--" rather than "Collecting
  data" before there is an estimate, matching every other statistic's
  not-known-yet value. Its caption reads "Until empty", which is both
  shorter and what WebConfig's own preview has always called it.

## 5.80 - 2026-09-20

- The title bar (the page title and the clock/battery pill) is now one
  object shared by every page instead of living inside each page's own
  tile, so it no longer drags with a finger-swipe between Activities and
  device pages - it was always meant to sit still, the way the page dots
  already do. A changed title (Activities to a device's name, say) fades
  out and back in over 260ms rather than jumping; the pill's own contents
  never rebuild between pages, so its dock-link outline colour survives
  untouched too.
- The page dots sit 3px closer to the bottom edge than before.

## 5.79 - 2026-09-17

- Weather and Battery widgets now stack their icon above the value rather
  than beside it. The large weather tile reads as one centred column -
  icon, temperature, condition - as does a weather row in an expanded
  custom widget, and the temperature and its unit travel as one measured,
  centred group, so one, two, negative and "--" readings all stay centred
  beneath the icon. A slim weather element keeps its side-by-side layout,
  icon left and reading right.
- The large Battery tile centres its glyph above the percentage, and an
  expanded custom widget's battery row matches the library's expanded face.
  A slim Battery widget still shows the percentage large and to the right
  of the glyph; any other chosen Battery Information statistic is shown
  smaller and centred beneath the glyph.
- WebConfig 3.43 refreshes the Widgets-tab previews after live remote status
  arrives, fixing Weather, Battery, Time and Date remaining blank after the
  sidebar had connected. Media preview data remains intentionally sampled.
  Its widget previews now match the column layouts above, and a slim
  battery preview shows any statistic other than the percentage beneath the
  glyph in smaller text.

## 5.78 - 2026-09-17

- A slim Battery widget now centres one selected Battery Information
  statistic beneath its battery glyph. It uses the existing Battery widget
  statistic selection (or a custom widget's override), so the value remains
  live and the already-backed-up widget setting needs no schema change.
- Expanded Weather now centres the temperature and unit as one measured
  group, keeping the reading aligned beneath the centred weather icon for
  one-digit, two-digit, negative and unavailable values.
- WebConfig 3.42 refreshes the Widgets-tab previews after live remote status
  arrives, fixing Weather, Battery, Time and Date remaining blank after the
  sidebar had connected. Media preview data remains intentionally sampled.

## 5.77 - 2026-09-17

- Settings > Clock gains a persistent 24-hour clock switch. It changes the
  top status pill, clock and custom widgets, backup timestamps, and the
  manual-time picker (00-23 with no AM/PM wheel). WebConfig reports and
  controls the same setting, including its live Screen designer preview.
- Audited the recent Button backlight, Face-down sleep, IR repeat,
  Chromecast repeat and RF repeat settings: each is saved to NVS, mirrored
  into runtime.json, and therefore carried by both LCD and WebConfig backup
  and restore paths alongside the new clock-format preference.

## 5.76 - 2026-09-17

- Settings > Buttons now has independent repeat switches for IR,
  Chromecast and RF. IR and RF switch between repeat and one transmission;
  Chromecast switches between repeated taps and one Bluetooth key-down
  held until the physical button is released. Shared timing applies to
  every transport whose repeat switch is on.

## 5.75 - 2026-09-17

- Settings > Buttons gains a persistent Button backlight slider from
  0-100%. Zero fully disables the keypad LEDs; other values use a smooth
  perceptual PWM curve and apply immediately while the screen is awake.
- Settings > Display gains a persistent Face-down sleep switch. It is on
  by default to preserve the existing behaviour and can now disable the
  automatic sleep that occurs after the LCD is held face down.
- ORUSB SCREENSHOTDELAY waits for the twelve-second Studio overlay to
  clear before capturing, so hardware QA can photograph the live
  Activities widgets rather than the USB-connected notice.

## 5.74 - 2026-09-17

- Weather received through a paired dock is now retained on the remote in
  NVS and restored after deep sleep or reboot. The last valid forecast
  remains visible until a newer valid reply replaces it; an empty dock
  reply schedules another request instead of leaving the widget waiting
  indefinitely.
- The live status API now reports the remote's local clock, weather and
  complete battery values so WebConfig's Screen designer can render real
  device data rather than invented preview figures.

## 5.73 - 2026-09-16

- Adds a confirmed "Reset Battery Learning" action at the bottom of
  Settings > Battery. It clears only the persistent segmented discharge
  average used by "Estimated until empty", then starts learning a clean
  segment immediately if the remote is unplugged. Battery level, voltage,
  recent-history rows and the separate time-since-full counter are kept.
- The Battery information page now shows that model directly as "Learned
  average" in percentage discharged per hour, or "Collecting data" before
  a usable segment exists.

## 5.72 - 2026-09-16

- Replaces the noisy one-hour time-remaining calculation with one
  persistent discharge-history model. Every unplugged segment contributes
  its percentage drop and elapsed time; charging time and percentage gains
  are excluded, so a partial charge pauses the model and the next unplug
  resumes from all the useful history collected before it.
- Completed totals and the active segment's start time/level live in NVS.
  A reboot while discharging therefore continues the same segment, and a
  reboot while charging cannot accidentally count charging time as battery
  life. The estimate becomes steadier as genuine discharge data accumulates
  across partial and full recharges.
- "Estimated until empty" is now exclusively the current percentage divided
  by that long-term segmented discharge rate. There is no one-hour fallback
  and no charging-time estimate.

## 5.71 - 2026-09-16

- Settings > Battery gains "Time since last full charge". It starts when a
  remote that reached 100% is unplugged and counts up live from there. A
  later partial recharge resets it to zero and leaves it there until the
  next 100% unplug, so a 51%-to-88% charge never masquerades as a complete
  discharge cycle.
- "Estimated until empty" now prefers a rate measured over that same
  since-full-charge window instead of the rolling one-hour window, once
  it has run for at least 30 minutes and the battery has measurably
  dropped - a battery drains close to linearly, and a much longer
  baseline is far steadier than one hour on this fuel gauge. The one-hour
  calculation remains exactly as it was, and is still what shows before
  30 minutes have passed, while charging (a charge's speed has nothing to
  do with how long ago the last unplug was), or with no full-charge
  baseline yet. A partial recharge invalidates that long baseline.
- The Battery widget, and each custom widget's battery element, can show a
  single statistic from the Battery information page - level, voltage,
  rate, last-hour or last-24-hour change, time since full charge, or the
  estimate - in place of the normal multi-value face.

## 5.70 - 2026-09-16

- Auto hiding for media-only widgets (the Media widget, or a custom widget
  whose only element is media), set per placement with autoHide on the
  page item. While nothing is playing the widget takes no rows and
  everything below it moves up by its one or two rows. When media data
  arrives it grows from its top edge to full height over 420ms while
  everything below slides back down, and the reverse when playback stops.
  The page is recorded as built with everything shown, and each move is an
  offset from that, so nothing drifts; scroll travel is re-measured once a
  move finishes. Device, activity and Activities pages all support it.

## 5.69 - 2026-09-16

- A custom widget's media element can follow playback. With media beside
  other elements, two options come from WebConfig (mediaWhenPlaying and
  mediaTakeover on the custom widget): show the media only while
  something is playing, so the other elements share the widget until
  then; and let the media take over the whole widget while it plays, with
  artwork on a large tile. Every change animates over 380ms with an
  ease-in-out: cells glide to their new shares, and a takeover pushes the
  shared cells out to the left as the full media face slides in from the
  right, reversing when playback stops. Only position and size move -
  nothing fades - so no translucent layer has to be blended. The expanded
  view follows the same rules with its rows.
- A page can hold 24 live widget elements, up from 18, to allow for the
  takeover face.
- A custom widget's time element can put the date first (dateFirst): left
  of the time on a slim widget, above it on a large tile and in the
  expanded view.

## 5.68 - 2026-09-16

- With a dock paired, weather and time come from the dock instead of this
  remote's Wi-Fi. The remote asks over ESP-NOW (ORDQ) only when something
  is needed - a weather widget coming on screen, again two minutes into a
  new schedule slot while one stays on screen, or a clock sync falling due
  at boot or 3am - and the dock answers at once (ORDU) with the time and
  its newest cached reading. The weather is kept only on the dock; the
  remote no longer restores or saves a forecast of its own while a dock is
  paired. Each request carries the weather location, interval and time
  zone, and a dock that reports no Wi-Fi details is sent them.
- A clock sync the dock has not answered stays owed and is asked again
  after a minute (three times), then every five minutes (three times),
  then every half hour, so a dock that was away at boot still sets the
  clock soon after it returns.
- A dock that does not answer is asked again a minute later. Only after a
  whole day without an answer (counted in NVS across sleeps) does a due
  job use this remote's Wi-Fi, once, before the dock is tried again. A
  time sync while this remote's Wi-Fi is already connected still uses NTP,
  since it costs nothing.

## 5.67 - 2026-09-16

- Dock LED brightness. The dock's status LED brightness (5-100%) is set in
  WebConfig, saved on the remote (NVS and runtime.json, so backups and
  restores carry it), reported in /api/status and sent to the dock with
  the RF and LED switches over ESP-NOW. It rides in the dock settings
  packet's spare byte, so the packet stays eight bytes: a dock older than
  1.83 ignores it, and a 1.83 dock reading 0 from an older remote lights
  the LED fully.

## 5.66 - 2026-09-16

- Custom widgets. A widget built in WebConfig shows up to three elements -
  time and date, weather, battery and media - under a name of its own, on
  a Widget Wallpaper like the library widgets. One element on a large
  tile draws the same face as its library widget; two or three share the
  tile in columns, each dropping detail to fit. Tapping one expands it
  with its elements in rows down the screen. They are read from
  customWidgets in runtime.json, and backups and restores carry them as
  "custom" rows among the widget settings.
- Any widget can be slim: three columns and one row, the height of a
  button, instead of three columns and two rows. A slim widget keeps the
  headline value of each element, shows the middle band of its
  wallpaper, and never shows media artwork.
- A page can hold six widgets, up from three.
- ORUSB WIDGETOPEN \<n> expands the n-th widget on the current page, as a
  tap would, for screenshots.

## 5.65 - 2026-09-15

- Device pages with no theme of their own get a background in the selected
  menu style instead of plain black: near-black fading into storm blue for
  OpenRemote, near-black fading into a soft grey for OMOTE. The dark tone
  holds through the upper part of the screen before the colour gathers
  towards the bottom. The page is still a screen full of buttons, a device
  with its own theme keeps that theme, and every other page starts from
  plain black as before.
- Settings > About has the Soft reboot and Hard reboot buttons at the
  bottom, the same two as Settings > Debug, which keeps them.
- The menu style option moved from Settings > Debug to the bottom of
  Settings > Display, in both styles. Its label is now just "Menu", giving
  the dropdown more room; the explanation above it is unchanged.
- ORUSB DEVICE \<index> opens a device page, and ORUSB SETTINGS \<page>-bottom
  scrolls any settings page to its end, for screenshots.

## 5.64 - 2026-09-15

- The Devices picker (tap a page title) follows the menu style. It was a
  cyan-bordered panel of flat grey rectangles in small text, the same in
  both styles. It is now a card over a dimmed backdrop - tap the backdrop
  to close it - with a "Devices" heading, a device count, and one 36px pill
  button per device in 14pt text with a chevron. OpenRemote style: navy
  card with the hairline border and navy pills; OMOTE: 0x303030 card and
  0x505050 pills. The device you are on is filled with the style's accent
  blue. The list scrolls when there are more devices than fit, the card
  stops above the page dots, and the dots hide while it is open.
- New ORUSB DEVICEPICKER goes to Activities and opens the picker, for
  screenshots.

## 5.63 - 2026-09-15

- The page dots stay still while pages swipe. Every page used to carry its
  own dots, so they slid away with it; there is now one dots bar on the UI
  root, above the page strip and below the charging and backup overlays,
  shared by every page. The white dot follows the strip's scroll position
  on each scroll event, so it glides from one dot to the next as the page
  moves and settles on the new page. The bar is the small dark pill in both
  menu styles, and it is hidden on settings sub-pages, as before, and
  while the brightness panel is open.
- The OMOTE Settings home uses the full screen height too, like the
  OpenRemote style: the list runs to the bottom edge with the dots
  floating over it on their pill.

## 5.62 - 2026-09-15

- The OpenRemote style's Settings home shows the page dots again, like
  OMOTE: on the home level only, with every settings sub-page still using
  the whole screen. Instead of the list stopping short to make room, the
  dots float over the full-height list on a small dark pill that keeps
  them readable against the cards. OMOTE and the other pages keep their
  dots exactly as before.

## 5.61 - 2026-09-15

- The OMOTE Settings home has a battery card above Wi-Fi, matching the one
  in the OpenRemote style: percentage, a CHARGING / ON BATTERY chip and a
  level bar, in OMOTE's grey and 0x2196F3 blue (red and amber still mark a
  low battery). Tapping it opens Settings > Battery.
- Settings > About no longer repeats the battery figures - the battery
  card and Settings > Battery have them - and only the Battery page
  refreshes them each second.
- OpenRemote is the menu style for a remote set up for the first time.
  Since 5.59 it is value 0, the firmware default when NVS and runtime.json
  hold no style, and no SD template, Studio setup file or WebConfig page
  sets one. Restore Factory Settings still keeps the style already chosen.

## 5.60 - 2026-09-15

- New ORUSB CHARGEDEMO shows the charging overlay as if a charger had just
  been connected - animation, seven-second timeout and tap to close - so it
  can be screenshotted. A real plug-in cannot be captured, because opening
  the USB port for the screenshot resets the remote.

## 5.59 - 2026-09-15

- The old OpenRemote settings menu style is gone, and the Stormy style
  takes its name: there are now two styles, OpenRemote (menuStyle 0, the
  storm-blue Stormy look) and OMOTE (1). Every settings page renders
  through the card layouts both styles share, so the flat OpenRemote-only
  page code after each OMOTE branch was deleted. OpenRemote stays value 0,
  so existing runtime.json files and backups keep their style, and a
  value of 2 saved while Stormy was being previewed loads as OpenRemote.
  The Menu Style dropdowns list OpenRemote and OMOTE; ORUSB MENUSTYLE takes
  0 or 1 and still accepts 2 as OpenRemote.
- Settings > Buttons: the Test Button subtitle reads "No commands are sent"
  instead of "No commands are transmitted", which was cut to "No commands
  are..." beside the switch. Same wording in every menu style.

## 5.58 - 2026-09-15

- Stormy sliders are easier to grab. The knob is one plain white circle
  26px across, up from a 20px knob ringed in blue, and every Stormy slider
  has a 12px extended touch area, so a press just above, below or beside
  the track still takes hold of it. On the Display page the track sits 2px
  lower so the larger knob clears its label.

## 5.57 - 2026-09-15

- Settings > Battery and Settings > About have a back button again in the
  OMOTE and Stormy styles. Their card layouts started at y=4 and y=34, on
  top of the back button's (8,6)-(50,36) footprint, so the card hid it -
  Battery's completely. Both now start below it.
- Stormy row subtitles stay on one line and end in an ellipsis. LVGL only
  truncates a label whose height is fixed, so long ones ("+0.00% in last
  24 hours", "OMOTE Rev 5 / ESP32-S3") wrapped onto a second line and ran
  through the divider below. Rows with neither a switch nor a value on the
  right now give the subtitle the full width.

## 5.56 - 2026-09-15

- Stormy applies to every settings page, not just Settings home and
  Display. Stormy now renders through the OMOTE layouts - every settings
  page already has one - and each OMOTE helper hands off to its Stormy
  counterpart in style 2: cards, dividers, rows (label pointers still
  returned for live updates), dropdown rows, switches, sliders, dropdowns,
  rollers, panels and buttons, and the Wi-Fi password / dock rename
  keyboard keys. OMOTE's accent blue maps to the Stormy blue and its greys
  to navy; any other colour, such as a warning red, keeps its meaning.
  Settings home and Display keep their own Stormy layouts, and the storm
  gradient is applied after any settings page renders.
- No page dots on the Stormy settings home. They are hidden there as they
  already are on every settings sub-page, and the home list runs to the
  bottom of the screen instead of stopping short of them.
- ORUSB SETTINGS accepts any settings page by name (bluetooth, clock,
  buttons, dock, battery, backup, about, debug, wifi) for screenshots.

## 5.55 - 2026-09-15

- The menu style you choose survives a reboot. Settings > Debug's Menu
  Style dropdown, and ORUSB MENUSTYLE, saved it to NVS only, but
  applySettingsJson() reads settings{} from runtime.json at every boot and
  writes it back over NVS - so the style reverted to whatever the SD copy
  held (found when Stormy came back up as OMOTE after a reset). Both now
  call saveSettings() and scheduleRuntimeSettingsSave().

## 5.54 - 2026-09-15

- Stormy Display page: the LCD dropdown is 164px wide, up from 150, so
  "BuyDisplay-ILI9341" no longer runs into the chevron inside the pill's
  wider padding.
- ORUSB SETTINGS display-bottom scrolls to the Panel card with every
  control closed, so the switch there can be captured; display-panel still
  opens the Wake dropdown.

## 5.53 - 2026-09-15

- New settings menu style, "Stormy" (Menu Style value 2, beside OpenRemote
  and OMOTE). Settings pages only; Activities and device pages are the same
  in every style. A storm-blue gradient behind the page, solid navy cards
  with a hairline blue border and 14px radius, section headings, one
  electric blue for everything active, and no row icons.
- Settings home: a battery summary card (percentage, CHARGING / ON BATTERY
  chip, level bar) that opens the Battery page, then Connections (Wi-Fi,
  Bluetooth, Wi-Fi Config, Dock), Preferences (Display, Clock, Buttons)
  and System (Debug when enabled, Backup / Restore, About) cards. Rows
  show a title, a short status under it or a value on the right, and a
  blue chevron or a switch.
- Display page: Screen, Sleep & wake and Panel cards. Stormy sliders are an
  8px track with a blue gradient fill and a white knob ringed in blue;
  switches keep their knob inside a blue gradient track; dropdowns are navy
  pills with a blue hairline and chevron, and their open list is navy with
  the selection in solid blue. The back button is a matching pill.
- Settings pages without a Stormy renderer yet use the OpenRemote layouts,
  as any style other than OMOTE already did. configureContent() now clears
  the gradient so no other page inherits it.
- New ORUSB MENUSTYLE \<0-2> and ORUSB SETTINGS home|display|display-panel
  for screenshots; display-panel scrolls to the Panel card and opens the
  Wake dropdown.

## 5.52 - 2026-09-15

- The backup and restore overlay is a rounded box instead of a full-screen
  sheet, in the brightness panel's style: black at 100 of 255 fades the
  whole screen, title bar included, and the box (230 of 255, radius 22)
  fills the screen below the 42px title bar. The title is 20pt, the note
  14pt and the status line 16pt, up from 14/10/10pt. The progress bar is
  WebConfig's: a rounded 10px track in 9% white with a #39a0ff fill that
  never shrinks below a round dot. The Backup/Restore page's thin bar is
  unchanged in layout and takes the same blue.
- Screenshots now show exactly what is on the LCD, overlays included.
  lvFlush() keeps a PSRAM copy of every band it sends and ORUSB SCREENSHOT
  saves that; lv_snapshot_take() rendered one object tree and could not
  see lv_layer_top(), where the backup and charging overlays live.
- New ORUSB OVERLAYDEMO backup|restore \<percent>|off shows that overlay at a
  chosen percentage without running a job, for screenshots. It takes
  itself down after 20 seconds and never touches a real job's overlay.

## 5.51 - 2026-09-15

- The brightness panel's readout tile is back to its original 190 of 255
  (about 75%) opacity, down from 5.47's 230. The white wash behind it
  now does the work of separating it from busy page artwork.

## 5.50 - 2026-09-15

- The brightness panel's fade covers the whole screen again, title bar
  included, and is white at 100 of 255 (about 40%) instead of black, so
  it lightens the page behind the readout tile and slider rather than
  darkening it. It is still its own layer beneath the slider and still
  passes taps through, so tapping outside the slider closes the panel.

## 5.49 - 2026-09-15

- The brightness panel's fade no longer darkens the title bar. 5.48 faded
  the panel's full-screen tap-to-close layer, which dimmed the page title
  and the time and battery pill along with the page. The fade is now its
  own layer starting below the 42px title bar, beneath the slider panel,
  and it does not take taps, so tapping outside the slider still closes
  the panel.

## 5.48 - 2026-09-15

- Opening the brightness panel fades the page behind it about 40% darker
  (black at 100 of 255, eased in over 180 ms), so the readout tile and the
  slider stand off busy artwork. The page still shows through for judging
  the brightness. The fade is the panel's own full-screen tap-to-close
  layer, so it goes when the panel closes.

## 5.47 - 2026-09-15

- The brightness panel's readout tile is less see-through: background
  opacity 230 of 255 (about 90%), up from 190 (about 75%), so busy page
  artwork behind it no longer competes with the numbers.

## 5.46 - 2026-09-15

- The brightness panel's readout tile has the battery on the left and the
  brightness on the right, next to the slider that changes it.

## 5.45 - 2026-09-15

- ORUSB SCREENSHOT writes the image. 5.44 wrote an empty file and reported
  "bytes":0: LVGL 8.3's lv_snapshot_take() fills in the width and height
  but leaves data_size at zero, and the write loop trusted it. The size is
  now computed from the header with lv_img_buf_get_img_size(), and a
  zero-byte snapshot is refused rather than saved.

## 5.44 - 2026-09-15

- The brightness panel (tap the status pill) says what it is doing. A
  translucent readout tile in the middle of the screen shows a sun with the
  brightness percentage, which follows the slider as it moves, beside a
  rounded battery with its level filled in and the battery percentage. It
  covers only its contents, so the page behind stays visible for judging
  the brightness. The battery percentage in the status pill gains a thin
  green underline, green at any level, marking it as the battery number.
- New ORUSB BRIGHTNESSPANEL opens that panel, and ORUSB SCREENSHOT renders
  the active screen with lv_snapshot_take() to /tmp/screenshot.rgb565
  (little-endian RGB565, width and height in the reply), which ORUSB READ
  can now fetch. Together they let a screen be captured over USB.

## 5.43 - 2026-09-15

- Removed 5.41's charger diagnostic from Settings > Battery's Voltage row,
  and 5.40's USB-line check. Measured unplugged, the row read "chg high,
  usb high": the ESP32's TXD back-powers the CH340C through its RXD, so
  RXD0 stays high without USB and is not a usable VBUS signal. Charging
  detection is back to the 5.39 behaviour - a full battery can show as
  charging for a minute or so after unplugging, until the fuel gauge's
  rate turns negative - which is accepted as it is.

## 5.42 - 2026-09-15

- The charging overlay stays up for seven seconds instead of four. A tap
  still closes it at once.

## 5.41 - 2026-09-15

- The charging overlay no longer flashes its green charge black while it
  breathes. The breathing faded the fill's opacity, and every translucent
  frame of a rounded gradient had to be alpha-blended through the shell's
  corner clipping - frames that intermittently failed to draw at all. It
  now breathes by colour at full cover, the shell no longer clips its
  corners (the fill has its own radius), and the bolt fades in with text
  opacity, which draws directly instead of through an off-screen layer.
- Diagnostic for the status bar battery staying on "charging" after
  unplugging, which 5.40's USB-line check did not cure. Settings >
  Battery's Voltage row now shows the two raw signals live - "chg" is
  CRG_STAT (low means the TP4056 says it is charging) and "usb" is RXD0,
  the CH340C's TXD - and serial logs both on every CRG_STAT change and
  every committed charging-state change. With the cable out they say
  whether CRG_STAT leaks low or the bridge line is back-powered high.

## 5.40 - 2026-09-15

- The charging overlay's green charge keeps the same gap from the battery
  shell at the top as at the bottom. LVGL 8 measures a container's content
  area inside its border as well as its padding; the fill height subtracted
  the padding only, so a full battery was 10px too tall and ran into the
  shell. Its corners now follow the shell's radius too.
- The charging overlay stays up for four seconds instead of three.
- The status bar battery no longer keeps animating a charge after the cable
  is unplugged. CRG_STAT reads the same for "unplugged" and "charge
  complete", so a full battery was held at "charging" until the fuel gauge
  reported a falling rate, which can take minutes - and the saved power
  mode could restore it straight into "charging" at boot. The CH340C is
  powered only from USB, so its TXD on RXD0 now serves as a USB-power
  signal: a line that stays low means the cable is out and releases the
  charging state at once. Holding it on a full battery still needs the old
  fuel-gauge test as well.

## 5.39 - 2026-09-15

- Plugging in the charger shows a charging overlay for three seconds, on
  any page and even with the screen off: a large rounded battery whose
  green charge rises to the current level and breathes, a bolt, the
  battery percentage and "Charging". A tap anywhere closes it at once
  without pressing anything underneath. If the screen was off it goes back
  off afterwards; after a tap it stays on with a fresh sleep timer.
  Charging is now watched from the loop whether or not the status bar is
  drawn, and the charge pin wakes the remote from light sleep (armed only
  while not already charging). Deep sleep is unchanged: its wake inputs
  are still motion and the keypad only.
- The LCD no longer turns off the moment a backup or restore finishes. The
  sleep timer counted from the last touch before a minute or more of
  blocking work, so it had long expired when the job returned. It is now
  ignored while a backup, restore or the charging overlay is on screen
  (face-down sleep too) and starts when the job finishes - after the
  configuration reload that follows a restore.

## 5.38 - 2026-09-14

- Restoring a backup fills the LCD progress bar once, 0-100%, instead of
  four times. Each restoreEmbeddedFiles() call - icons, theme assets,
  widget wallpapers, device files - claimed the whole bar for itself. The
  restore is now one bar in three stages: reading the backup 0-30% (by
  bytes parsed, which used to show no progress at all), restoring files
  30-95% shared between the four arrays by their size and advancing within
  large files, then saving the configuration 95-100%.

## 5.37 - 2026-09-14

- A restore started from Studio shows the "Restoring backup" overlay with
  its progress bar and animated ring, the same as one started from
  WebConfig, labelled "Started from Studio". ORUSB RESTORE used to call
  restoreLcdFullBackup() inline, so the LCD showed nothing at all while
  the configuration was replaced. It now queues the job for the loop and
  answers {"ok":true,"started":true} at once.
- New ORUSB BACKUPSTATUS reports {running, phase, name, error} for the
  queued job, so Studio can report the result.

## 5.36 - 2026-09-14

- Studio's Load Backup works for a full backup. Every USB write outside the
  IR database was capped at 4MB, and a full backup with its themes,
  wallpapers and icons embedded is 7MB or more, so it was refused with
  "USB payload is empty or too large - 7455819 bytes offered, limit
  4194304". /backups now has its own 64MB ceiling.
- USB uploads survive an SD card glitch. The USB writer was the last path
  still calling file.write() unguarded; it now goes through
  writeUploadChunkToSd() like every HTTP upload, so a transient card error
  reopens the handle instead of failing the transfer.

## 5.35 - 2026-09-14

- Deleting a backup accepts .ir as well as .json. A single-device export is
  named "\<Device> (IR).ir", and /backups already accepted it on upload and
  applied it on restore, so a file could be put there and never removed
  except through the SD browser.

## 5.34 - 2026-09-14

- ORUSB WEBCONFIG ON now actually opens the page. 5.33 called
  openSettingsView(SETTINGS_WIFI_QR), which sets the sub-view but leaves
  currentPage where it was - and webConfigQrPageActive() requires the
  settings page to be the one on screen as well, so the command was
  accepted and nothing happened. It uses jumpToWebConfigQr(), the same
  helper the on-screen shortcut uses.

## 5.33 - 2026-09-14

- New ORUSB WEBCONFIG ON / OFF / URL. WebConfig could only be reached by
  pressing through the LCD menu, so anything needing the HTTP API - Studio,
  a test, a support session - needed someone standing at the remote, and
  every firmware flash dropped it again. URL reports the address and token
  so a caller does not have to read them off the screen. The work is
  deferred to loop() because openSettingsView() touches LVGL, which belongs
  to core 1.

## 5.32 - 2026-09-14

- Restores a single-device file written by WebConfig's "Backup Device"
  (category "device"). It is the same shape as the older learned-device
  export but covers any kind of device, not only a learned IR one, and
  Studio routes such a file into /backups - so without this the remote
  refused the last step of the round trip with "This backup category cannot
  be restored".

## 5.31 - 2026-09-14

- /api/status answers from cached values while a backup runs instead of
  touching the SD card. It did four SD.exists() calls, a directory walk and
  an open of the 120 MB IRDB on every request, and WebConfig polls it
  continuously for the battery pill - so it was the second user of the card
  that made the backup write short and start over. 5.30 guarded the other
  SD endpoints but missed this one, which is the busiest. It also reports
  backupBusy so WebConfig can tell.
- A backup or restore started on the LCD raises the same busy flag, so the
  SD endpoints stay off the card for those too. WebConfig can be open and
  polling whichever end started the job.

## 5.30 - 2026-09-14

- Endpoints that read the SD card answer 409 while a backup or restore is
  running. Nothing locks the card between the Arduino loop, which does the
  work, and the HTTP worker, so WebConfig's own polling - the backup list,
  the runtime config - was a second user of it and caused short writes. The
  size check then rejected the file and started over: "100%, back to 70%,
  again and again", sometimes losing all three attempts. Refusing those
  reads for the minute a backup takes beats rewriting megabytes two or
  three times.

## 5.29 - 2026-09-14

- A backup or restore started from the LCD's own Backup/Restore page now
  shows the same full-screen overlay, ring and all, that a WebConfig one
  does, and says which it was. This replaces 5.23's scroll-to-the-top
  workaround: the overlay covers the screen whatever is scrolled where, so
  the bar can no longer be below the fold.

## 5.28 - 2026-09-14

- The backup overlay gains an animated ring above the text, and the bar and
  labels move down to make room. The ring is stepped by hand from
  stepLcdBackupAnim() rather than being an lv_anim or a spinner: those
  advance inside lv_timer_handler(), and the Arduino loop is inside the
  backup for the whole minute-plus, so a real animation would never tick.

## 5.27 - 2026-09-13

- A backup or restore started from WebConfig draws its progress as a
  full-screen overlay over whatever page is up, replacing the bar 5.25 put
  under the QR code (which never appeared, and depended on being on that
  screen). Switching to the Backup/Restore page instead would have torn the
  session down: openSettingsView() treats leaving the QR page as the user
  being finished and calls requestWebServerStop() and
  scheduleNetworkShutdown().

## 5.26 - 2026-09-13

- The queued backup now announces itself through setLcdBackupStatus(), which
  is what un-hides the animated bar. Without it the whole backup ran with
  the bar hidden and stepLcdBackupAnim() returning early, so 5.25's bar on
  the QR page never appeared even though the percentages were being
  computed correctly.
- A WebConfig restore is queued for the Arduino loop as well, so it drives
  the same bar, returns immediately for polling, and stops racing the loop
  for the SD card. POST /api/backups/restore now answers 202 and the result
  is read from /api/backups/progress.

## 5.25 - 2026-09-13

- The Backup/Restore progress bar now appears under the QR code on the
  WebConfig screen. That is the screen actually on the remote while
  WebConfig is in use, and a backup or restore started from there runs on
  the Arduino loop (5.24), so it drives the same bar the LCD menu uses -
  it simply had nowhere to draw it and the remote sat on the QR code for
  the whole minute-plus.
- lcdBackupTrack/AnimBar/StatusLabel are cleared when the page is rebuilt.
  They point into the content area that lv_obj_clean() deletes and nothing
  reset them, so they dangled; harmless while only the backup screen read
  them, not now that a backup can run under any page.

## 5.24 - 2026-09-13

- A backup requested over HTTP is queued and run by the Arduino loop, and
  POST /api/backups/create returns straight away. It used to do the whole
  85-second job inside the request: the web server takes one connection at
  a time so nothing could ask how far along it was - WebConfig sat at 5%
  and looked hung - the progress helpers ignore any core but 1 so nothing
  was measured, and the writing raced the loop for the SD card. Running it
  where the LCD menu runs it fixes all three.
- New GET /api/backups/progress reports phase, percent, the finished name
  and any error, and answers in milliseconds while a backup is running.

## 5.23 - 2026-09-13

- Starting a backup or a restore from the LCD scrolls back to the top and
  repaints before the work begins. Both block the Arduino loop for a minute
  or more, so whatever is on screen when they start is what stays there -
  and the restore button is down in the list of backups, well past the
  progress bar, so the screen sat on the list and the whole thing looked
  like a freeze.

## 5.22 - 2026-09-22

- A backup's size is now read back from the card after the file is closed,
  instead of being taken from serializeJsonPretty()'s return value, and the
  file is flushed explicitly first. The serialiser reported 7376864 of
  7377434 bytes on every attempt - short by 570 and ending exactly on a
  512-byte sector boundary, which is a tail still in the write buffer
  rather than the SD contention 5.21 assumed.

## 5.21 - 2026-09-13

- A backup is verified against its measured size and rewritten if short.
  The old check was "if (!written)", so only an empty file counted as a
  failure - a short write reported success and left a backup that listed
  normally and could never be restored. One came out at exactly 204800
  bytes of a 7.5 MB document and failed on the way back in with
  "IncompleteInput at byte 204800 of 204800". Same cause as the 5.18
  restore failures: nothing locks the SD between the HTTP worker and the
  Arduino loop, and the yield that keeps the watchdog alive is the window
  the loop uses to touch the card.

## 5.20 - 2026-09-13

- Building a backup over /api/backups/create no longer reboots the remote.
  BackupProgressWriter::note() yields at the 32 KB checkpoint it already
  had for the progress bar. Serialising a multi-megabyte backup is one
  unbroken stretch of work, which is tolerable on the Arduino loop but
  starves the task watchdog on the HTTP worker - 5.19 added the route and
  the per-file yield in embedSdFilesAsBase64(), but the serialise step is
  the long one and still aborted the firmware at about 60 seconds.

## 5.19 - 2026-09-13

- New POST /api/backups/create, so WebConfig can ask the remote to write a
  full backup rather than building its own in the browser.
  createLcdFullBackup() already existed but only the LCD menu could reach
  it, so the two sides produced different files - and the browser's version
  embedded whatever an asset fetch returned, which for a missing wallpaper
  was the WebConfig page itself at HTTP 200: 1.9 MB of HTML stored as a
  .rgb565, three of them, taking one backup to 14.9 MB against 6.8 MB for
  the same configuration and past what the remote can parse back in.
- embedSdFilesAsBase64() yields once per file, since it now runs on the HTTP
  worker as well as the Arduino loop.

## 5.18 - 2026-09-13

- A short write while restoring an embedded asset is retried with a fresh
  file handle, up to three times. Nothing locks the SD card between the HTTP
  worker and the Arduino loop, so every yield in the write loop lets the
  loop read the files being written - which is why the failures always
  landed on /themes/\*.rgb565, the ones the LCD renders, and why a restore
  from the LCD menu never failed: that path runs on the loop itself, so
  there is no second user of the card. Restarted rather than resumed
  because FatFs latches the error on the file object and only f_open clears
  it.

## 5.17 - 2026-09-13

- Fixes the restore failing on a theme file every time in 5.16. The base64
  scratch buffer was a 3 KB local array, so it sat on the stack of the HTTP
  worker - already deep inside the web server and ArduinoJson - and
  overflowed it. The short write that followed came from a File object in
  corrupted stack memory and was reported as "Could not restore \<path>",
  which looked like an SD fault. It is one heap allocation for the whole
  call now. Yields also went from every 3 KB to every 24 KB: nothing locks
  the SD card between the HTTP worker and the Arduino loop, so each yield
  is a window for both to use it at once, and they are now as sparse as the
  watchdog allows.

## 5.16 - 2026-09-13

- Restoring a backup no longer allocates each embedded asset whole.
  restoreEmbeddedFiles() ps_malloc()'d the entire decoded file - nearly
  2 MB of contiguous PSRAM for one expanded wallpaper - which works on a
  clean heap and fails on a fragmented one. That is why a backup restored
  from the LCD menu but not from WebConfig, and why the same file restored
  twice in a row returned "ok" and then "Out of memory restoring backed-up
  icons/themes". It now decodes and writes 4 KB of base64 at a time, so the
  working set is 3 KB whatever the asset's size.

## 5.15 - 2026-09-13

- Restoring a full backup no longer trips the task watchdog.
  restoreEmbeddedFiles() decoded and wrote every embedded asset back to
  back with no yield - 65 files and several megabytes for a full backup,
  one of them nearly 2 MB decoded - so the idle task on whichever core ran
  it never got a turn and the watchdog aborted mid-restore and rebooted.
  Captured on hardware: "Task watchdog got triggered ... IDLE0 (CPU 0) ...
  Aborting", reset reason "task watchdog". It was never memory; the parse
  ahead of it already yields every 16 KB. Assets are now written in 32 KB
  chunks with a yield between, plus one per file.

## 5.14 - 2026-09-13

- A restored credentials block no longer applies empty strings. "" is a
  valid const char \*, so the old pointer-only test wrote it over a working
  login. runtime.json holds an empty credentials block after a factory
  reset, and WebConfig re-uploads that block unchanged on every sync, so
  Homebridge, MQTT and Home Assistant credentials were wiped moments after
  being saved - which read as "WebConfig is not saving my username and
  password" when saving had in fact worked every time.

## 5.13 - 2026-09-13

- Fixes the Homebridge names that showed as boxes on the LCD. The devices[]
  loop folded names to ASCII, but the devicePages[] loop that runs after it
  overrode the name with a raw strlcpy, putting the U+00A0 straight back
  into the field the renderer draws from. 5.10 and 5.11 both missed this
  because they looked at where names are imported, not at what overwrites
  them afterwards. The 5.12 boot report named the field and its bytes and
  settled it. Every other writer of a name the LCD draws - IR-file devices,
  and paired ESP-NOW devices on both the load and the add path - now folds
  as well, since each was a raw copy with the same exposure.
- The 5.12 non-ASCII boot report is kept. It is silent when names are clean
  and costs one pass over eight short strings, and it is the only thing that
  distinguishes "the fold is wrong" from "something overwrites it after".

## 5.12 - 2026-09-13

- Reports any device name the runtime model holds that is not pure ASCII,
  with its bytes. The LCD fonts carry ASCII only, so a byte above 0x7F is a
  missing-glyph box on screen; copyDisplayTextAscii() is supposed to make
  that impossible and, tested in isolation against the exact bytes from this
  remote, does - yet boxes survived 5.10 and 5.11. This says what is in the
  struct the renderer actually draws from, so the next screenshot can be
  checked against it rather than reasoned about.

## 5.11 - 2026-09-13

- Homebridge accessory names are folded into ASCII as they are discovered,
  not only where they are drawn. A Homebridge name routinely holds a
  non-breaking space between words - "Office\<U+00A0>Ceiling\<U+00A0>Fan" -
  and the LCD fonts carry ASCII only, so each one drew a missing-glyph box.
  copyDisplayTextAscii() has folded names entering the runtime model since
  4.76, which fixed the screen, but the raw U+00A0 still went into
  runtime.json and into every backup, leaving every later consumer to fold
  it again. Cleaned at the point it enters the system instead, so what is
  stored is what is shown.

## 5.10 - 2026-09-13

- Backups now carry Wi-Fi and service credentials. Wi-Fi networks and
  passwords, Homebridge address/username/password, MQTT host/user/password/
  client id/port and the Home Assistant URL and token live only in NVS, and
  NVS was in no backup at all - so a factory reset and restore brought back
  every device, activity and theme and left the remote unable to reach the
  Homebridge that half of them talk to. "My Homebridge devices no longer
  work" was not lost devices, it was lost credentials.
- Written into settings.credentials, so both backup paths carry them with
  no special handling - the same approach as espNowDevices and
  irDeviceNames. A restore applies each field only if the backup actually
  carries it, and the block only if it exists, so an older backup leaves a
  working login alone rather than blanking it.
- They are stored in clear, beside everything else in runtime.json. That
  file already sits unencrypted on a removable card, so it does not change
  who can read a card they are holding - but it does put the passwords into
  any backup copied to a computer, and into what WebConfig receives.

## 5.09 - 2026-09-13

- A dock that answers is reported as in range. "In range" is decided from
  lastSeenMs, which was set only when a dock returned an info packet in
  reply to a ping - so a dock sitting there working read as "not in range"
  while pressing its pill flashed its LED, which only works because the
  frame was acknowledged. Sending it a command had the same non-effect. An
  ESP-NOW unicast is acknowledged by the receiving MAC, so any successful
  send now counts as proof of presence, including one that succeeded through
  the channel-recovery path.

## 5.08 - 2026-09-13

- A renamed .ir-file device keeps its name through a backup and restore.
  Devices imported from Studio or the IR database exist only as
  /devices/\<name>_\<hash>.ir and were always named from that filename;
  buildRuntimePayload() strips fileBacked devices from runtime.json by
  design, so renaming one in WebConfig changed nothing on the remote and the
  new name lived in one browser tab. It looked like it had stuck until a
  restore rebuilt the model from the files and every device came back with
  its original filename - "Fetch TV" returning as "etch Fetch TV Box AUS".
- The name is stored as a small path-keyed map in settings.irDeviceNames and
  applied when the model is built. Being in settings means the post-sync
  rewrite protects it from the same drop that used to lose espNowDevices,
  and it travels inside runtimeConfig in an LCD backup and inside
  currentRemoteSettings() in a WebConfig one - so both backup and both
  restore paths carry it identically, with neither needing to know the key
  exists.
- New POST /api/devices/file/name. Keyed by path, and the file itself is
  never renamed: the device id comes from stableIrFileId() over that path,
  so renaming the file would silently detach every activity that refers to
  the device.
- The backup's own device summary uses the custom name too, so a backup can
  no longer list a device under a name the remote is not showing.

## 5.07 - 2026-09-13

- An LCD backup records its widget count. It has always embedded the widget
  wallpapers and never counted them, so it listed "0 widgets" beside a
  WebConfig backup of the same card reporting 3. The files were in there
  either way; only the tally was missing.

## 5.06 - 2026-09-13

- The backup list shows its counts again. 5.02 stopped reading whole backup
  files to list them, which fixed a large backup vanishing from the list -
  but the counts the restore list displays live in a nested "counts" object
  that only the full parse read, so every backup started reporting
  "0 devices, 0 activities, 0 macros, 0 icons, 0 themes". Recovered from the
  head with backupHeadNumber(): the block sits at byte 155 of a real backup
  and ends before 300, comfortably inside the head already being read, so
  nothing extra is fetched. The search is anchored to "counts" because
  "devices" appears again further down in data and deviceFiles.
- Widget counts are reported too, which the old path never did.

## 5.05 - 2026-09-13

- The SD browser now refuses outright to delete, move or rename the four
  paths that leave the remote unable to recover by itself: /config,
  /config/runtime.json, /www and /www/index.html. Enforced in the firmware,
  not in the page - a warning relies on being read, and on WebConfig being
  the only thing that ever calls these endpoints, and neither holds. The
  listing marks them so the page can say why before anyone clicks rather
  than after.
- Everything else stays deletable, including the IR database and the
  backups: those cost a re-copy, not a dead remote, and being able to clear
  them is most of the point of a file browser. Copying a protected path is
  allowed - the original stays put - and so is replacing one by uploading
  over it, which is how a WebConfig update works.

## 5.04 - 2026-09-13

- GET /api/sd/size returns the recursive size of a folder - bytes, files and
  subfolders - in one request. The browser could add up what /api/sd/browse
  gives it, but only one level at a time, so finding the size of /backups
  would mean a request per subfolder. Here it is a single directory
  traversal that reads no file contents at all. Behind a button in WebConfig
  rather than shown for every row, because on a folder like /irdb it is
  still a walk and most of the time nobody is asking.

## 5.03 - 2026-09-13

- A backup no longer writes everything twice. Every one used to copy
  /config, /devices, /activities, /macros, both theme folders, the widget
  wallpapers and the custom icons into a sibling _assets folder AND embed
  the same files again as base64 inside the JSON - so a 6.8MB backup
  actually cost 13.8MB of card and took twice as long. A backup is now one
  self-contained JSON, which is what WebConfig has always produced.
- The copy only served restoring onto the same card, and
  restoreLcdFullBackup() already prefers it when present and falls back to
  the embedded data otherwise. Checked before removing it: the copy
  preserved exactly one thing the embed does not, /config/version.json, a
  hundred bytes the SD bootstrap writes at startup anyway. /activities and
  /macros are empty and runtime.json travels as runtimeConfig.
- Existing backups with an _assets folder still restore through it -
  restoreNativeBackupAssets() is untouched and verifies the folder is
  really there - and deleting a backup still removes its folder.

## 5.02 - 2026-09-13

- A backup larger than a few megabytes no longer vanishes from the list.
  Listing read every file into PSRAM in full and parsed it, to recover two
  short strings from the first two hundred bytes - so a file too big to
  allocate was silently dropped. With widget wallpapers embedded as base64
  a full backup is now ~6.8MB against ~3.6MB before, which crossed that
  line: a freshly created backup reported success and never appeared, while
  two smaller ones listed fine. The file had always been written correctly;
  the listing could not read it back. Both the LCD list and
  /api/backups now scan a fixed head instead, and only fall back to a full
  parse for a file small enough that it costs nothing.
- That also removes the ten second wait to open Backup/Restore, which was
  13MB of backups being read and parsed to draw three rows.
- The progress bar names its phase and shows a percentage, and no longer
  stalls near the end. Collecting files is 0-70%; writing the document to
  the card - the longest single step, previously reporting nothing at all -
  is 70-100%, measured against measureJsonPretty() through a counting Print
  so it is real progress rather than a guess.

## 5.01 - 2026-09-13

- An SD card browser in WebConfig, under Settings, with a real file manager
  behind it: GET /api/sd/browse and /api/sd/download, POST /api/sd/upload,
  /api/sd/mkdir, /api/sd/rename, /api/sd/copy and /api/sd/delete. Every
  action applies to the card immediately rather than waiting for a
  Synchronise, because it is the card being edited and not a model of it.
  Deliberately unguarded beyond path safety - it can delete runtime.json or
  the IR database, which is the point of having it - so the card carries a
  warning and destructive actions confirm first. The only rule enforced in
  firmware is that a path is absolute and contains no "..", traversal being
  the one way out of the card.
- The rollback copy of the IR database now lives in /irdb/Rollback, one
  place instead of two. The chunked upload path kept it at
  /irdb/OpenRemote.previous.irdb and the older multipart path at
  /backups/OpenRemote.previous.irdb - and that second one is why an SD card
  holding nothing but small backups had grown by 142MB: a 114MB database
  sitting among the user's own backups, looking like one of them. Both
  legacy copies are relocated at boot, by rename, so no card carries a
  stray one.
- Removing the database from WebConfig now frees the rollback as well.
  Leaving it behind freed only half the space the button implies, and a
  rollback for a database that is no longer installed protects nothing.
- One continuous progress bar across a whole backup. 4.99 counted only the
  base64 embed, so the SD folder copy that runs first still showed the old
  bounce and the real bar appeared part way through.

## 4.99 - 2026-09-13

- The backup/restore screen on the remote shows a real progress bar instead
  of a block sliding back and forth. The old indicator moved only when a
  file finished, so on a backup with a few large wallpapers it sat still for
  seconds and then jumped - which is what made it look glitchy - and it
  never said how far along anything was.
- Both jobs are dominated by one countable thing, files, and both totals are
  exact rather than estimated. A restore takes its total from the length of
  the embedded file array it has already parsed. A backup counts the five
  directories it is about to walk with countSdFiles(), which is cheap beside
  reading and base64-encoding every file in them.
- There is a track behind the fill now, so a part-full bar reads as
  progress. Where a total genuinely is not known the old bounce still runs,
  because a moving bar beats a frozen one.

## 4.98 - 2026-09-13

- "Backup upload failed" when saving a full backup to the SD card, and the
  same latent fault in every other multipart upload. Reproduced from the
  bench: 64KB, 512KB and 2MB saved fine, 6MB failed, and the IDENTICAL 3MB
  file then succeeded once and failed twice in a row - not a size limit, the
  SD card glitching. Saving to a computer always worked because that path
  never touches the card.
- Each handler had one unguarded `file.write(...) == currentSize`, and FatFs
  marks a handle failed on any disk error and refuses every later write
  until it is reopened (the same trap 4.96 fixed for the chunked path). One
  glitch therefore killed the whole upload, and this card glitches about
  once every 800KB, so anything past a megabyte or two was a coin toss.
  A shared writeUploadChunkToSd() truncates back to the byte count the card
  is known to hold - upload.totalSize, which WebServer advances only after
  the handler returns (Parsing.cpp:362) - reopens, and retries. Backups,
  device files, WebConfig, the IR database, icons, themes, widget wallpapers
  and staged firmware all use it.
- The helper takes the path from the File rather than an argument. Naming
  the seven staging paths by hand got four wrong on the first attempt, and
  that mistake would have silently truncated an unrelated file.

## 4.97 - 2026-09-13

- New POST /api/ir/send, so a device can be tried from the IR database
  before it is added. /api/command/test can only fire a command that
  already exists in the runtime model, which is no use for deciding whether
  a database record is the right one - the only way to find out was to add
  the device, test it, and delete it again if wrong. This takes the signal
  itself in exactly the shape loadRuntimeModel() reads from runtime.json
  ("ir": {type, protocol, address, command, bits, frequency, data}), so
  WebConfig hands over an entry straight out of the database with no
  translation of its own, and the same parsing rules apply.
- It transmits through transmitIrCommand() like everything else, so the IR
  route decides whether it leaves by this remote's emitter, the dock, or
  both, and an oversized frame still falls back to the local emitter.
  Nothing is stored: the command lives on the stack for the request and its
  raw timings are freed before returning, so trying fifty candidates costs
  nothing permanent.

## 4.96 - 2026-09-13

- A transient SD error no longer throws away the chunk it happened in, and
  this is the real cause of "SD write failed (5: I/O error)" rather than
  4.95's guess. FatFs makes a write error STICKY: a failed disk write calls
  ABORT(), which sets fp->err (ff.c:237), and from then on f_write returns
  that error on entry without attempting anything (ff.c:4069). So does
  f_lseek (ff.c:4966). Only f_open clears it (ff.c:3881). One momentary
  glitch from the card therefore kills the file handle outright - every
  later write comes back EIO having accepted nothing, which is exactly the
  "requested=16384 accepted=0" the logs kept showing - and 4.90's recovery,
  which seeked back and retried, never had a chance because the seek fails
  for the same reason as the write. The writer now closes and reopens the
  descriptor at the confirmed byte count, which is the only thing that
  clears fp->err, and carries on. Reopening was always what the chunk-level
  recovery did; doing it here means the megabyte in flight survives too.
- Measured on the bench through /api/upload/raw: 1MB chunks move at
  575-636KB/s. The transport was never the limit.

## 4.95 - 2026-09-13

- Fixes the "SD write failed (5: I/O error)" that has broken large uploads
  since 4.88, and it was self-inflicted. 4.88's double-buffered writer took
  its two 64KB buffers from PSRAM, because the board has 8MB spare and
  128KB is most of the free internal heap. But sdmmc_write_sectors() only
  DMAs a buffer directly when it is aligned AND not external RAM, and
  ESP32-S3 does not define SOC_SDMMC_PSRAM_DMA_CAPABLE - so a PSRAM source
  always took the bounce path instead: a heap_caps_malloc(MALLOC_CAP_DMA)
  of INTERNAL memory per write, a copy of every byte through it, and
  transfers in 8KB pieces (SDSPI sets unaligned_multi_block_rw_max_chunk_
  size to 16 sectors). When that allocation failed under heap pressure it
  returned ESP_ERR_NO_MEM, which arrives as EIO. The logs say so plainly in
  hindsight: every write failure sits at 74-82KB free internal heap against
  an ~84KB baseline, and the partial byte counts are always multiples of
  8KB. The buffers are 16KB of internal DMA-capable memory now, which skips
  the allocation, the copy and the splitting entirely.
- Measured alongside this: a 1MB chunk posted straight to /api/upload/raw
  with curl moves at 575-600KB/s against the 344KB/s a 192KB chunk manages,
  so the transport was never the limit - the per-chunk fixed cost is.

## 4.94 - 2026-09-13

- Times a chunked upload in four parts and reports the averages: idle (the
  client's turnaround and a fresh TCP connection, because the server closes
  the connection on every response), recv (first body byte to last), drain
  (waiting for the SD writer) and sync (fsync). A 120MB upload runs at
  ~356KB/s - 538ms per 192KB chunk - and guessing which part of that is the
  slow one has already cost one wrong fix: 4.90 moved the SD writer to
  another core on the theory it was starving the socket, and the rate did
  not move at all. Measurement first this time.

## 4.93 - 2026-09-13

- Makes 4.92's air conditioner fallback actually work. It called
  transmitLocalIrCommand() and got a silent false every time, so the frame
  still went nowhere and not even the warning was printed. The cause is the
  trap documented one function away on espNowEncoding: a dock-routed
  command has already had `kind` overwritten with ESPNOW, so testing `kind`
  against RAW and PARSED matches neither and refuses. It resolves the
  original decode through espNowEncoding now, exactly as buildEspNowPayload
  does. RF433 still refuses, deliberately - an infrared LED cannot stand in
  for a 433MHz transmitter, and pretending otherwise would hide an unpaired
  dock.
- "Both" mode benefits too: a dock-routed command reaching the local
  emitter was refused for the same reason, so that mode was only ever
  sending via the dock.

## 4.92 - 2026-09-13

- Air conditioners transmit again. An AC has no "mode dry" code: it resends
  its whole state - mode, temperature, fan, louvre, timer - in one long
  burst. The Hisense DG11J1 is 343 raw timings, 696 bytes, and ESP-NOW is
  limited to 250 bytes per packet, so on "Dock only" the relay refused it,
  nothing was tried locally, and WebConfig said "this command cannot be
  transmitted by the installed firmware" - pointing at the wrong thing
  entirely, since the emitter on this remote can send it perfectly well.
  A frame the dock cannot carry now goes out locally, the same reasoning as
  the existing "Dock only with no dock paired" fallback. The saved route is
  untouched. This affects every air conditioner in the database, not one.
- Fragmenting long frames across several ESP-NOW packets is the real fix and
  needs the dock's receiver to reassemble them; it is not in this version.

## 4.91 - 2026-09-13

- Makes searching the onboard IR database finish. readIrdbIndexLine() called
  file.read() once per BYTE. The search section of a 14,551 device database
  is 2.87MB, so every search made three million separate trips through the
  filesystem and never appeared to return - which is exactly how it was
  reported: "search never finishes and shows nothing". Both the search and
  the per-device lookup scan that same section, so adding a device was
  equally affected. It is read in 64KB blocks now, with the lines cut in
  memory: the same scan in forty-five reads instead of three million.
- The device lookup no longer leaks 64KB of PSRAM per call. The scan buffer
  belongs to the reader, and the embedded-index path was closing the file
  handle without releasing it.
- Search now reports what it did on serial - entries scanned, time taken,
  matches found - because nothing about this was visible from the outside.

## 4.90 - 2026-09-13

- Makes the upload actually overlap receiving and writing. 4.88 put the SD
  writer on core 0 next to the HTTP worker at a higher priority, assuming an
  SD write blocks on hardware and hands the CPU back. It does not:
  esp_driver_sdspi uses spi_device_polling_transmit() throughout, including
  the loop that waits out a busy card, so a write BUSY-WAITS. It therefore
  pinned core 0 for every 64KB block, the HTTP task could not read the
  socket, and the TCP receive window - 5760 bytes, fixed in the prebuilt
  lwIP - stayed shut. Measured on a 114MB transfer: 2.2ms of real network
  round trip behaving like 15.4ms. The writer now runs on core 1, at the
  same priority as the Arduino loop so a busy-waiting task cannot freeze
  LVGL for the whole transfer.
- A card that pauses for its own housekeeping no longer costs a chunk. Four
  EIO stalls landed in the first 66MB of a 114MB upload; each one rolled
  back a 192KB chunk and re-sent it, about a second, for a fault that clears
  in twenty milliseconds. The writer now seeks back to the confirmed offset
  and retries before giving up, with the full chunk recovery still behind it.
- The finished upload is verified in slices, and the page can show it. The
  read-back check - which is what catches a card that stored the file badly,
  and is worth keeping - ran inside the single /api/upload/finish request.
  On a 120MB database that was 112 seconds of complete silence AFTER the
  progress bar reached 100%, measured as handleClient() took 112000ms. There
  is now POST /api/upload/verify, which checks 2MB at a time and reports how
  far it has got, so the bar fills a second time instead of the page looking
  hung. finish skips the re-read when this firmware's own verify state shows
  the whole file was already covered and matched - never on the client's say
  so. Older clients that go straight to finish behave exactly as before.
- That read-back is also about three times faster: it read the file 4KB at a
  time, which for 120MB is thirty thousand trips through FATFS. It now uses
  a 64KB PSRAM buffer, falling back to the old size without PSRAM.

## 4.89 - 2026-09-13

- Stops a body posted to the wrong upload route from crashing the remote.
  WebServer calls a route's single upload callback for a multipart body and
  for a raw one alike, and never says which it chose - webServer.upload()
  and webServer.raw() each dereference a pointer that is null until a body
  of that kind has been seen. So a raw POST to /api/upload/chunk, or a
  multipart one to /api/upload/raw, was a null dereference on any remote
  that had not already handled that exact kind of upload since boot. Both
  routes now decide for themselves, by the same test the library used -
  "Content-Type begins with multipart/" - and a mismatched body is simply
  refused for want of a target.

## 4.88 - 2026-09-13

- Lifts the WebConfig upload off 170KB/s. Four things were in the way and
  all four are fixed; none of them was the SD card, which has never been
  the limit.
- Wi-Fi power save was on for the whole transfer. The upload path itself
  turned it on: it calls releaseEspNowLink() to drop the dock link first,
  that ends in stopEspNow(), and stopEspNow() restores WIFI_PS_MIN_MODEM -
  which duty-cycles the radio, so the remote was asleep for part of every
  beacon interval while trying to receive 130MB. Power save is now off for
  the duration and restored exactly as it was afterwards, ESP-NOW's own
  claim on it included.
- The server handed over the body 1436 bytes at a time - one TCP segment -
  which is about 95,000 separate SD writes for a 130MB file, each smaller
  than a sector, so the card had to read every sector back before it could
  modify it. HTTP_UPLOAD_BUFLEN and HTTP_RAW_BUFLEN are #ifndef-guarded in
  WebServer.h precisely so a sketch can raise them; both are now 8KB, and
  the sketch coalesces those into 64KB before the card sees anything.
- Chunks may now be posted as a raw application/octet-stream body on
  /api/upload/raw instead of as a multipart part. A multipart body makes the
  server scan every byte looking for the boundary before the sketch is given
  any of it - 130 million comparisons to locate a marker whose position the
  Content-Length already told us. /api/upload/begin advertises the route so
  an older WebConfig keeps using multipart and still works.
- Receiving and writing now overlap. They used to take turns on one task,
  each idle while the other worked, which halved the ceiling on its own.
  A dedicated writer task owns the descriptor and takes 64KB buffers through
  a pair of queues, so the socket is read while the previous buffer is still
  going to the card. Two PSRAM buffers, fixed at 128KB whatever the file
  size. Per-chunk atomicity is unchanged: the writer counts only bytes the
  card actually took, and every chunk drains and fsyncs before it is
  acknowledged, so a failure still rolls offset and CRC back together.
- Not done, deliberately: 4-bit SDMMC. This board wires the card over SPI.

## 4.87 - 2026-09-13

- Keeps the chunked WebConfig session awake through upload and verification.
  Uses a sequential, unbuffered SD descriptor with checked writes/fsync;
  failed or interrupted chunks roll offset and CRC back together before
  retry. Reports SD errno and free space, and releases abandoned sessions.
- The earlier USB comparison did not prove a full database transfer: that
  Studio transfer also failed when USB slept. Full-file validation required.

## 4.86 - 2026-09-12

- Removes the growing pauses from a WebConfig upload. The staging file was
  opened per chunk with FILE_APPEND, which on FAT seeks to the end by
  walking the cluster chain from the start - O(n) per chunk and O(n^2) over
  a transfer. Measured on a 114MB upload: handleClient() climbed 2835ms,
  4449ms, 5023ms, 10333ms, 11330ms as the file grew, which is exactly the
  "copies for a while, then pauses, then restarts" report. It is opened once
  per transfer now.
- What identified it was the comparison, not the log: the same card and the
  same file sent over USB - a path that never reopens the file - ran
  perfectly steadily at 31KB/s. That ruled out the card and left the open.
- The per-chunk size check is gone rather than wrong. Holding the handle
  open costs it, because on this SD layer neither size() nor position()
  reports anything usable on an open append handle: size() returns only
  fully committed 4KB blocks (4.79, 4.82) and position() returns -1 (4.80).
  Both were tried; both turned every chunk into a false "card fell behind".
  What remains is not nothing - write() is still checked on every buffer, so
  a card that refuses data fails immediately and precisely, and /finish
  still re-reads the whole file and compares its CRC against the client's,
  which is the only check that ever proved the file was actually right.

## 4.85 - 2026-09-12

- Clears staging files an interrupted upload left in /tmp. Every large
  transfer writes there and is only moved into place once it has arrived
  whole, which is what stops a failed one destroying the file it was
  replacing - but an abandoned transfer left its bytes behind and nothing
  ever removed them, because the session that owned them died with the
  reboot. A cancelled database upload was found sitting there at 19.9MB.
  Cleared at boot, files only, that directory only.

## 4.84 - 2026-09-12

- Lets the IR database arrive over USB at all. Every USB file transfer was
  capped at 4MB, so Studio's "Send to Remote" refused a 114MB database
  before a byte moved, with "USB payload is empty or too large". 4MB is the
  right ceiling for a WebConfig page or a .ir device file - it is a sanity
  check against a mis-picked file rather than a capacity limit - so the cap
  is now per destination: the database path gets 512MB, everything else is
  unchanged.
- The refusal now names the size offered and the limit that rejected it. The
  bare message sent someone hunting through Studio for a fault that was a
  constant in the firmware.

## 4.83 - 2026-09-12

- Makes a large upload run at the card's real speed instead of crawling
  between long pauses. A chunk the card only partly took was answered with
  400, which sent the client down its error path: a 700ms back-off, a
  /status round trip, and then a re-send of the WHOLE 192KB chunk to recover
  the few KB that had not landed. This card commits in 4KB units and keeps
  the remainder buffered, so it fires on most chunks of a 198MB transfer -
  which is the entire explanation for "200KB/s for a while, then a pause,
  then it restarts".
- A short write is not a failure; it is where the file now ends. The
  response already carried the true byte count and the client already
  resumes from it on success, so it now answers success with the honest
  number. The next chunk starts where the card really ended and the few KB
  that did not land are re-sent as part of it. Waste drops from a whole
  chunk to a few kilobytes.
- Genuine corruption is still refused: if the card holds less than the chunk
  started with, something went backwards and resuming would preserve the
  damage. The per-chunk log now only speaks up when the shortfall exceeds
  one 4KB block, which would mean something other than ordinary buffering.

## 4.82 - 2026-09-12

- Stops a large upload throwing away good chunks and re-sending them, which
  is what turned a steady 200KB/s into thirty second stalls. The per-chunk
  check read the staged file's size from the OPEN handle, and this SD layer
  commits in 4KB units - so the tail of every chunk was still in the write
  buffer and the file always looked a few KB short. Measured live during a
  198MB transfer: the reported size was 4096-byte aligned every single time
  (31379456, 33665024, 34271232 - all exact multiples) with shortfalls of
  3816, 3488 and 3720 bytes. Nothing was ever being lost; the number was
  simply read too early, and believing it discarded a perfectly good 192KB
  chunk each time and made the client send it again.
- The size is now read after closing the file, which flushes the buffer and
  updates the directory entry, from a fresh read-only handle. The check
  itself is unchanged and still catches a card that genuinely falls behind -
  it just no longer fires on one that has not.
- Checks the IR database on arrival over USB as well, which had no arrival
  check at all while every other category did. Sixteen bytes against
  SQLite's fixed header, deliberately not a whole-file checksum: reading
  200MB here would hold the USB task long enough to trip the task watchdog,
  which is the fault that cost three revisions on the HTTP side. Studio's
  transfer protocol acknowledges every window, so truncation is caught on
  the wire rather than by re-reading the card.
- Studio's USB path needs no change for any of this. It holds one file open
  for the whole transfer, is byte-budgeted so it returns to loop() and
  yields naturally, never reads size() mid-transfer, and computes no
  whole-file checksum - none of the three faults above can occur on it.

## 4.81 - 2026-09-12

- Fixes the real cause of a large upload crashing the remote, which the
  previous two attempts both missed. On every chunk that did not verify, the
  recovery path re-read the ENTIRE staged file to recompute its checksum -
  on the HTTP task, in 512 byte reads, without ever yielding. The time that
  held core 0 grew with the file, so at roughly 7.8MB it exceeded the five
  second task watchdog and the remote aborted with IDLE0 starved. The crash
  point barely moved between 4.78 and 4.80 despite unrelated fixes, and that
  is what identified it: the threshold tracks file SIZE, not chunk count or
  elapsed time.
- Recovery is now bounded to a single chunk. The confirmed checksum and byte
  count are snapshotted when each chunk begins, so a chunk that only partly
  lands is repaired by re-reading just the span from there to what the card
  actually holds - at most one chunk, however large the file has grown.
- fileCrc32() yields every 64KB and reads in 4KB bites rather than 512B, so
  even a whole-file pass cannot starve the idle task. That function is
  reachable from several places and any of them could have hit this.
- Reverts 4.79's "hold the file open across chunks". It avoids FILE_APPEND
  walking the FAT chain, but on this SD implementation an open append handle
  reports neither a usable size() (4.79: short on every chunk, so every
  chunk looked like a card falling behind) nor a usable position() (4.80:
  returned -1, logged as "4294967295 on card", so every chunk ran the
  expensive recovery and the transfer crawled at 104KB/s before the watchdog
  killed it anyway). The per-chunk open is the only state in which size()
  tells the truth, and the verification rests entirely on that.

## 4.80 - 2026-09-12

- Fixes 4.79's own regression, which failed every chunk with "SD card fell
  behind on that chunk" within a few hundred KB. Two halves, both caused by
  holding the file open:
  \* The per-chunk check compared chunkUploadBytes against file.size(), and
    on this SD implementation size() reports what the directory entry holds
    rather than what an open append handle has written since - so it read
    short on every chunk and every chunk looked like a card falling behind.
    It now compares position(), the write offset of the handle itself,
    which is exactly the number being checked.
  \* The recovery path calls fileCrc32(), which opens the same file by path.
    Two handles on one file is not something FatFs supports, so the re-read
    returned nothing useful and a transfer that should have resumed failed
    outright at the first mismatch. The handle is now closed before that
    re-read and reopened by the next chunk.

## 4.79 - 2026-09-12

- Fixes the remote crashing and rebooting part way through a large upload.
  Caught live: at about 7.8MB of a 198MB IR database the task watchdog
  aborted with "IDLE0 (CPU 0)" starved and CPU 0 running openremote_http.
  The heap was 86KB free at the time and never fell - it was never a memory
  problem, which is what the symptom looked like.
- The cause was one line. handleChunkUploadData() opened the staging file
  with SD.open(path, FILE_APPEND) on EVERY chunk, and FILE_APPEND seeks to
  the end of the file, which on FAT means walking the cluster chain from the
  start. That is O(n) per chunk and O(n^2) over a transfer, so the open grew
  steadily slower as the file grew - invisible on a 2MB WebConfig, fatal on
  a 200MB database. Eventually a single open blocked longer than the five
  second task watchdog, the HTTP worker could not yield to IDLE0 in time,
  and the remote aborted.
- The handle is now opened once for the whole transfer and closed by the
  session, the finish handler or an abort. Every append continues from where
  the last write left off, which costs the same whatever the file size.
  Per-chunk verification is unchanged: each chunk is still flushed, the
  file's real size compared against what was sent, and the byte count
  corrected so a card that falls behind costs one retried chunk rather than
  the whole transfer.

## 4.78 - 2026-09-12

- The IR database can now be installed and removed without touching the SD
  card. "irdb" joins the chunked upload targets, staged under /tmp and moved
  into /irdb only once the byte count and checksum agree, so a transfer that
  dies part way leaves the previous database intact rather than a stump that
  reports itself as installed. A new DELETE /api/irdb removes it and the
  older separate index files and nothing else.
- The database is now also writable over USB at exactly one path, so Studio
  can install it on a remote that is not on Wi-Fi.
- Reads the device count and build date from inside OpenRemote.irdb rather
  than only from a Database Manifest.json copied beside it. The point of
  embedding the index is that one file is enough, and someone who copied
  only the database saw "Unknown build" and no device count on a database
  that was perfectly complete. Footer format 2 carries that description in
  the twelve bytes format 1 reserved; format 1 files still load.
- /irdb, /tmp and /backups can never enter a backup. They were already
  absent from every backup list, but the exclusion is now enforced inside
  copySdTree() and embedSdFilesAsBase64() - the two functions that actually
  walk the card - so no future caller can reintroduce the database by naming
  the wrong folder. It is over 200MB of redistributable asset that Studio
  rebuilds on demand: in a backup it would produce a file no phone could
  download and no restore could finish.

## 4.77 - 2026-09-12

- Reads the IRDB search index from inside OpenRemote.irdb, so WebConfig can
  search all 14,551 devices and import one with no computer involved. The
  remote previously needed three things copied to its SD card - the
  database, search.jsonl, and a details/ folder holding one file per device
  - and because Studio's release notes only ever mentioned the database, the
  other two were never copied and the search had nothing to read. The whole
  feature has been present and unusable since 1.14.
- Studio 2.80 now appends the index to the end of the .irdb. SQLite takes
  its size from the page count in its own header and ignores trailing bytes,
  so the file stays a valid database Studio opens exactly as before, while
  the remote reads a 64-byte footer at the end to find two appended
  sections: a compact JSONL line per device, then the full records. Each
  search line carries the offset and length of its own detail record, so
  importing is one scan of the small section and a single seek.
- Every offset is bounds checked against the file before a seek. A
  truncated or half-copied database would otherwise send the reader into
  nothing, and an index that cannot be trusted is worse than no index.
- The older separate search.jsonl and details/ files still work; the
  embedded copy is simply preferred when present. /api/config reports either
  form as installed, so existing cards keep working untouched.
- Measured on the real 14,551-device database: the search section is 3.0 MB
  at about 206 bytes a line, which is what a full scan costs on every
  keystroke. Carrying everything the detail record holds would have cost
  12.1 MB and roughly six seconds a search.

## 4.76 - 2026-09-12

- Fixes OpenRemote Studio USB imports losing the first letter of the device
  file name. "ORUSB IRFILE " is thirteen characters and the parser started
  reading the filename at index 14, so Studio sent
  Ir_Plus_S_SONY_STR_DB2000_2078c337.ir and the remote saved
  r_Plus_S_SONY_STR_DB2000_2078c337.ir. Every other ORUSB command already
  used an offset equal to its own prefix length - IRFILE was the only one
  out of step, which is why nothing else ever lost a character. The length
  is now taken from the literal itself so it cannot drift again.
- Folds device, activity, macro, command and tile names into the ASCII range
  the LCD fonts actually contain. The built-in Montserrat faces carry the
  compact ASCII range and nothing else, so every code point above 0x7F drew
  the font's missing-glyph square - and Homebridge and Home Assistant names
  are full of them. A non-breaking space between words turned "Office
  Ceiling Fan" into "Office[]Ceiling[]Fan" on screen; curly apostrophes and
  full-width commas did the same.
- The dock has folded exactly this punctuation out of media titles since
  1.60, because Android apps emit it too. Device names arrive over a
  different path entirely - WebConfig into runtime.json - and never went
  near that code. copyDisplayTextAscii() is the same mapping, applied where
  names enter the runtime model, so it fixes everything already configured
  without anyone re-importing. Handles NBSP, curly quotes, en/em dashes,
  bullets, middle dots, ellipses, full-width comma and apostrophe, word
  joiners and a stray BOM; anything genuinely unmappable becomes "?" rather
  than vanishing, so a lost character is visible instead of silent.

## 4.75 - 2026-09-12

- A dock this remote is already paired with is no longer recorded as a
  pairing candidate. It still answers a pairing scan, and the scan recorded
  it regardless, so the device list showed the dock twice - once with
  Rename/Forget and again below it as "found nearby" with an Add button.
  Pressing that Add only updated the existing entry's name, so it looked
  like adding a dock simply did not save. One cause, both symptoms.

## 4.74 - 2026-09-12

- Fixes "Dock only" IR routing transmitting nothing at all when no dock is
  paired. useDock was false because there is no dock and useLocal was false
  because the route says dock, so both emitters stayed silent: every command
  did nothing and the time pill never flashed, because nothing was ever
  sent. Reached easily - restore a backup onto a remote whose dock is not
  paired, or just forget the dock while the route points at it. A route
  naming hardware that is not present is a stale preference, not an
  instruction to stay silent, so the remote now falls back to its own
  emitter and says so on the serial log. The saved route is deliberately
  left alone, so pairing a dock again restores the intended behaviour
  without setting it up twice.
- The "Transmit IR from" row is no longer hidden when nothing is paired,
  which is what made the above unfixable from the remote's own screen: the
  one control that could undo a stale "Dock only" was itself gated on having
  a dock. It now appears whenever the route names anything other than this
  remote, with a hint explaining what is happening. The genuinely
  dock-specific switches - RF433, Dock LED, Homebridge via dock, Tx Power -
  stay hidden as before, since those really do have nothing to act on.

## 4.73 - 2026-09-12

- Makes writing runtime.json atomic, which is a data-loss fix and the most
  important thing in this release. saveRuntimeConfigDocument() used to
  SD.remove() the live configuration and only then begin writing its
  replacement into the same path, so everything between those two points was
  a window in which the remote's entire configuration - every device,
  activity, macro, page and setting - existed nowhere at all. A reset, a
  power cut, a full card or a serialisation that ran out of memory anywhere
  in that window left a zero-byte runtime.json and took the lot. That is not
  theoretical: a bench remote went from "runtime.json is 81833 bytes" one
  boot to "runtime.json is 0 bytes / Runtime config read failed" the next,
  losing ten devices and four activities, and the window is live during
  ordinary use because this runs on every settings change. It now writes
  /tmp/runtime-config.json and renames it into place, which is what
  createLcdFullBackup() a few hundred lines below has always done - the old
  file stays complete until a whole valid new one exists.
- Fixes backups not restoring settings. Every backup has always CARRIED
  them - createLcdFullBackup() embeds the whole of runtime.json as
  runtimeConfig - but nothing ever read that block back. restoreLcdFullBackup()
  starts from the runtime.json already on the card and overwrites devices,
  activities, macros, themes and widgets, so settings{} simply kept whatever
  the remote already had. Brightness, sleep timers, clock, Wi-Fi, MQTT, Home
  Assistant, the whole display configuration: present in the file, none of
  it restored. A native same-card restore hid this completely, because
  restoreNativeBackupAssets() copies the entire /config folder back and that
  includes runtime.json - so only the portable path was affected, which is
  the case backups exist for. Settings are now merged back key by key, and a
  backup with no settings block says so on the serial log rather than
  failing silently.
- Nine settings were never in any backup at all, because they lived only in
  NVS and nothing backs NVS up: menu style, display module, LCD driver, LCD
  bus clock, buffering, drive strength ("Pressure"), backlight PWM
  frequency, the new Debug Menu switch and ESP-NOW transmit power. All nine
  now mirror into settings{} in runtime.json, so both the LCD backup and
  WebConfig's carry them. Each is range checked on the way back in - a
  restore is exactly the path that can hand this code a value no UI would
  produce, and an unrecognised LCD bus clock costs a readable screen, so an
  invalid one is ignored rather than installed.
- saveSettings() now also persists those of the nine it did not write
  before. Without that a restored value survived only until the next boot,
  when loadSettings() read the old NVS value back over it.
- applySettingsJson() notices when the settings object it was handed is
  missing any of the nine and schedules a rewrite of the complete set.
  WebConfig has no UI for them, so a sync POSTs a settings object without
  them; the in-memory values survive that, but the runtime.json WebConfig
  just wrote does not contain them - and that file is what both backups
  carry.
- Widget wallpapers were already backed up and restored on both paths, in
  the same base64 form as theme wallpapers (backup.widgetWallpaperAssets
  beside backup.themeAssets, plus the /widgets/Wallpapers folder in the
  native asset copy). Verified rather than changed.

## 4.72 - 2026-09-12

- Renames the Settings > Display dropdown added in 4.71 from "LCD Panel" to
  "LCD", in both menu styles. Label only - the options, the preset table and
  the confirm-or-cancel behaviour are unchanged.

## 4.71 - 2026-09-12

- Red + Blue held together for seven seconds restores a known-good display
  configuration (Adafruit, invert off, Arduino_GFX, 20MHz, double buffered,
  default pressure) and reboots immediately, with no confirmation. The lack
  of a prompt is the point: this is the way back from a panel setting that
  made the screen unreadable, and a dialog on a screen you cannot read is
  not a safeguard. Seven seconds of two specific keys is the confirmation,
  matching the hardware power button's own long hold. Both buttons still
  fire whatever they are bound to, exactly as the existing Stop+Forward
  settings combo does, and neither button test nor button diagnostics can
  trip it.
- A freshly programmed ESP32 now comes up on Adafruit, invert off,
  LovyanGFX, 20MHz, double buffered, default pressure. Only the driver
  changed: the default was Arduino_GFX. Deliberately NOT the same as what
  the rescue combo restores - a new board should start on the faster DMA
  driver, while the rescue path hands back the synchronous driver that works
  on every supported panel. The prefMig1 migration no longer forces
  Arduino_GFX, because it runs on a fresh chip's FIRST boot and would have
  overwritten the new default on precisely the boards it exists for. Remotes
  that already carry prefMig1 are unaffected and keep their stored choice.
- Settings > Debug is hidden by default. It is revealed by a new "Debug
  Menu" switch on Settings > About, directly under SD Card. Debug holds
  hardware bring-up controls that can leave a remote with an unreadable
  screen, so it should not be somewhere you arrive by browsing.
- New "LCD" dropdown at the bottom of Settings > Display, under Colour
  Depth: Adafruit, BuyDisplay-ILI9341, BuyDisplay-ST7789V. Choosing one
  prompts with Reboot or Cancel, and Cancel genuinely changes nothing - the
  choice is held pending and never written, unlike the Debug page's own
  dropdowns, which save immediately and only then ask about rebooting. This
  is what keeps panel selection reachable now that Debug is hidden.
- All three paths read one DisplayPanelPreset table rather than repeating
  six values each, so they cannot drift apart. applyDisplayPanelPreset()
  also writes displayInverted through persistSettingsToRuntimeConfig(): it
  lives in NVS and in settings{} on the SD card, and the SD copy is
  authoritative at boot, so an NVS-only write would be reverted by the very
  reboot meant to apply it. That fault is the 3.15 changelog entry.

## 4.70 - 2026-09-12

- Raises DOCK_OTA_SLOW_TIMEOUT_MS from 6 to 15 seconds. The dual capture
  that verified 4.69 measured the dock's esp_ota_begin() partition erase at
  5.72 seconds against a 6000ms budget - roughly 280ms of margin on a run
  that passed. Going over that edge does not cost one clean retry: the retry
  lands while the dock is still erasing, the dock reads it as a fresh begin,
  aborts and erases the whole 0x1E0000 slot again, and the next timeout
  falls inside that second erase. The old 3.2 second budget had already
  produced exactly this cascade once.
- Costs nothing on a healthy transfer. The ceiling only bounds how long the
  remote is willing to wait; the acceptance ack ends the wait the moment it
  arrives, and the dock repeats that ack every second until data flows, so a
  dock that is genuinely absent still fails - at 15s x 5 instead of 6s x 5.

## 4.69 - 2026-09-12

- Fixes the actual reason dock firmware updates failed, caught on a dual
  serial capture rather than by inspection. dockOtaPrepare() brings the
  ESP-NOW link up and then spends over a second checksumming the 1.4MB image
  off the SD card before it can set dockOtaState - measured at 1131ms in
  "WebConfig server: handleClient() took 1131ms". loop() runs on the other
  core throughout that gap, and serviceEspNow()'s "nothing is in flight, put
  the radio away" rule read an idle dockOtaState, decided no transfer
  existed and released the link that had just been raised for it:

    ESP-NOW: link up in 1 ms (on the station, channel 8)
    ESP-NOW: stopped
    ESP-NOW: link released (operation complete)
    Dock update: 1477824 bytes, CRC 0x3E0F8E31 -> OpenRemote Dock
    E (220689) ESPNOW: esp now not init!

  The begin frame then went out into a deinitialised stack, and since
  nothing re-raised the link mid-transfer every one of the six attempts
  failed identically before the remote blamed the dock for being out of
  range. A new dockOtaPreparing flag is raised for the whole of
  dockOtaPrepare() and folded into dockOtaBusy(), so every existing guard -
  the radio release, the sleep gates, the keepalive suppression - covers the
  setup window and not just the armed transfer.
- serviceDockOta() now re-establishes the link before sending instead of
  spending its entire 36 second retry budget pushing frames into a stack
  that cannot accept them, and fails with a message that names the real
  problem if the link genuinely cannot be brought up.
- 4.68's sleep guards were necessary but were never the active fault: this
  failed in 36 seconds, long before any screen timeout. They stay, because a
  stop-and-wait transfer of 1.4MB in 160 byte chunks runs for minutes and
  would have hit them next.

## 4.68 - 2026-09-12

- Fixes dock firmware updates, which could not complete at all. The display
  timeout ran enterLowPowerWait() straight through an in-flight transfer:
  that calls stopNetworkStack(), which calls stopEspNow() DIRECTLY rather
  than through releaseEspNowLink(), so the espNowOperationBusy() guard every
  other teardown path relies on to notice a running transfer was never
  consulted. A few seconds after "Send to Dock" - with nobody touching the
  remote, because there is nothing to touch while it works - the ESP-NOW
  stack was deinitialised underneath the transfer, Wi-Fi went off and the
  CPU stopped. Every send after that failed into a dead stack and no
  acknowledgement could arrive, so the transfer stalled at 0% and reported
  "the dock never accepted the transfer... it is out of range rather than
  busy". The dock was in range and idle throughout; nothing was ever wrong
  with the radio link. dockOtaBusy() now appears in every sleep gate that
  already holds a WebConfig transfer out - enterLowPowerWait(),
  enterBleConnectedIdle(), enterDeepPowerSleep(), enterDisplaySleep()'s
  trailing gate, and loop()'s three displaySleeping re-entry checks.
- Fixes the other half of the same fault: uploading the dock .bin to the SD
  card had no sleep protection either. handleRuntimeConfigUploadData()
  raises webConfigTransferBusy() for exactly this reason and the dock
  firmware handler never did, so the display timeout could stop the web
  server and turn Wi-Fi off part way through a 1.4MB image. It now holds the
  flag for the duration and releases it on completion or abort.
- The screen is still free to go dark during either operation - only light
  sleep, BLE-connected idle and deep sleep are held off, exactly as they are
  for a WebConfig transfer.

## 4.67 - 2026-09-12

- Reinitialises ESP-NOW after every WebConfig Wi-Fi mode transition instead
  of trusting a stale active flag after the driver discarded the protocol.
  Live dock probes and dock OTA can no longer fail with "esp now not init"
  until both devices are restarted.
- Adds immediate WebConfig actions for clearing `/media/art`, identifying
  the remote with four white/black LCD flashes, identifying a dock, and
  checking/deleting the dock's saved Chromecast/ADB connection.
- Keeps the QR page alive underneath the identify animation and restores it
  exactly when the flashes finish.

## 4.66 - 2026-09-11

- Renders portrait media artwork at its received aspect ratio with rounded
  corners instead of forcing it into a square frame. A 2:3 poster displays
  at 44x66 in the compact widget and 84x126 when expanded.
- Accepts variable-width artwork transfers up to the existing 96x96 buffer
  ceiling. Apple TV and ABC square art remain unchanged, while Dock 1.80
  can send uncropped Plex, Stremio and Prime Video posters.

## 4.65 - 2026-09-11

- Makes collision-free Remote-then-dock IR an explicit fourth routing
  choice instead of changing the existing Remote-and-dock behaviour.
  The LCD Dock page and WebConfig 2.82 expose the same saved option.
- Restores Remote-and-dock as the original overlapping best-effort mode
  for toggle commands such as Power, which must not receive two complete
  sequential frames. Sequential remains available for commands and room
  layouts that suffer from overlapping-emitter interference.

## 4.64 - 2026-09-11

- Keeps the ESP-NOW link open for the full life of a held dock-routed IR
  command instead of stopping and restarting the radio for every repeat.
  Dock-only volume repeats can now run at their intended steady cadence.
- Sends Remote-and-dock IR as two clean back-to-back frames, local first,
  instead of starting the local emitter while the dock frame may already
  be on air. Independent 38 kHz carriers cannot be phase-synchronised over
  ESP-NOW; preventing overlap avoids the destructive combined waveform.
- Shows dock transmission with a solid, saturated blue time-pill outline
  for at least 320 ms. Held commands extend one continuous blue indication
  rather than flashing a pale blue/white ring on every repeat.

## 4.63 - 2026-09-11

- Gives local IR/Bluetooth command feedback a complete 240 ms visible
  interval after any synchronous transmitter work finishes. A long raw IR
  frame can no longer consume the red-pill interval before LVGL draws it.
  When IR is sent by both the remote and dock, the red fill remains visible
  inside a saturated blue dock outline instead of a near-white pulse.
- Keeps compact Widget Wallpaper descriptors alive while navigating into
  Settings and back. An individual page render no longer frees the shared
  cache beneath still-live widgets on the persistent off-screen pages;
  cache invalidation happens once before a complete page-strip rebuild.

## 4.62 - 2026-09-11

- Restores dock discovery when the normal Wi-Fi station is off and while
  WebConfig's setup access point is active. Pairing now opens a standalone
  ESP-NOW receive window on the radio's current channel; the dock's pairing
  sweep finds that channel without requiring a saved Wi-Fi network.

## 4.61 - 2026-09-11

- Adds an optional per-Wallpaper rounded content panel behind every
  widget foreground element. Its colour and transparency are saved in
  the Wallpaper record and applied consistently to compact and expanded
  Weather, Battery and Media widgets.

## 4.60 - 2026-09-11

- Accepts the full generated filename for expanded Widget Wallpaper
  assets. The shared theme sanitizer previously clipped long wallpaper
  IDs before `_expanded.rgb565`, then validated the 228x268 file as a
  224x96 file and rejected the upload.
- Gives a full-screen widget using Follow Page Theme its own opaque
  blue-grey gradient. The compact widget still follows the page theme,
  while the expanded overlay no longer reveals and duplicates the page
  and compact widget underneath it.

## 4.59 - 2026-09-11

- Adds SD-backed Widget Wallpapers for Weather, Battery and Media. Each
  saved wallpaper has an exact 224x96 compact asset and a separate
  228x268 expanded crop, so full-screen widgets do not stretch or clip a
  landscape card. Widget wallpaper files now participate in native and
  portable backup/restore and can be managed through WebConfig 2.79.

## 4.58 - 2026-09-11

- Keeps a visible media artwork transaction alive across a stalled chunk
  and automatically requests the poster again without another wake or
  button press. Dock keepalive pings are suppressed throughout metadata
  and artwork work so their retry/channel-recovery path cannot interrupt
  the acknowledged image stream.

## 4.57 - 2026-09-11

- Sends artwork transfer acknowledgements immediately from the ESP-NOW
  receive callback. Bluetooth Voice Search negotiation or a busy LVGL loop
  can no longer delay an ACK until the dock abandons a valid chunk; the
  dock's duplicate-chunk retries remain the recovery path for RF loss.

## 4.56 - 2026-09-11

- Completes the bounded media transaction only for a valid metadata record
  or dock 1.74's explicit freshly-checked nothing-playing result. A
  transient unsolicited empty packet can no longer shut ESP-NOW down while
  app metadata and corrected artwork are still being prepared.

## 4.55 - 2026-09-11

- Keeps a one-shot media wake transaction open for up to 45 seconds while
  a rebooted dock rediscovers its saved Chromecast, resolves app metadata,
  downloads artwork and begins the acknowledged transfer. This is a
  bounded transaction wait, not the removed four-second media polling.
- Extends the artwork-begin deadline to the same window. Once metadata is
  received and any poster is CRC-verified into the SD cache, the existing
  operation-complete path turns ESP-NOW off immediately as before.

## 4.54 - 2026-09-10

- Adds an explicit saved Homebridge configuration API and a saved-broker
  MQTT connection test for WebConfig's device wizard. Home Assistant,
  Homebridge and MQTT discovery/setup can now reuse protected NVS
  credentials without placing credential fields inside the wizard.
- Adds a per-widget background choice. Weather, Battery and Media can
  follow the active page theme or draw an opaque blue-black card in both
  compact and expanded views.
- Hides the missing-artwork glyph while a media poster is still being
  transferred. Both media layouts use larger title and subtitle text in
  the freed space, then restore the artwork layout when the image arrives.
- Makes dock-backed rich media mandatory and repairs automatic expansion
  so a newly playing title opens the compact media widget once.

## 4.53 - 2026-09-10

- Removes the fixed two-second ESP-NOW hold and the media widget's passive
  receive window. Ordinary acknowledged sends now release the radio on the
  next loop; metadata, artwork, scans, relay calls and firmware transfers
  keep it only for their explicit in-flight transaction. The dock receives
  link-down before the radio stops, so its LED and the time-pill outline
  return to idle together.
- A now-playing request stays open only until the dock's reply arrives.
  Artwork similarly releases immediately after its final acknowledged
  chunk and uses a bounded wait while the dock downloads and converts it.

## 4.52 - 2026-09-10

- Stops the media widget's five-second polling. It requests metadata once
  when the screen/widget wakes and after a successful Chromecast BLE key,
  then advances playback time locally. While the media widget is visible,
  ESP-NOW stays in silent receive mode so the dock can push pause, stop,
  app changes and new titles without periodic keepalive packets.
  The already-persistent Chromecast target is likewise sent only when it
  changes instead of being repeated every minute.
- Invalidates both compact and expanded media cards as soon as a dock
  update arrives, keeping the compact card in step without opening it.

## 4.51 - 2026-09-10

- Shows a local YouTube logo whenever YouTube or SmartTube publishes no
  artwork, instead of leaving the media frame as a generic placeholder.
- Scrolls media titles that are wider than their card and carries up to 127
  title characters from the dock, so long video names are readable rather
  than truncated or reduced to an ellipsis.

## 4.50 - 2026-09-10

- Refreshes the collapsed media card's title, subtitle and poster whenever
  new now-playing data arrives. Previously its progress bar refreshed but
  the text and artwork were fixed at card creation, so opening the expanded
  view appeared to be the only way to populate it.
- Scales the dock's square 96x96 RGB565 poster to fill either media artwork
  frame and clips it to the same rounded outline as the frame.

## 4.49 - 2026-09-10

- Apple TV rich metadata now comes from the dock. When Cast identifies the
  exact Apple TV app, the dock reads Apple's current content identifier
  over its approved ADB connection, resolves the public Apple TV catalogue
  page, and sends the title, description, duration and poster identity to
  the media widget. The remote never joins Wi-Fi to obtain artwork.
- A missing poster is requested from the dock over ESP-NOW. The dock
  downloads and decodes the JPEG into a 96x96 RGB565 image, then transfers
  it in acknowledged chunks with an end-to-end CRC. The remote writes the
  completed image atomically to /media/art on its SD card, keyed by the
  poster URL, so another episode using the same artwork loads locally even
  after a power outage or weeks later.

## 4.48 - 2026-09-09

- Fixed renaming the remote through WebConfig reverting to OpenRemote.
  ArduinoJson's `value | nullptr` selects a nullptr_t fallback and returns
  null even for a valid string, so the uploaded name was ignored and the
  old live name was written back to runtime.json after sync. Read the name
  explicitly as const char\*, retaining the existing missing/empty guard.
  Corrected the same string-read mistake for clockCity.

## 4.48 - 2026-09-09

- Poster artwork on the media widget, fetched once and then kept.
  The dock reports only the address; the remote downloads it, scales it to
  96x96 with LovyanGFX - which decodes both JPEG and PNG - and writes raw
  RGB565 to /media/art keyed by a hash of that address. Watch a series
  night after night and it is downloaded the first evening and read off the
  card every evening after, which is the point: a poster does not change,
  so re-fetching it daily is pure waste of radio and battery.
- Waking stays as quick as it is now. A cache hit is one file read and
  happens immediately; a miss needs Wi-Fi and a decode, so it waits until
  the display is properly awake and the widget is actually on screen. The
  wake path never fetches.
- Keyed by address rather than title, because two shows can share a name
  and one show can change its poster - the address is what identifies the
  image. Stored decoded rather than as the original JPEG, so display is a
  file read rather than a decode on every wake.
- Written to a temporary name and renamed, so a fetch cut short by a flat
  battery cannot leave a half-written file that loads as a corrupt poster
  from then on. Three failures and it stops retrying that address.

## 4.47 - 2026-09-09

- The media widget refreshes every five seconds while it is on screen
  rather than every thirty. Thirty was chosen to be frugal and was simply
  too slow to be believed: stop something and the widget went on showing it
  for up to half a minute, which reads as broken rather than thrifty. A
  request is one short link bring-up of about twelve milliseconds, so this
  is roughly a quarter of one percent of radio-on time, and only while
  someone is actually looking at the widget. The position still advances
  locally between requests - this interval only decides how quickly a
  change made somewhere else shows up.

## 4.46 - 2026-09-09

- The media widget asks the dock for a status instead of holding the radio
  open waiting to be told. 4.45 kept the ESP-NOW radio up for as long as a
  media widget was on screen, which worked and was the wrong trade: this is
  a battery remote and the radio was awake continuously to carry a position
  counter the remote can keep itself.
  The dock is now asked only when the answer can differ from what is shown:
  when the widget comes into view or the display wakes, right after a
  command is sent - pause, play and skip being exactly what changes it -
  and otherwise once every thirty seconds, which catches someone using a
  different remote in the same room. Between those the position advances
  from positionAtMs and no radio is used at all.
  Each request is one short link bring-up, around twelve milliseconds, and
  the reply lands inside the hold that request already armed.

## 4.45 - 2026-09-09

- Fixes the media widget never updating even with the dock polling
  correctly. The dock pushes now-playing as it changes, which is the right
  shape - a track simply playing costs no radio traffic that way - but the
  remote's ESP-NOW radio is on demand and off almost all of the time, so
  every push landed on a receiver that was not listening. The dock had been
  doing its half properly the whole time and saying so on its own serial.
  The radio is now held up while a media widget is drawn on the current
  page and the display is awake, which is exactly when an update is worth
  having. With the screen off nothing is watching and it sleeps as before.
- The watched Chromecast is re-sent to the dock every minute instead of
  only when it changes. The dock keeps that name in RAM, so a reboot or a
  firmware update loses it and leaves it with nothing to poll - silently,
  because from the remote's side nothing has changed and there is nothing
  to re-send.

## 4.44 - 2026-09-09

- Fixes the Chromecast scan always returning an empty list. The dock did
  its part correctly every time:
    Cast: found 6 device(s) of 7 answering
    Cast: reported 6 name(s) to the remote
  but the remote answered "scanned: false, names: []". Its own log gave the
  reason - "ESP-NOW: link released (hold expired)". The on-demand radio hold
  is about two seconds and the scan waits up to six for a reply that needs
  an mDNS query first, so the radio shut down mid-wait and the dock's answer
  arrived at a receiver that was no longer listening.
  The wait now re-arms the hold on every pass.

## 4.43 - 2026-09-09

- Adds /api/cast/scan, so WebConfig can offer a list of the Chromecasts on
  the network instead of asking for a name to be typed in. The dock owns
  discovery, being the end with a permanent network connection, so the
  remote asks it to scan and waits for the reply - an mDNS query takes a
  second or two and the answer comes back through the dock's loop, so
  returning immediately would have reported an empty list that had merely
  arrived too early.

## 4.42 - 2026-09-09

- The media widget can be told which Chromecast to watch by its network
  name. The dock finds Chromecasts by the name they advertise, and that is
  rarely what the device is called in a user's own configuration - a device
  named "Chromecast" here is "Lounge Room TV" on the air, and no amount of
  matching can connect those two. The widget now takes that name directly
  and it takes precedence over the device name, which is only a fallback.
- Without it nothing was ever polled. The name is otherwise taken from the
  device page currently open, so with the Activities page showing there was
  no name to send, the dock was never given a target, and it sat idle -
  correctly, but invisibly.

## 4.41 - 2026-09-09

- Fixes Bluetooth pairing failing for every host once the bond store filled
  up. Captured on hardware, pairing negotiated completely and then died at
  the final step:
    BLE HID: MTU negotiated to 247
    E NimBLE: ble_store_config_write_rpa_rec rc=27
    BLE HID: pairing complete
    BLE HID/ATVV: host disconnected
  rc=27 is BLE_HS_ESTORE_CAP - the store is full, so the peer's RPA record
  cannot be written and the bond is left incomplete. Nothing could pair: a
  Chromecast could not, and neither could a Mac, while the remote
  advertised perfectly and reported itself healthy throughout.
- The guard against this already existed and had simply never run.
  startBluetoothPairing() checked capacity before applyBluetoothState(),
  but the store can only be read while the NimBLE host is up, and the stack
  is down when Pair is pressed from idle - so the count came back -1, the
  "bonds >= 0" guard skipped the whole block, and no room was ever made.
  The check now happens after the stack is up and before anything can
  connect.
- Worth recording for the next time this looks like a peer problem: the
  remote advertised correctly the entire time and was plainly visible as
  "OpenRemote HID" in another machine's Bluetooth list. Everything on this
  side looked right, and every symptom pointed at the television.

## 4.40 - 2026-09-09

- The Activities list no longer scrolls under the clock pill. That page
  spanned the whole screen height, which was harmless while it could not
  scroll because nothing was ever drawn up there - but once 4.24 made it
  scrollable the cards and widgets slid straight behind the title bar,
  since LVGL clips a child to its parent and the parent covered the bar.
  It now starts where every other page starts, so the bar is an edge the
  list disappears behind. Row positions are converted from the theme's
  absolute split, so the layout is unchanged on screen.
- The dock is told which Chromecast to watch rather than deciding for
  itself. The remote knows which device the user is on - the one the media
  widget is pinned to, or the device page currently open - so it says so,
  and the dock watches that one alone. It previously rotated through every
  Chromecast in the house, which was slower to notice playback (the poll
  interval times the device count) and could report whichever happened to
  be playing rather than the one in front of the user.

## 4.39 - 2026-09-09

- The media widget shows what a Chromecast is playing. It had never been
  connected to anything: nowPlaying was written exactly once, by its own
  initialiser with valid=false, and every other reference to it was a read,
  so "Nothing playing" was the only state it could ever reach.
- The dock now polls Chromecasts over Cast V2 and sends the result here.
  The dock does it because it is mains powered and always on; polling from
  the remote would mean waking the radio every few seconds, which is the
  opposite of what the widget is for.
- Frames arrive only when something meaningful changes. The position clock
  is advanced here from the moment a frame landed, so a track simply
  playing costs no radio traffic at all.
- What is available depends on the app rather than the device, which is
  worth recording because it is the opposite of what one would guess. Both
  an oval Chromecast and a Google TV Streamer report a session for apps
  running natively on them. SmartTube publishes title, subtitle, artist and
  duration; the Apple TV app publishes only play state and position, even
  on a fresh connection with an explicit GET_STATUS. The widget shows the
  app name when there is no title, which is the honest fallback rather than
  an empty card.

## 4.38 - 2026-09-09

- Completes 4.37: a restored forecast is no longer followed by a fetch
  anyway. The slot check asked whether the current slot differed from the
  stored one, and at boot seedSystemClock() installs the last known time,
  which is usually behind - so the computed slot was often \*earlier\* than
  the slot the stored forecast already covered, and "different" read as
  "due". It now fetches only when the slot is genuinely later, which is
  the only direction that can mean a refresh is owed. A clock correction
  that moves time backwards now costs at worst a delayed refresh instead
  of an immediate pointless one.

## 4.37 - 2026-09-09

- The forecast survives deep sleep, so waking no longer means switching the
  Wi-Fi on. The refresh schedule was already right - fetch only when the
  clock crosses into a new slot - but two things defeated it.
  The reading and the slot it belonged to lived only in RAM, so deep sleep
  reset weatherLastSlotEpoch to zero, every slot looked new on waking, and
  the remote fetched a forecast it had already had. And the config loader
  set weatherFetchWanted unconditionally, so every boot, every reload and
  every WebConfig sync demanded a fresh one regardless of the schedule.
  The reading is now kept in NVS and restored at boot, and a fetch is only
  requested when there is nothing to show. Wi-Fi comes up for the weather
  when a slot is genuinely due and at no other time.
- NVS rather than RTC memory deliberately: RTC memory would cover deep
  sleep but not a power cycle or a crash reboot, which lose the forecast
  just as effectively. A fetch writes at most once per slot - twenty-four
  times a day at the shortest interval, once at the longest.
- The stored latitude and longitude are checked against the configured
  ones, so a cached forecast is discarded if the location has changed
  rather than shown for somewhere the remote no longer is.

## 4.36 - 2026-09-09

- Narrows 4.35's channel sweep back to standalone, because widening it was
  wrong. The reasoning was that an unassociated station pins nothing, so
  the sweep was safe there. Measured on hardware it is useless there: an
  unassociated station is usually scanning and hops away from each channel
  the sweep sets before the send can land, so it tried all thirteen and
  reported
    ESP-NOW: no dock answered on any channel (swept 1-13), staying on 1
  about a dock that was on channel 8 and answered normally seconds later -
  having spent close to a second doing it, on every failed send.
  Standalone is the one state where this code owns the radio and a channel
  it sets holds. A stale remembered channel in any other state is repaired
  by the association itself, which 4.34 made authoritative.

## 4.35 - 2026-09-09

- Stops the remote transmitting on the wrong channel while its station is
  up but not associated. "The network stack is active" was being taken to
  mean the channel was spoken for, so ESP-NOW rode whatever the radio
  happened to be on - channel 1 by default - with the dock, the router and
  everything else on 8:
    ESP-NOW: link up in 1 ms (on the station, channel 1)
    ESP-NOW: send failed after 3 attempts   (x4)
  Only an association pins a channel. Until one exists the radio is now
  pointed at the remembered dock channel instead. It deliberately does not
  take the standalone path to do that, because that path's
  WiFi.disconnect() would abort the association attempt usually in
  progress; a successful association moves the channel itself anyway.
- The channel recovery sweep runs in that state too. It was gated on this
  code having brought the radio up itself, so a stale remembered channel
  could never be repaired while the network stack happened to be up - even
  with no association to protect.

## 4.34 - 2026-09-09

- Stops the remote dragging the dock across channels while its own Wi-Fi is
  still settling. Captured on one boot:
    ESP-NOW: ready on channel 1 (asked for 1, radio reports 1)
    ESP-NOW: send failed after 3 attempts   (x4)
    Dock: remote says it is on channel 6, we are on 8 - following
    Dock: remote says it is on channel 8, we are on 6 - following
  with the access point and the dock both on 8 throughout.
  Two causes, both here. The keepalive ping states the remote's channel and
  the dock believes it, but that byte was the radio's instantaneous
  channel - which hops while the station associates - so the dock chased
  each intermediate value and was left on a channel the remote had already
  left. It now states a channel only when the remote is settled on one:
  standalone, where this code chose it, or associated, where the router
  did. Otherwise it sends 0, which the dock reads as "no statement" and
  leaves its channel alone, exactly as an older dock treats the byte.
- startEspNow() also adopted and persisted whatever channel it read back
  when riding the station, including mid-connect. That is how a 1 got into
  NVS on a network running on 8, and standalone bring-ups then used it. It
  now only adopts once the station is actually associated.

## 4.33 - 2026-09-09

- Fixes the remote losing its dock pairing after a reboot. WebConfig parses
  runtime.json into its own model and rebuilds the upload from it, so any
  key it does not model is dropped on sync - and it does not model
  espNowDevices. Every sync therefore removed the pairing from the file.
  Nothing appeared wrong at the time, because loadRuntimeModel() only
  replaces the paired list when the incoming config actually carries the
  key, so the docks stayed paired in RAM and carried on working. The loss
  only surfaced at the next boot, reading the list back from a file that no
  longer held it - which is why it looked like a reboot problem rather than
  a sync problem.
  After a sync reload the firmware now rewrites its own settings block from
  live state, which puts espNowDevices - and anything else the firmware
  owns and WebConfig does not model - straight back into the file.

## 4.32 - 2026-09-09

- Fixes the remote crashing after a few commands sent from WebConfig. The
  panic was heap corruption, reported from somewhere entirely innocent:
    CORRUPT HEAP: Bad head at 0x3c3849a4. Expected 0xabba1234 got 0x3c280014
    assert failed: multi_heap_free multi_heap_poisoning.c:279 (head != NULL)
    Backtrace: ... lv_mem_free / lv_mem_buf_free_all / _lv_disp_refr_timer
                   / lv_timer_handler / loop()
  which is LVGL freeing its own scratch buffers during a display refresh -
  the victim, not the culprit.
  The culprit was flashCommandFeedback() and flashEspNowCommandFeedback().
  Both changed a style and then called lv_refr_now(), a synchronous
  full-screen repaint, from wherever the send happened to originate. From a
  keypress that is the Arduino loop and is fine. From WebConfig it is the
  HTTP task on core 0, running at the same time as lv_timer_handler() on
  core 1 - two tasks inside LVGL at once, which it is not built for, and
  its buffer allocator was what gave way. The rule this broke is already
  written down beside serviceUiDuringLongHttpTransfer(): LVGL, touch and
  keypad belong exclusively to the loop on core 1.
  Both functions now only record that the pill should flash. The style
  change and the redraw happen in their service functions, which run on the
  loop, so no task but that one ever enters LVGL. The cost is one loop
  iteration of latency, which is not perceptible - and the redraw is still
  skipped when the pill is already lit, so held repeats are unaffected.

## 4.31 - 2026-09-09

- Reports firmware and reachability for every paired dock, not just the
  first. A second dock could never say anything about itself: its info
  reply was discarded because the handler compared the sender against
  espNowDevices[0], and the ping that prompts a reply was only ever sent to
  espNowDevices[0] either. It appeared on the list as a name and nothing
  more.
- "In range" now means the dock actually answered. Each paired device
  carries its own version and last-seen time, set from that dock's own
  reply, so a dock that is unplugged or out of range is distinguishable
  from one that is merely paired - which the WebConfig status panel needs
  to colour them differently.
- /api/espnow/devices takes a probe argument. The ESP-NOW radio is off
  almost all the time, so a last-seen time would otherwise be minutes stale
  whenever WebConfig asked and a working dock would be reported as out of
  range. With probe set, the remote brings the link up, pings every dock
  and waits for the replies, so the answer describes now.

## 4.30 - 2026-09-09

- Adds Kaseikyo, NEC42, Pioneer and RCA. These are the four protocols in
  the Flipper IR database that IRremote has no sender for, so neither the
  remote nor the dock could transmit any of them - 2,280 of the 169,910
  parsed buttons across the 14,551-remote database (Kaseikyo 1680, RCA 274,
  Pioneer 189, NEC42 137). With them the two firmwares cover every parsed
  protocol the database contains.
- They live in shared/openremote_ir_extra_protocols.h, compiled into both
  firmwares from one file rather than written twice. The remote hands the
  rendered timings to IrSender.sendRaw() and the dock hands them to RMT, so
  the two emitters cannot drift - which is exactly the failure that made an
  RF433 button come out of an infrared LED earlier in this sequence.
- Field packing was derived from the database, not assumed. Kaseikyo is the
  one worth recording: across all 1,680 of its buttons the command never
  exceeds 0x3FF (exactly the 10-bit data field), address bits 8..23 are
  always a vendor id (0x2002 Panasonic, 0x3254 Denon) and bits 24..25 only
  ever hold 0..3, the 2-bit id. The on-air layout and checksum then follow
  IRremote's ir_Kaseikyo.hpp so the frame matches what that library builds.
  Timings came from the database's own raw captures of each family - 400
  samples each, medians 3459/1729/432/1297 for Kaseikyo and
  8446/4207/526/1578 for Pioneer - rather than from memory.

## 4.29 - 2026-09-09

- An IR learn started from WebConfig now powers the receiver first. Display
  sleep cuts PIN_IR_VCC and calls IrReceiver.stop(), but leaves Wi-Fi up,
  so a learn against a remote whose screen had gone dark answered
  "listening" and then timed out every time with "No IR signal received
  within 12 seconds". The receiver had been unpowered throughout. Nothing
  in the reply or the log hinted at it, and the natural conclusion is that
  the transmitter is broken - which cost a real detour here, chasing a dock
  that was transmitting perfectly into a receiver that could not hear.
  The learn window also defers the idle timer now, so the remote cannot
  drop into deep sleep - and drop Wi-Fi - midway through it. The display is
  deliberately left asleep: learning from WebConfig has no reason to light
  the screen.

## 4.28 - 2026-09-08

- ESP-NOW now finds a dock that is on a different Wi-Fi channel instead of
  failing silently. espNowChannel is adopted from whatever channel this
  remote's own station is using, which is only correct while the remote and
  the dock are associated to the same access point. On a mesh they need not
  be: the dock reported channel 8 while the same SSID had roamed this
  remote onto channel 1, and from that moment every frame went out where
  nothing was listening. The symptom was indistinguishable from a dock that
  was out of range or switched off -
    ESP-NOW: send failed after 3 attempts
  - with nothing anywhere pointing at the channel.
  After a failed send the remote now sweeps channels 1-13, keeps the one
  the dock acknowledges on and persists it. Only when standalone: while
  riding the station the channel belongs to the Wi-Fi association and
  cannot be retuned without dropping the connection.

## 4.27 - 2026-09-08

- An RF433 button was coming out of the dock's infrared LED. With both
  boards captured on one clock the dock said exactly that:
    Dock: IR command from A4:CB:8F:E8:8A:D4 - RAW, 120 timing(s), 38 kHz
    Dock: IR sent in 147.19 ms (signal is 136.62 ms, 38 kHz)
  The frame arrived intact - all 120 timings, 4.26's fix working - but with
  transport IR, so the CC1101 was never involved.
  The command had never become kind ESPNOW in the first place. The parser
  resolved the target dock's MAC to an index in the paired-device list at
  \*parse\* time, and if that lookup failed the command was deliberately left
  as ordinary RAW IR. It then fell through to relayIrToDock(), which forces
  the transport to IR. Re-pairing a dock after the config was parsed was
  enough to trigger it, and nothing in any log said so - every line
  reported a completely successful send.
- The command now carries the dock's MAC and resolves it to an index at
  send time, so re-pairing a dock no longer requires a re-sync to make its
  buttons work.
- An RF433 command is now always dock-routed regardless of whether that
  dock is paired at that instant. The old "fall back to local IR rather
  than leave a dead button" rule is right for a dock-routed \*infrared\*
  command, which the remote's own emitter can stand in for. There is
  nothing to stand in for with RF433: 433MHz edge timings cannot come out
  of an infrared LED, and doing it silently hid the real problem. An
  unpaired target now says so:
    ESP-NOW: command targets 40:4C:CA:F9:EF:54, which is not currently
    paired (0 dock(s) paired)

## 4.26 - 2026-09-08

- Fixes the real reason a learned RF433 command could never be sent, which
  4.25 got close to but missed. The remote's own serial said it outright
  once the request was made with the log open:
    ESP-NOW: command has no IR data to send
  ESP-NOW is a routing overlay: a learned code is decoded into RAW timings
  exactly like a local command, and then kind is overwritten with ESPNOW so
  transmitIrCommand() routes it to the dock. That overwrite threw away the
  only record of which decode had happened - and buildEspNowPayload() tests
  kind against RAW and PARSED, so by then it matched neither and refused
  every ESP-NOW command outright. No RF433 command has ever been
  transmittable; the code path was broken from the day it was written. (IR
  through a dock was unaffected because irRoute uses relayIrToDock(), a
  different function entirely.)
  DeviceCommand now carries espNowEncoding, recorded at parse time before
  kind is overwritten, and buildEspNowPayload() reads that instead.
- 4.25's header-size fix is still required, not superseded: the captured
  code in question is exactly 120 timings, which the old 35-byte header
  would have rejected as too large the moment this bug stopped hiding it.

## 4.25 - 2026-09-08

- Fixes a learned RF433 command being impossible to send: pressing it did
  nothing and testing it from WebConfig came back "This command cannot be
  transmitted by the installed firmware". The dock's serial showed no RF
  activity at all because no frame ever left the remote.
  The cause was two different header sizes on the same 250-byte ESP-NOW
  budget. The dock's learn reply carries a 7-byte header, so it could
  capture and return up to (250-7)/2 = 121 timings. The command frame going
  the other way carried a 35-byte header, so it could only hold
  (250-35)/2 = 107. Any capture landing in the 108..121 band - which is
  where an ordinary 433MHz remote's burst falls - was learned, stored,
  synced and displayed perfectly, and then refused by buildEspNowPayload()
  as too large every single time it was pressed.
  Twenty-five of those 35 bytes (address, command, sonyBits, protocol) are
  PARSED-only fields that mean nothing to a raw timing list. They have been
  moved to the end of EspNowCommandHeader and are no longer transmitted for
  a RAW frame, which lifts the command ceiling to (250-10)/2 = 120. The
  dock's RF_SEND_MAX is pinned to that same number, so anything that can be
  learned can always be sent. Requires dock firmware 1.40.

## 4.24 - 2026-09-08

- RF433 learning no longer refuses with "ESP-NOW is disabled, or Wi-Fi
  station isn't available right now" on a perfectly healthy dock.
  startRfLearn() tested espNowRadioActive and gave up if it was false, but
  the radio is off almost all of the time by design - it drops a couple of
  seconds after each use - so the check failed on nearly every attempt.
  It now calls ensureEspNowLink() and brings the radio up, which is what
  every other path already did. The identical mistake was fixed in
  sendEspNowCommand() a while back and its comment says so; this function
  was simply never brought along.
- The dock now tells the remote whether a CC1101 actually answered on its
  SPI pins, and learning refuses immediately and says so when one has not.
  Before, a dock with no radio fitted accepted the request and the window
  timed out with "No usable RF433 signal was captured. Try again." - which
  blames the user's remote control for missing hardware.
- The dock's ten-second status line reported rf=on from the RF \*setting\*
  while no chip was present. It now distinguishes them: on+chip,
  on/NO-CHIP, off(setting) or not-built.

## 4.23 - 2026-09-08

- A second dock now receives commands too. relayIrToDock() addressed
  espNowDevices[0] and nothing else, so pairing a second dock got you a
  device that pinged, updated and renamed perfectly and never transmitted
  anything - which looks like a broken dock rather than a remote sending
  to one address. Every paired dock is sent the command, and the send
  counts as successful if any of them took it.
- Added Ping to the paired dock list. It blinks that dock's LED rapidly
  for five seconds, which is how you tell two identical docks apart when
  one is behind a cabinet door. The dock does it from its state machine
  rather than with delay(), so ESP-NOW, MQTT and the Home Assistant
  socket keep running while it blinks.
- "Tap anywhere else to close" now does. The dock list is a child object
  covering most of the overlay and, like every LVGL object, it was
  clickable by default and swallowed the press - so only the strip of
  overlay left visible around it responded, which happened to be the
  band the hint text sits in. The list and its cards no longer take
  clicks; the buttons on them still do.

## 4.22 - 2026-09-08

- The show/hide eye on the Wi-Fi password field now survives shift and the
  symbols key as well. 4.21 kept the typed text across the rebuild those
  keys cause but not the reveal state, so the moment you reached for a
  capital the password went back to dots - which is exactly when you most
  want to see what you have typed.
- Same cause as the text: the page is rebuilt to redraw the keyboard, and
  the field and its eye are built fresh from defaults. The reveal state is
  now held beside the draft and applied to both the field and the glyph.
  Cleared with the draft on Join, Cancel and a change of network, so a
  password is never left showing on a later attempt.

## 4.21 - 2026-09-08

- Widgets can go on the Activities landing page. Requested by
  NightHawk_FPV, who wanted the weather and battery without first opening
  an activity - which is the screen the remote actually sits on.
- That page is not a designed layout like the others: it draws one slider
  per activity, in order, and only ever read its item list to pick up each
  activity's boundary-box setting. It now reads widget placements from the
  same list, and the sliders flow around them - a widget covering rows two
  and three pushes the activities that follow down to row four, which is
  what the designer shows.
- Typing a Wi-Fi password with both cases no longer loses what you typed.
  Shift and the symbols key rebuild the whole settings page to redraw the
  keyboard, which destroyed the text area and created an empty one, so
  every character entered before the first shift vanished. Reported by
  KlausMu, who could not enter a mixed-case password at all - which is
  most passwords.
- The text now lives in a draft the page owns rather than only inside the
  LVGL widget, and is restored whenever the field is rebuilt. The dock
  rename field already worked this way, which is why it never showed the
  bug; the Wi-Fi field was the one that did not.
- The draft is cleared on Join, on Cancel and on leaving the Wi-Fi pages,
  so a password is never carried into a later attempt at a different
  network.

## 4.20 - 2026-09-07

- Home Assistant tiles show live state without a dock too. 4.19 only ever
  populated them through the dock's WebSocket, so a remote with the relay
  switched off - or with no dock at all - showed "--" forever while the
  MQTT tiles beside them updated perfectly. That was an inconsistency,
  not a decision: MQTT already had a direct path and Home Assistant
  simply did not.
- Direct state is polled over REST while the screen is awake, one entity
  every two and a half seconds, round-robin. A tile the user is looking
  at is right within a few seconds, and nothing polls at all once the
  screen sleeps.
- After a direct call the entity it acted on is polled immediately, so
  pressing On updates that tile at once rather than at the next slot in
  the rotation.
- The two paths are genuinely different and the settings page now says
  which is which rather than implying the dock is required. Through the
  dock, state arrives the instant Home Assistant reports it and keeps
  arriving while the remote sleeps. Direct, it is only current while the
  screen is on and costs Wi-Fi to keep there - which is the same trade
  the MQTT switch makes.

## 4.19 - 2026-09-07

- Home Assistant tiles now show live state. A light's tile reads "on" or
  "off" from the server rather than assuming the last press worked, the
  same way an MQTT tile already read its state topic.
- The dock holds a Home Assistant WebSocket open and subscribes with
  subscribe_trigger, which filters server-side. Subscribing to every
  state_changed event in a house and discarding almost all of it would
  spend the C3's RAM and the airtime on entities nobody put on a page.
- Current values are primed over REST, one entity at a time, rather than
  with get_states on the socket - that would return the whole house in a
  single frame, which is exactly what a C3 cannot hold.
- The state cache is now shared. An MQTT topic and an entity id are both
  unique names for "the thing this tile is about", so one cache serves
  both and the tile drawing code never has to know which integration
  filled it in.
- The dock needed a partition table to fit this. The Arduino default for
  a 4MB board spends 1.5MB on a SPIFFS partition the dock has never used
  - it has no filesystem, every setting is in NVS - which left the image
  at 98.2% of a 1.25MB app slot. Reclaiming it gives two 1.87MB slots and
  takes the same image to 65.5%. nvs and otadata keep their old offsets,
  so a reflashed dock keeps its pairing and credentials, but the change
  itself needs one USB flash: a dock on the old layout has slots too
  small to receive it over the air.

## 4.18 - 2026-09-07

- Added Home Assistant as a device transport, alongside Homebridge, MQTT,
  IR, Bluetooth and ESP-NOW. WebConfig reads the entity list from the
  server and the user ticks what they want, so a light arrives already
  knowing it is light.lounge and that turning it on is light.turn_on -
  the same convenience the Homebridge importer gives, against a different
  hub.
- This is what MQTT deliberately is not. MQTT is a noticeboard: it moves
  a topic and a payload and understands neither. Home Assistant knows
  what an entity is, so it can be browsed. Both are here because they
  answer different questions, and neither is built on the other.
- Discovery streams and filters /api/states rather than buffering it. A
  house with a few hundred entities returns far more than the remote's
  free heap, and 4.10 already learned that lesson painfully with the
  Homebridge accessory list - the response came back truncated and looked
  exactly like "some of my devices are missing".
- The long-lived access token is a JWT of around 180 characters, which
  does not fit one 250-byte ESP-NOW frame beside a URL. It is sent to the
  dock in numbered chunks and reassembled there.
- Calls go through the dock by default, for the same reason Homebridge
  and MQTT do: the dock is mains powered and already associated, so a
  press is an ESP-NOW burst rather than a Wi-Fi association.

## 4.17 - 2026-09-07

- Added MQTT, as a device transport beside IR, Bluetooth, Homebridge and
  ESP-NOW rather than as a mode of its own. A command carries a topic and
  a payload and publishes them; that is all the original OMOTE firmware
  ever did with MQTT, and it is the piece that reaches hardware Homebridge
  cannot see - a bare ESP32, a Tasmota plug, an MQTT-native doorbell.
- Unlike OMOTE the broker is configured in WebConfig rather than compiled
  into secrets.h, so it can be changed without a rebuild and travels in
  backups like everything else.
- A command can also name a state topic. The dock subscribes to it and
  pushes changes to the remote, so a tile can read "Garage / OPEN" from
  the broker instead of assuming what it last sent worked.
- Publishing goes through the dock by default, and this matters more than
  it did for Homebridge. OMOTE holds Wi-Fi up permanently, which a mains
  powered board can afford; this remote keeps its radio off, so a direct
  publish has to associate first and a button would sit for seconds doing
  nothing. Through the dock a press is an ESP-NOW burst and the dock,
  which is already holding a broker session open, publishes immediately.
  Direct publishing still works when no dock is paired.
- Topic and payload are heap strings rather than fixed arrays in
  DeviceCommand, because 12 devices times 200 commands would have spent
  about 300KB of PSRAM on fields that are empty for every IR button.

## 4.16 - 2026-09-07

- The weather widget draws a coloured icon. WebConfig had shown one all
  along, from an inline SVG in the designer, but the firmware drew no
  icon at all - so the designer promised something the LCD never had.
- Ten icons, chosen from the WMO code the forecast already carries:
  clear, mainly clear, partly cloudy, overcast, fog, drizzle, rain,
  showers, snow and thunderstorm, plus a fallback for an unrecognised
  code.
- Built from plain LVGL objects - discs, rounded bars and a stepped
  staircase for the lightning - rather than from bitmaps. Nothing has to
  be shipped to the SD card or kept in step with a sync, they cost no
  flash, and the same fractional geometry serves both the 40px tile icon
  and the 72px one on the expanded page.
- The geometry was drawn in a browser first, at both sizes, because a
  first attempt at the lightning bolt from three centred rectangles came
  out as a plus sign and nothing about the source would have said so.

## 4.15 - 2026-09-07

- Actually stopped the duplicate forecast fetch on boot. 4.14 aimed at
  the wrong thing: it assumed the clock was unset until NTP landed, so
  the boot fetch could not record which slot it belonged to. It is not
  unset - seedSystemClock() puts the last manual time (or a fixed
  default) in place during startup precisely so nothing has to cope with
  an epoch of zero. The boot fetch therefore did record a slot, computed
  from that seeded and quite wrong time, and NTP then moved the clock to
  a different slot and the fetch ran again exactly as before.
- Now decided on the monotonic millisecond clock instead: if a valid
  reading was taken within the last ten minutes, whatever slot we find
  ourselves in is treated as already served. Ten minutes settles a clock
  correction arriving seconds after a fetch, and is far short of the one
  hour minimum refresh interval, so it cannot swallow a scheduled slot.
- Both 4.14 and this were found the same way: flash it, reset it, read
  the serial log, count the "Weather:" lines. 4.14 changed the log not at
  all, which is what said the reasoning behind it was wrong rather than
  merely incomplete.

## 4.14 - 2026-09-07

- The weather widget no longer fetches the same forecast twice on every
  boot. The boot fetch runs before NTP has finished, so there is no clock
  to record which refresh slot it belonged to; when the time then arrived
  a moment later the slot looked unvisited and the whole request ran
  again. A reading taken seconds ago is still the current one, so if a
  valid reading younger than the refresh interval already exists when the
  clock first becomes usable, the slot is simply adopted instead.
- Found by reading the serial log after 4.13 rather than from a report:
  two identical "Weather:" lines a second apart, either side of "NTP:
  time updated".

## 4.13 - 2026-09-07

- The weather widget now gets its forecast. 4.12 fixed the radio and the
  schedule and the request genuinely succeeded - TLS, HTTP 200, and a
  JSON parse that returned Ok - yet every attempt still logged "the
  forecast carried no current temperature".
- Open-Meteo replies with Transfer-Encoding: chunked and no
  Content-Length, and HTTPClient::getStream() hands back the raw socket
  without removing the chunk framing. ArduinoJson was therefore reading
  "231\r\n{\"latitude\"..." - it parsed the chunk length 231 as a
  complete JSON number, stopped, and reported success. The filter then
  discarded that number because it expected an object, leaving a null
  document that had no "current" in it. Nothing on the failure path was
  lying; every layer did exactly what it was asked.
- The body is read with getString(), which de-chunks, and parsed from
  there. Note this is the opposite of the 4.10 change to Homebridge
  discovery, and deliberately so: that response is hundreds of kilobytes
  against ~135KB of free heap and must be streamed, while a forecast is
  about 560 bytes and buffering it costs nothing. The deciding factor is
  the size of the reply, not a rule about which call to prefer.
- The response length is logged, so a truncated or empty reply is
  distinguishable from a well-formed one that lacks the field.

## 4.12 - 2026-09-07

- Fixed a widget drawing on top of the tile beside it. A widget is three
  columns wide, so it can only begin a row, but the slot number WebConfig
  stored was a plain running total: four single tiles then a widget gave
  the widget slot 4, and slot 4 is row 1 column 1 - the same row as the
  button at slot 3. The designer looked correct throughout because CSS
  grid will not split a three-column item across two rows and silently
  moved it down, so the picture and the number disagreed. WebConfig 2.62
  rounds a full-width item up to the next row, and this build rounds any
  unaligned widget or activity slot up as well, so a config synced by an
  older WebConfig draws correctly without being re-synced.
- Widget text no longer wraps onto a second line. The labels are given a
  one-line height, which is what LV_LABEL_LONG_DOT needs before it will
  shorten anything - without it the label simply grew taller and a long
  place name ran into the row underneath.
- The weather widget now actually fetches. It only ever ran when Wi-Fi
  happened to already be connected, and on a battery remote it never is,
  so the tile sat on "Waiting for Wi-Fi" indefinitely. It now brings the
  radio up briefly by itself and drops it again afterwards, the same way
  the daily clock sync does.
- Added a refresh interval: 1, 2, 4, 6, 12 or 24 hours, counted from 2am,
  so 24 hours means once at 2am and 6 hours means 2am, 8am, 2pm and 8pm.
  Every choice divides 24, so the times are the same every day.
- The forecast is also fetched immediately on a sync from WebConfig,
  which is the one moment the radio is certainly already up.
- Location names are stored as town and country. The full name still
  shows in WebConfig, but "Canberra, Australian Capital Territory,
  Australia" has nowhere to go on a 224px tile.

## 4.11 - 2026-09-07

- Added widgets: live tiles that occupy three grid columns and two rows on
  an activity or device page, added from WebConfig's Screen designer.
  Weather, Battery and Media ship in this build.
- Tapping a widget expands it to fill the screen and tapping it again
  shrinks it back. The expanded layout is built once at its final size and
  only the container's geometry is animated, so the growth costs one
  layout pass rather than one per frame - which matters at 240x320 on a
  single SPI bus.
- The Media widget resolves its player from the page it sits on rather
  than from its own configuration, so the same widget reports a Chromecast
  on one device page and something else on another. This build renders the
  full face - artwork, title, source, progress - from a NowPlaying record
  that no provider fills in yet; the Cast client that populates it is the
  next piece of work and is deliberately not part of this release.
- Weather is fetched from Open-Meteo using coordinates WebConfig resolved
  at setup time, so the remote never has to geocode. Refreshed at most
  every fifteen minutes and only while the screen is awake.
- Widget settings ride in runtime.json and are covered by backup/restore.
  A backup written before this build has no widgets section; restoring one
  leaves the current widget settings alone rather than failing.

## 4.10 - 2026-09-06

- Homebridge discovery no longer loses accessories on a large setup. It
  buffered the whole accessory list into a heap String with getString(),
  and a house with around sixty services and their full characteristics
  runs to hundreds of kilobytes against roughly 135KB of free heap. The
  list came back cut short, so the entries at the start were all present
  and the later ones simply absent - which reads as "some of my devices are
  missing" and looks nothing like a memory limit.
- The list is now parsed straight off the socket. ArduinoJson reads from
  the stream and builds into PSRAM, so nothing has to hold the whole reply
  at once, and a filter discards every field discovery does not use while
  parsing rather than afterwards.
- Worth recording: the 40-accessory cap removed in 4.09 was NOT this. That
  cap was real and would have bitten a larger setup, but 16 accessories
  were being found, nowhere near it. The screenshot of the Homebridge page
  is what showed the discovered ones were all from the beginning of the
  list - the ordering, not the count, was the clue.

## 4.09 - 2026-09-06

- Homebridge discovery no longer stops at 40 accessories. The cap was
  arbitrary - it matched no storage or protocol limit, and
  MAX_DEVICE_COMMANDS has been 200 for a long time - and it stopped
  silently, so a large Homebridge setup showed part of its list with
  nothing to say why. Raised to 200, and the response now reports when it
  truncates rather than simply ending.
- The reply also carries how many services Homebridge returned and how many
  were skipped as read-only. Sensors have nothing this remote can send, so
  they are correctly not offered, but "some of my devices are missing" and
  "those devices cannot be controlled" look identical from the UI. Now the
  count says which.
- Discovery logs the same three numbers to serial.
- A non-string entry in a characteristic's perms array no longer reaches
  strcmp() as a null pointer. Malformed data from Homebridge should not
  take the remote down mid-discovery.

## 4.08 - 2026-09-06

- /api/homebridge/status now reports passwordSaved, so WebConfig can tell
  the user their Homebridge password is already stored and does not need
  typing again to add another accessory.
- The password itself is still never sent back to the browser, and nothing
  about how discovery works has changed: it has always treated an empty
  password as "use the saved one". WebConfig simply had no way to know that
  was on offer, so it asked again every time - the field even clears itself
  after a successful connect, which made a saved password look absent.

## 4.07 - 2026-09-06

- The dock's Wi-Fi and Homebridge credentials are re-sent when they are
  needed, instead of only once when the switch was turned on. Pushing on
  that transition alone meant a dock that was on older firmware, asleep, or
  out of range at that moment never received them - and flipping the switch
  again did nothing, because the remote believed it had already sent them.
  There was no way out of that state from the UI.
- Two triggers now. A dock reporting a firmware version it had not reported
  before may have rebooted or been reflashed, so its credentials cannot be
  assumed and are pushed again. And a command that fails with the dock
  saying it has no Homebridge details or is not on Wi-Fi is treated as
  proof they never landed: the remote pushes them, waits for the dock to
  join, and retries the command once.
- Both are queued and run from loop(), never from the receive callback,
  which runs on the Wi-Fi task.

## 4.06 - 2026-09-06

- Holds the ESP-NOW radio while a Homebridge command is waiting on the
  dock's reply. That reply arrives over this radio, so releasing it
  mid-wait would lose the verdict and report a failure for a command that
  had actually succeeded. It happened to be safe already because the sender
  blocks loop() and the release therefore never ran - but relying on that
  is the kind of accident that breaks the moment the wait stops blocking.
  Now stated explicitly, in both the hold-expiry check and
  releaseEspNowLink() itself.

## 4.05 - 2026-09-06

- Homebridge commands can now be sent through a paired dock instead of by
  this remote, chosen by a "Homebridge via dock" switch on the Dock page in
  both menu styles and in WebConfig. Off by default.
- The point is what the dock is: mains powered, so it holds its Wi-Fi
  association open and issues the command immediately. This remote has to
  power a radio and join the network first, which costs seconds every time.
  Toggle and step gain most - those read the current value before writing
  it, so it is two round trips on a warm connection rather than an
  association plus two on a cold one.
- The remote pushes the Wi-Fi profile it is using and the Homebridge
  address, username and password to the dock as two ESP-NOW frames, because
  the pair does not fit in one. Pushed whenever the switch is turned on
  rather than only at pairing, so a dock that was asleep, re-paired or
  reflashed is not left holding stale credentials with no way to say so.
  The dock logs in and manages its own token; no token is ever sent.
- The command waits for the dock's verdict rather than being fired and
  forgotten, because the caller's return value drives the UI, and a
  Homebridge command that silently did nothing is worse than one that
  reports a failure. Six seconds, which only matters when something is
  genuinely wrong.
- Everything falls back cleanly. The switch only takes effect with a dock
  actually paired, and with it off - or the dock unpaired - the remote's own
  path runs exactly as before.

## 4.04 - 2026-09-04

- The ST-7789 bus is locked to 20MHz, not merely defaulted to it.
  Confirmed on real hardware: at 27MHz and at 40MHz that panel corrupts
  into bands of noise and stops responding. The ILI9341 panels are
  unaffected and keep every clock option they had.
- The lock is applied where the bus is actually started, through a new
  effectiveLcdBusHz(), rather than by writing the preference when the
  module is chosen. A write would miss the cases that matter - a value
  already in NVS from an ILI9341, or a backup restored later - and those
  are exactly the ones that would hand an ST7789 a 40MHz bus. The user's
  own choice stays saved and returns intact on a panel that can use it.
- The LCD Clock row is hidden entirely when ST-7789 is selected, in both
  menu styles, rather than shown as a control that cannot do anything. The
  Omote card shrinks by that row and its divider goes with it, so no gap or
  stray line is left behind.
- lcdFreqDropdownEvent() also refuses a value above 20MHz on an ST-7789.
  The row is hidden, so this is only reachable by physical navigation or a
  stale screen - but a setting that makes the display unreadable until it
  is found again is worth blocking in more than one place.
- The default clock everywhere is now 20MHz instead of 40, including the
  compiled-in bus value used before any preference is read and the
  factory-reset path. A fresh flash comes up at a speed every supported
  panel tolerates; an ILI9341 can still be raised to 40 and will keep it.
- The boot log reports the clock actually in use and says when it has been
  held down for the ST-7789.

## 4.03 - 2026-09-04

- Adds "ST-7789" as a third Display Module, with a real LovyanGFX
  Panel_ST7789 behind it. Until now an ST7789 panel could only be driven by
  picking "BuyDisplay", which changes no driver at all - it merely forced
  colour inversion on. Those panels came up only under Arduino_GFX, whose
  ILI9341 init is loose enough that an ST7789 tolerates it, so anyone
  fitting one had to give up LovyanGFX and the frame rate that goes with
  it. LovyanGFX's ILI9341 init is stricter and would not start them at all.
- offset_rotation is 0 for the ST7789 where the ILI9341 uses 2. That is a
  property of the controller, not of this board: upstream OMOTE also uses 2
  for its ILI9341, and the known-working ST7789 port of the same Rev 5
  hardware changes precisely this field to 0. Copying the ILI9341's value
  would have landed the image rotated.
- Choosing ST-7789 also writes a 20MHz bus default. The ILI9341 runs at
  40MHz; the working ST7789 port uses 20, and a panel that does not come up
  is worse than one at half the clock. LCD Clock still overrides it, and the
  write only happens if the current setting is faster.
- Both panels are configured in the same class and one is chosen at boot by
  selectPanel(), called before setBusFrequency()/init() because LovyanGFX
  binds the panel when the bus starts. Both derive from Panel_LCD, so the
  existing 8-bit parallel bus drives either - nothing about the wiring
  changes.
- Invert Colours is now its own switch, next to Display Module in both menu
  styles. The module dropdown no longer writes it. That coupling existed to
  cancel out the wrong driver's colours on a BuyDisplay panel; with a real
  ST7789 driver the compensation is wrong, and a dropdown silently changing
  a setting the user can also change themselves meant the two disagreed.
- Removed the Split Line switch and the five saved-row-position dropdowns
  from the Debug page in both menu styles. Row calibration is long settled
  and the saved values still drive the layout - only the controls are gone.
  The now-unreachable makeDebugRowDropdown() went with them.
- The boot log names the module and says when the ST7789 driver is actually
  in use, so a wrong pairing is visible rather than inferred from colours.

## 4.02 - 2026-09-02

- Reports why the chunk retry is not firing. In the last capture exactly one
  chunk went out and nothing was resent for fifteen seconds, when the data
  phase should retry every 400ms and give up after eight. dockOtaLastSendMs
  has only three writers and all of them log, so either the timer check is
  not being reached or "now" is stale - and "now" is millis() taken once at
  the top of loop(), so one long iteration would explain it exactly. This
  logs the wait once a second with loop()'s own lag measured separately,
  which tells the two apart instead of guessing again.
- Diagnostics only. The matching dock fix is in 1.28: the dock was refusing
  any frame that arrived while a handler was still running, and its
  acceptance ack is sent from inside that handler - so the remote's reply,
  arriving a millisecond later, landed in exactly that gap.

## 4.01 - 2026-09-02

- Fixes the ring staying blue and the dock's LED staying lit indefinitely
  after WebConfig is closed. Removing the QR page hold in 3.98 was not
  enough because this is a different fault, and the link log said so
  plainly: "active=yes ... holdMsLeft=-8002". The hold had expired eight
  seconds earlier and nothing was allowed to act on it.
- Four sites tested dockOtaState != DOCK_OTA_IDLE to mean "a transfer is
  running". DONE and FAILED are terminal states, not running ones, and
  dockOtaFail() leaves DOCK_OTA_FAILED set until the next attempt - so after
  any failed dock update the radio could never be released and the keepalive
  pings never stopped. Every dock update failure left the link pinned on
  permanently, which is why this appeared exactly when it did.
- They now use dockOtaBusy(), true only for BEGIN, DATA and END. A running
  transfer still holds the radio for as long as it runs, which is the case
  the guard was written for.

## 4.00 - 2026-09-02

- Fixes the dock firmware update. The remote log finally named it: "Dock
  update: ack seq=0 status=5 while in state 1".
- Status 5 is OTA_ACK_STALLED, which the dock has sent since 1.19 when it
  gives up waiting - and which was never added to this side. The remote
  therefore did not recognise it, fell past all four error codes it did
  know, and treated an ABORT as an ACCEPTANCE. It then moved to sending
  data at a dock that was still erasing its firmware slot, spent its whole
  retry budget on chunks nobody was listening for, and reported the dock as
  unresponsive.
- Which made it self-perpetuating, and explains why it survived so many
  attempts: every failure ended with the dock sending status 5, and that
  abort was still in flight when the next attempt began, so each run primed
  the next to fail in exactly the same way. Both ends looked correct in
  isolation the whole time.
- Three changes. The status is now defined and handled here. Any status this
  firmware does not recognise is a failure rather than a silent success -
  a protocol the two ends disagree about must stop, not guess. And a new
  transfer discards any ack left over from the last one, since without a
  transfer id a stale abort is indistinguishable from a fresh reply.

## 3.99 - 2026-09-02

- Logs what the remote does with the dock's acceptance ack, and any SD seek
  or read failure in the chunk sender. Diagnostics only, no behaviour
  change.
- Dock 1.26's counters ruled out everything on that side: "0 frame(s) heard
  from the remote, 0 OTA frame(s) dropped as busy". Nothing at all arrives
  after the begin, so the dock's busy gate is innocent and the dock is
  behaving correctly throughout - it hears the begin, erases app1, sends
  its acceptance and waits. It also hears no REPEATED begin frames, which
  means the remote did receive that acceptance and stopped resending. What
  the remote does next is now the only unobserved step in the exchange, and
  guessing at it has already cost more rounds than it deserves.

## 3.98 - 2026-09-02

- The two second release now applies everywhere, including after WebConfig.
  Resetting the remote restored it, which was the clue: a reset leaves the
  Wi-Fi QR page, and it was that page - still on screen after a WebConfig
  session - refreshing the hold on every pass and blocking the release
  outright. The link stayed up, so the ring stayed blue and the dock's LED
  stayed lit, until the remote was reset.
- The hold existed so that Send to Dock would find the radio already
  running. Holding the radio on for an entire WebConfig session to keep one
  button working was the wrong way round: dockOtaPrepare() now calls
  ensureEspNowLink() and brings the link up itself, exactly as every other
  sender in the firmware already does. The QR page hold and its release
  guard are both gone, and releaseEspNowLink() no longer needs its
  force-past-the-QR-page argument.
- Behaviour is now uniform: the radio comes up when something actually needs
  it and goes two seconds after the last use, whatever page the remote
  happens to be showing. A transfer, a pairing scan or an RF capture still
  holds it for as long as it runs.

## 3.97 - 2026-09-02

- Removes the WebConfig session hold added in 3.93. It kept the ring blue
  and the dock's LED lit indefinitely after a command, which is not what
  was wanted: a WebConfig page left open in a browser polls for status, so
  every poll refreshed the session and the radio never dropped at all.
  Asking for the link to stay up "while WebConfig is open" turned into
  "for as long as a tab exists somewhere", which is a different thing.
- The two second on-demand hold is back in charge, so after a command the
  ring stays blue for two seconds and then goes white as the radio is
  released - which also sends the link-down packet, putting the dock's LED
  out at the same moment. The roughly ten seconds the LED was staying lit
  was the dock's own nine second idle timeout, reached because with the
  radio never released no link-down packet was ever sent.
- The QR page hold is unchanged, and the power save fix from 3.93 stays:
  re-asserting WIFI_PS_NONE while the radio is up was a genuine bug fix and
  has nothing to do with how long the link is held.

## 3.96 - 2026-09-02

- The dock firmware chunk drops from 240 bytes to 160. This is the answer to
  the dock update failing, and 3.95's channel fix is what finally made it
  visible: with the dock provably on the same channel, linkUp yes and
  commands working, the begin frame still arrived and not one data chunk
  ever did.
- 240 plus the 10 byte header is exactly 250 - ESP_NOW_MAX_DATA_LEN, the
  very top of what ESP-NOW carries. At that size the frame was acknowledged
  by the receiving RADIO and then discarded by the receiving ESP-NOW STACK
  before any callback ran. sendEspNowWithRetry() saw a successful MAC ack
  and reported the chunk sent, so from this end it looked like a perfect
  send into silence - which is exactly why it survived so many rounds of
  looking somewhere else.
- The size was measured on this link, not guessed. A 5 byte ping, a 9 byte
  ack, a 20 byte OTA begin and a 179 byte raw IR command all cross reliably;
  only the 250 byte chunk never arrived. 160 + 10 = 170 sits inside
  everything proven to work, with margin.
- It costs about 35% more chunks - 6491 instead of 4327 - on a transfer that
  happens rarely. A slower update that finishes beats a faster one that
  cannot start.

## 3.95 - 2026-09-02

- The keepalive ping now carries the channel the remote is actually on.
  This is the fix for a dock that pairs, works, and then stops the moment
  WebConfig is opened.
- The cause, finally visible in a dock log taken across a pairing: the
  remote does not choose its channel. With Wi-Fi off it runs ESP-NOW
  standalone on the stored channel, and the instant the station associates
  it moves to whatever the router dictates. Opening WebConfig brings the
  station up, the remote moves, and the dock - which has no way to see that
  - stays where it was. Everything then behaves exactly as reported: paired
  and working, then dead, with a re-pair as the only cure.
- It also explains the pairing being wrong to begin with. The dock locked to
  "channel 7" while the remote was on 8, and earlier to 9, because it
  records whichever channel it happened to be sweeping when it heard the
  pair ack - and adjacent 2.4GHz channels overlap so heavily that it can
  hear the remote from one or two channels away. It was never measuring the
  remote's channel, only its own position when a frame leaked through.
- Stating the channel rather than inferring it fixes both, and needs no
  sweeping: the same leakage that caused the confusion is enough to deliver
  the correction. The ping is five bytes now instead of four, and an older
  dock reads the magic and ignores the rest.

## 3.94 - 2026-09-02

- Pings every 500ms instead of every 3 seconds while the dock link is
  unproven, dropping back to 3 seconds the moment it is acknowledged. A
  dock that has lost the channel sweeps the band looking for the remote,
  and it can only find one that transmits while it happens to be sitting on
  the right channel. At a three second ping the two coincide roughly once
  every two minutes; at half a second it is near certain within a single
  sweep. It costs nothing extra - the radio is already up whenever this
  runs - and it stops as soon as the link is proved.
- Worth recording plainly: a white ring is now a diagnosis, not a display
  bug. Since 3.91 the ring only goes blue on a genuine acknowledgement, so
  white with the QR page open means the remote truly cannot reach the dock.
  The dock's LED being dark at the same time says the same thing from the
  other end. Both were telling the truth.

## 3.93 - 2026-09-02

- Wi-Fi power save is re-asserted every second while the ESP-NOW radio is
  up, instead of once when it starts. This is very likely the dock update
  failure. WIFI_PS_NONE is applied in startEspNow(), but the station
  re-associating puts the Arduino default WIFI_PS_MIN_MODEM back, and a
  station in modem sleep parks its radio between beacons. Transmitting is
  unaffected - which is why commands went out and were MAC-acked normally -
  but anything the dock sent BACK during a nap was simply gone: the OTA
  acceptance ack, the data acks, an RF capture result. From the sending
  side it looks exactly like a dock that has stopped answering, which is
  what it was reported as.
- The dock link is now held for the whole WebConfig session rather than
  only while the LCD happens to be showing the QR page. The page is how you
  reach WebConfig; the browsing happens on a laptop, and the remote's screen
  is free to move on or go dark meanwhile - so the link was being dropped
  exactly when WebConfig was busiest. Any API reply refreshes the session,
  and it lasts a minute past the last one.
- A live WebConfig session now also outranks display sleep, alongside the
  transfers. The screen going dark says nothing about whether a browser
  elsewhere is still using the remote, so the ring and the dock's LED stay
  lit for as long as WebConfig is open, which is what was asked for.

## 3.92 - 2026-09-02

- The dock update's data chunks ignored esp_now_send()'s return value, so a
  send that never left the remote looked exactly like one the dock had
  failed to answer. The retry loop repeated it eight times, none of them
  went out, and the dock was reported as "stopped responding" to something
  it was never sent. The dock's own log showed this from the other side:
  begin received, transfer opened into app1, acceptance ack repeated, and
  then nothing arriving at all.
- Why data and not begin: a data frame is 250 bytes - the ESP-NOW maximum -
  against the begin frame's 20. It is the one that fails first when the
  send queue is full or heap is short, which during a WebConfig session it
  may well be, and it was the only send in the whole path whose result
  nobody looked at.
- All three OTA frames now go through sendEspNowWithRetry() like every other
  send, and a failure is logged with the reason and the free heap rather
  than being silently counted as sent.
- sendEspNowWithRetry() now waits 2ms before retrying a frame the driver
  refused outright. The usual cause is ESP_ERR_ESPNOW_NO_MEM - the internal
  send queue being full - which needs air time to drain, so retrying in the
  same microsecond simply got refused three times in a row.

## 3.91 - 2026-09-02

- Fixes the ring dropping out of blue moments after a press that plainly
  worked, properly this time. 3.90 changed what colour got painted; it did
  not ask why the wrong colour was being chosen, which is the actual fault
  and is a race.
- dockConnected() rested on dockLinkOnline, a single boolean flipped by
  whichever send callback fired last. sendEspNowWithRetry() abandons an
  attempt after 15ms and moves on, but the abandoned attempt's callback
  still arrives - and it still flipped the flag. So a late FAILED callback
  from an attempt already given up on cleared the link even though a LATER
  attempt had succeeded. Same press, same outcome, different callback
  order: sometimes blue held for the full two seconds, sometimes it fell
  away immediately.
- It now rests on two pieces of evidence that one stray callback cannot
  overturn: the radio is actually up, and a send has been acknowledged
  within a five second grace. A failure no longer erases a success that
  already happened. The grace sits comfortably above the two second hold,
  so it can never be what ends the blue.
- What ends the blue is espNowRadioActive going false in stopEspNow() -
  the same moment the link-down packet has gone to the dock. The ring and
  the dock's LED therefore go out on the same event rather than each
  guessing, which is the behaviour that was already right and is now the
  only way it can happen.
- dockLastAckMs is cleared when the radio stops, so a new session earns its
  blue with a fresh acknowledgement instead of inheriting the last one's,
  and the indicator is marked dirty when the first ack lands so the ring
  is repainted for it.

## 3.90 - 2026-09-02

- Fixes the ring sometimes ending up thick white instead of blue. The
  border width has never changed; a dim white painted at full opacity
  simply reads as a bolder line, which is the same illusion chased in 3.79
  and fixed there in two other functions while this third one kept doing
  it.
- Two paths caused it, both in the transmit pulse. Its dim phase used
  pillIdleColour(), which is white whenever the dock link is not currently
  proved, so a transmit whose latch had lapsed flickered white mid-pulse.
  And the pulse ended by calling applyEspNowPulse(false), which paints that
  same idle colour at LV_OPA_COVER - the opacity a pulse forces - leaving
  bold white behind after every send that finished with the link unproved,
  where it stayed until something else repainted the pill.
- Both phases of a pulse now mean "the dock is transmitting" and use the
  dock blue, never white. When the pulse ends the outline is handed back to
  whoever should own it - red if this remote's own emitter is still firing,
  otherwise the resting link state, which knows to be dim white with
  nothing to report and blue with something. No path can now leave a
  full-opacity white behind.

## 3.89 - 2026-09-02

- Fixes the blue ring never appearing. In "Remote and dock" both emitters
  genuinely fire, and both feedback styles were writing the same border
  microseconds apart: the dock's blue went on first and the remote's red
  straight over the top of it, every press, so blue was never on screen
  long enough to see. 3.77 removed the guard that used to prevent this, on
  the grounds that suppressing red in BOTH mode hid something true - which
  it did, but the fix was aimed at the wrong half. Red now takes the fill
  and leaves the outline alone while a dock send is in flight, so BOTH
  mode shows a red fill inside a blue ring: both true at once, which is
  exactly what is happening.
- Fixes held repeats being dropped. flashCommandFeedback() called
  lv_refr_now() on every call rather than only when the pill actually
  changed - a synchronous full-screen redraw, tens of milliseconds, on
  every repeat of a held button, repainting a pill that already looked the
  way it was about to be painted. Against the 210ms dock pace that was a
  large part of the budget spent on nothing.

## 3.88 - 2026-09-02

- An RF433 command sent through the dock now flashes the pill outline blue,
  like a dock IR command. It was flashing red, which under the colour rules
  claims this remote's own emitter fired - the opposite of what happened.
  Blue outline means the dock is transmitting, whatever it is transmitting.
- Fixes RF433 commands being skipped nearly every time they were pressed.
  sendEspNowCommand() refused outright when the radio was down instead of
  bringing it up, and under on-demand ESP-NOW the radio is down two seconds
  after the last use - so the common case was a press that did nothing but
  print "send skipped, radio not active" to a serial port nobody was
  watching. The IR relay path has always called ensureEspNowLink(); this
  one predates the radio being on demand and never caught up. It now brings
  the link up like everything else, and retries the send, so interference
  costs a repeat rather than the press.

## 3.87 - 2026-09-02

- Puts the Button Test pill back to green. 3.86 recoloured the ESP-NOW
  status blue and took this with it, which was wrong: Button Test is the
  one case that deliberately paints both the ring AND the fill green, to
  make a test press unmistakable from a real transmit. It is unrelated to
  the dock link and should not have followed it.
- The pill's fill now belongs solely to this remote's own IR: red while it
  transmits, and nothing else touches it. Dock activity flickers the
  outline alone - verified rather than assumed, applyEspNowPulse(),
  applyDockLinkPillColour() and flashEspNowCommandFeedback() make no
  background call at all between them. Fill means "this remote is
  transmitting"; outline means "the dock link". One indicator, one meaning.
- dockWarmOnWake is removed outright - the setting, its NVS key, both
  runtime config fields and the WebConfig switch (2.56). 3.86 had left the
  plumbing in place after taking the on-device rows away, which left a
  setting nothing could reach and nothing could change. With the on-demand
  hold at two seconds the link comes up fast enough that warming it early
  bought almost nothing, and it powered the radio on every wake for a
  command that might never come.

## 3.86 - 2026-09-02

- The dock's LED and the remote's ring now go out together. The link-down
  packet that tells the dock the radio is going away was sent once and not
  checked, so losing it left the dock to time out on its own nine second
  idle instead - the ring went white while the dock stayed lit, the two
  indicators disagreeing about the same link, which is the one thing they
  exist not to do. It is now retried like any other send.
- The on-demand hold drops from 7 seconds to 2. The dock wakes fast enough
  that the longer hold was buying nothing but idle radio time.
- The ESP-NOW status ring is blue rather than green - link state, not a
  success indication, and no longer competing with the green used for
  things that went well. The transmit pulse and its fill follow.
- "Wake with the screen" is replaced on the Dock page, in both menu styles,
  by "Tx Power": Low, Medium or High, mapping to 8.5, 15 and 19.5 dBm.
  Applied the moment it changes and on every bring-up after that, and the
  value the radio actually accepted is logged, since the driver clamps to
  whatever the part's calibration data allows. With the hold down to two
  seconds, warming the link early was worth very little; choosing how hard
  the radio shouts is worth a good deal more.
- The setting itself still exists in WebConfig and in the runtime config, so
  nothing that reads it breaks; only the two on-device rows are gone.

## 3.85 - 2026-09-02

- Fixes the dock update failing while both ends blamed the other. Dock 1.18
  let the begin frame through and its log finally showed what happens next:
  "OTA begin frame received", "firmware transfer starting - into app1",
  then "firmware transfer aborted - sender stopped responding" - while the
  remote was reporting the dock as unreachable. Neither was true. The dock
  answers a begin only after esp_ota_begin(), which erases the whole target
  partition: a megabyte of flash, several seconds, during which it cannot
  answer anything at all. The remote allowed 400ms x 8 = 3.2 seconds, so it
  always gave up first, and the dock finished erasing to find nobody there.
- Begin and end now get 6000ms x 5 instead, because neither is a data chunk:
  the dock erases before it can accept, and verifies the whole image before
  it can confirm. Data chunks keep the fast 400ms timing, which is right for
  them. The begin failure also says what it means now, rather than blaming
  power and range for a dock that was busy erasing.
- Fixes the dock's LED going dark while the WebConfig QR page was still on
  screen. The keepalive ping was fire-and-forget every 5 seconds and the
  dock drops its link after 9 seconds of silence, so two lost pings put the
  LED out even though the radio was up and the page was still showing. The
  ping now goes every 3 seconds and is retried like any other send, so the
  LED follows the actual link rather than local interference.

## 3.84 - 2026-09-02

- A chunk the SD card does not fully store is now caught and re-sent,
  instead of failing the whole upload at the end. WebConfig 2.55 made the
  real error visible for the first time: "the SD card did not store the
  file correctly (2572832 of 2576176 bytes, checksum wrong)". The transfer
  itself was clean - the byte count and the transfer CRC both matched - and
  the card had quietly swallowed 3344 bytes.
- write() returning the full count only means the SD library took the bytes
  into its own buffer; the commit happens later, and a card that falls
  behind loses them with nothing reported. That loss only surfaced at the
  very end, as a whole-file checksum failure after 2.5MB had been sent, all
  of it then discarded with no way to know which part went missing. Each
  chunk is now flushed and the file asked how big it really is, so
  chunkUploadBytes is corrected to what the card genuinely holds, /status
  tells the truth, and the client's existing resume logic re-sends exactly
  the missing span. The running CRC is recomputed from the card at the same
  time so it keeps describing the actual file.
- Worth recording for whoever reads this next: SD access has no lock. HTTP
  runs on core 0 and LVGL on core 1, both call into SD, and there are 71
  SD.open sites between them. That is the most likely reason the card
  "falls behind" at all, and it would equally explain the WebConfig
  corruption chased in 3.74. This release repairs the damage rather than
  removing the cause; a proper SD mutex is the real fix and is a larger
  change than belongs in a build meant to unblock firmware updates.

## 3.83 - 2026-09-01

- A chunked upload can now start from its first chunk. The session lives
  only in RAM, so anything that restarted the remote between /begin and the
  first chunk, or any request that closed the session, stranded the browser
  in a loop it could never escape: every retry re-sent a chunk against a
  session that no longer existed, and each one came back "No upload session
  for this target" until the retries ran out. A chunk at offset 0 carries
  everything needed to open a session, so it now does exactly that. Only
  offset 0 is adopted - a mid-transfer chunk with no session still fails,
  because there is no way to know what came before it.
- That refusal now says which condition actually failed - not authorized,
  no SD card, no target, or genuinely no session - and logs the target
  asked for against the one being held, the offsets, and free heap. The
  single "No upload session" message covered four different causes and
  named none of them, which is why it took several rounds to get near.
- The three dock update endpoints answered 403 with a bare {"ok":false} and
  no error text, so WebConfig could only report "Could not start: unknown
  error". They now explain themselves. WebConfig 2.54 is the other half of
  this: its two dock calls were the only ones in that file using a bare
  fetch() rather than remoteFetch(), so they were the only ones arriving
  without the auth token - which is what produced the 403.

## 3.82 - 2026-09-01

- Turns WiFi power save off while the ESP-NOW radio is up, the remote's
  half of the dock 1.16 fix. A station defaults to WIFI_PS_MIN_MODEM and
  duty-cycles its radio; ESP-NOW has no AP buffering what arrives during a
  nap, so those frames are lost outright. Unlike the dock, this remote runs
  on a battery, so power save is not disabled permanently - only while the
  ESP-NOW radio is actually up, which under the on-demand hold is about
  seven seconds at a time, and restored to the default in stopEspNow().
  The cost is a few seconds of full-power radio per burst of presses; the
  gain is that pairing announcements and dock replies are actually heard.

## 3.81 - 2026-09-01

- Fixes the green pill staying on forever after the dock's LED had gone
  out. dockLinkOnline is a latch, and stopEspNow() never cleared it. The
  only other place that clears it is serviceDockLink()'s 20 second
  timeout, which cannot run while the radio is down because that function
  returns early in exactly that case - so once the 7 second hold expired
  and the radio went away, nothing could ever clear the flag again.
  dockConnected() stayed true, and the pill stayed green indefinitely
  while the dock sat dark. Stopping the radio now clears it, so the pill
  goes white at the same moment the dock's LED does: the ORLD sent on the
  way down puts the LED out immediately, and both ends now agree.
- Fixes a thrash 3.80 would have caused as soon as Wi-Fi was connected.
  3.80 correctly stopped gating hold-expiry on espNowStandalone, but
  serviceEspNow() also auto-starts the radio whenever the station is up,
  and that condition is true purely because Wi-Fi is connected. Every
  release was therefore undone by a startEspNow() on the very next loop
  tick - an esp_now_init/deinit cycle per tick, indefinitely. The
  auto-start now also requires the on-demand hold, so the radio comes up
  when something actually asked for it (ensureEspNowLink() sets the hold
  before starting) and stays down otherwise. That is the on-demand rule
  the design already rested on; the auto-start was a leftover from when
  ESP-NOW was always-on with the station.
- The WebConfig QR page's link hold moved from serviceDockLink() to
  serviceEspNow(). It was unreachable where it was - serviceDockLink()
  returns early while the radio is down, so the one case that needed it
  most, bringing the link back up for the QR page, could never fire.

## 3.80 - 2026-09-01

- Fixes the 7 second hold never actually firing, sometimes. The caller
  that checks the hold gated on espNowStandalone, not espNowRadioActive -
  the same distinction fixed in releaseEspNowLink() itself back in 3.76,
  but missed here at the one place that decides whether to call it at all.
  Whenever ESP-NOW rode an already-up Wi-Fi station - the station being
  connected for any other reason, which has nothing to do with the dock -
  espNowStandalone was never set, so the hold-expiry check was permanently
  false and never even attempted a release. The link then stayed up
  indefinitely, with nothing left to tear it down except display sleep
  forcing one through - exactly "only turns off when the screen does,"
  and unrelated to the Wake with the screen switch, which only controls
  proactive bring-up, not this.
- releaseEspNowLink() was already safe to call in this case - it only
  touches Wi-Fi's own mode when NOT riding the station, so this cannot
  disturb a station the remote needs for something else. The fix is the
  caller's gate, not the function itself.

## 3.79 - 2026-09-01

- Fixes the resting pill looking like a thick white line instead of the
  thin dim outline it should be, and matches the activity screen has:
  colour and opacity had drifted onto two different signals. 3.77 moved
  the colour (pillIdleColour()) to dockConnected() - a confirmed link -
  but the two feedback styles' own opacity line was left checking the
  older dockRadioLit() - merely "the radio is powered", true well before
  anything is confirmed. Whenever the radio was active but not yet acked,
  the border stayed white (correctly, from the colour signal) but jumped
  to full opacity (from the stale one) - a bright, bold white line where a
  dim default was expected, with the border width never having changed at
  all. Both now read dockConnected(), so they cannot disagree again.
- Removes dockRadioLit(), left with no callers once both sites were fixed.

## 3.78 - 2026-09-01

- Retries a dropped IR command instead of losing it. True synchronised
  frequency hopping - as Bluetooth does - was asked for but is not what
  ESP-NOW makes available: both devices would need a shared hop schedule
  and the clock sync to keep it, which means the radio running
  continuously on both ends, directly undoing the on-demand design this
  whole thread has been building toward. What the reported symptom
  actually needs is a fast retry on the same channel: 2.4GHz interference
  on a busy desk is bursty - a beacon, a neighbouring AP's traffic - and
  the window is typically gone within a few milliseconds.
- The real gap this closes: esp_now_send() returning ESP_OK only means the
  driver accepted the frame, not that it arrived. The real answer comes
  later, asynchronously, from the send callback - and relayIrToDock() was
  not waiting for it at all, so a single dropped packet was already a
  silently lost command with no retry of any kind.
- sendEspNowWithRetry() now waits briefly (15ms) for that answer and
  retries up to 3 times on a timeout or an explicit failure. Checked
  against the pacing this whole thread has been tuning: worst case (all 3
  attempts needed, itself the rare case) adds 45ms to a dock-only send,
  comfortably inside the 210ms repeat pace, and 45ms + the ~190ms local
  burst = 235ms for "Remote and dock" mode in that same worst case, 25ms
  over the 210ms pace only when genuinely unlucky. The common case - the
  first attempt succeeding - adds whatever the real ack takes, typically a
  few milliseconds, so ordinary operation is barely touched.
- The 7 second on-demand hold and the link-down notice sent to the dock
  before the radio powers off are both already in place, from 3.68 and
  3.69, and untouched by anything in this build.

## 3.77 - 2026-09-01

- The pill can no longer show green while the dock's LED is dark. It was
  driven by dockRadioLit() - "our own ESP-NOW radio is powered" - which is
  true the instant the radio comes up, whether or not anything sent on it
  is actually reaching the dock. A wrong channel, a corrupted saved
  channel, or simple range would leave the radio "active" while every
  packet went nowhere: the exact green-pill/dark-LED split that has been
  reported. It now uses dockConnected(), which requires dockLinkOnline - a
  real MAC-layer acknowledgement from the dock - the same kind of one-way
  evidence the dock's own LED already runs on for remoteLinkUp(). The two
  can now only agree or both be honestly uncertain; the pill can no longer
  claim a link that was never actually confirmed. If a press still does not
  reach the dock, the pill will now say so plainly by staying white, rather
  than hiding it.
- Fixes red never flashing for "Remote and dock" mode. flashCommandFeedback
  declined outright whenever the dock's green pulse was active, and the RAW
  branch - which is what a held volume repeat actually is - additionally
  skipped calling it at all whenever the dock relay succeeded. In BOTH mode
  the remote's own emitter genuinely fires too, so suppressing red there
  was hiding something true rather than avoiding a lie. Both flashes are
  brief and independently timed; letting them coexist costs nothing.

## 3.76 - 2026-09-01

- Fixes firmware and WebConfig uploads being rejected with "No upload
  session for this target". releaseEspNowLink() gated its whole body on
  espNowStandalone, which is false whenever ESP-NOW rode a Wi-Fi station
  that was already up - which is every WebConfig session, since the
  browser needs that station regardless. The function was therefore a
  complete no-op for the entire duration of any WebConfig visit with a
  dock paired, so 3.73's "keep the link up while the QR page is shown"
  never actually gave that memory back for anything - including a
  chunked upload that needed it. Under low heap a String assignment can
  fail silently, and chunkUploadTarget = target is exactly that
  assignment; a failed one left the session variable not matching what
  the browser was sending, surfacing many requests later as a session
  error that said nothing about memory. Fixed at the root: the gate is
  now espNowRadioActive, which is true whenever ESP-NOW's own protocol
  stack costs memory, standalone or not - and a chunked upload now
  explicitly frees that memory before it starts, forcing through even
  the QR-page hold.
- The same no-op silently broke "the dock LED never turns off": display
  sleep's release call hit the identical gate and did nothing for as
  long as the remote had ever brought ESP-NOW up while the WiFi QR page
  was showing, which is how a remote gets to WebConfig in the first
  place. Display going dark now always wins over holding the link for
  the QR page - nobody is looking at anything once the screen is off.
- Fixes the link not coming back at all afterward, some of the time.
  startEspNow() read back whatever channel the radio actually landed on
  and persisted it to NVS unconditionally. In the standalone path that
  is backwards: espNowChannel was just set explicitly moments before, so
  if esp_wifi_set_channel() silently failed to take - most plausibly a
  mode transition from OFF that had not settled - the radio defaulted to
  its own channel, that wrong value got read back, and the ONE good
  stored channel was overwritten with a wrong one and written straight
  to NVS. Every later standalone attempt then explicitly requested the
  now-corrupted channel - a permanent, self-inflicted break that looked
  exactly like "the dock never comes back", because after that point it
  genuinely could not. The channel is now only learned from a real
  station association; a standalone bring-up instead verifies the
  channel actually took (checking esp_wifi_set_channel()'s own result,
  with a short settle after a mode change) and refuses to proceed on the
  wrong one rather than silently adopting and saving it. Recovers on its
  own the next time the remote genuinely associates to Wi-Fi - opening
  WebConfig once is enough - or immediately on a fresh pairing.
- The remote now logs its own ESP-NOW link state every 10 seconds and on
  change, mirroring the dock's own state line, so the next report carries
  both sides of the link instead of just the dock's half.

## 3.75 - 2026-09-01

- Paces a held repeat to what the dock can actually transmit. An IR burst
  occupies the emitter for as long as the code lasts - the dock measures
  about 190ms for the captured volume code, of which only 6ms is library
  overhead, so the code itself simply is that long - while the held-button
  rate asks for one every 111ms. Asking nearly twice as fast as the air
  allows does not produce more presses; it produces the same number plus a
  stream the dock must discard, which is what "only some of my commands go
  through" was.
- Dock-routed repeats are therefore floored at 210ms, a small margin over
  the burst, so every request lands instead of roughly four in ten being
  thrown away. Nothing changes for commands the remote sends itself.
- The remote's own emitter has always had the same limit; it simply never
  had to say no to itself, because it drops a repeat silently while a send
  is still running.

## 3.74 - 2026-09-01

- Fixes WebConfig being able to install corrupted and report success. The
  transfer was already checked - the client sends a size and a CRC32 and
  the firmware compares both - but that CRC is accumulated over the bytes
  as they arrive. It proves the transfer was clean and says nothing about
  what actually landed on the SD card, so a card that writes badly or runs
  out of room part way passed the check and stored a broken file. That is
  the reported symptom exactly: WebConfig installs, says it worked, then
  renders as garbage or not at all.
- The uploaded file is now read back off the card and its CRC and length
  compared with what was received, before anything is committed. A few
  hundred milliseconds against a 1.6MB file, in exchange for turning a
  silent corruption into a refusal.
- The installed copy is verified again after the rename, and the previous
  version is restored automatically if it does not match. Installing a
  broken WebConfig is the one failure a user cannot recover from through
  WebConfig, because the page they would need is the page that is broken -
  so it must never be left in that state.
- Both outcomes are logged with byte counts and the checksum, so a failure
  says which stage caught it rather than leaving it to be guessed.

## 3.73 - 2026-09-01

- The dock now reports its firmware version and name, in reply to the ping
  the remote already sends every 5 seconds while the link is up. Previously
  the remote knew a dock was there but nothing about what it was running -
  which is exactly what you want to see before pushing new firmware at it.
  Exposed as dockName, dockMac and dockFirmware in /api/status.
- The ESP-NOW link is held up while the WebConfig QR page is shown, and
  brought up as the page opens. Everything WebConfig offers for a dock - the
  firmware push, the settings, the new status row - needs the link, and
  letting it lapse under the user's hands would make those fail for no
  reason they could see.
- Requires dock firmware 1.14 for the version reporting; older docks simply
  report nothing and the field stays empty rather than showing something
  untrue.

## 3.72 - 2026-09-01

- Rebuilds the Paired docks row, which did not fit. Name and MAC on the
  left with both buttons to their right, in a 44px row, left the name
  truncated to "OpenRemot", the MAC clipped mid-byte and the buttons drawn
  over both. 240px of width was never going to hold a name, a MAC address
  and two buttons side by side.
- Each dock is now a card: name, MAC beneath it, and the two actions on
  their own row underneath. 12 + 90 + 12 + 90 + 12 comes to exactly the
  216px list width, so the buttons are equal and neither is squeezed, and
  the name gets the full width with a proper ellipsis rather than being cut
  off mid-word.

## 3.71 - 2026-09-01

- A paired dock can be renamed from the LCD. Paired docks now offers Rename
  beside Forget, and it opens the same on-screen keyboard the Wi-Fi password
  page uses, prefilled with the current name.
- The keyboard is reused rather than duplicated. Only two things differ when
  renaming - what the typed text goes into, and what the OK key does - and
  both follow settingsView, so the keys, the caps and symbol layers and
  their layout stay in exactly one place. The OK key reads "Save" instead
  of "Connect"/"Join" when renaming.
- Both menu styles. The Omote variant drops the password masking and the eye
  toggle, which a name has no use for, and gives the text box the width they
  freed.
- The field is capped at 23 characters, matching EspNowPairedDevice::name,
  so a name cannot be silently truncated after being accepted. An empty or
  whitespace-only name is ignored rather than stored.

## 3.70 - 2026-09-01

- Wake-warm returns as a switch rather than a decision made for you:
  "Wake with the screen", on the Dock page in both menu styles and in
  WebConfig. On, the dock link is readied as the remote wakes so the first
  press feels like the rest of a burst; off, the radio waits until a command
  or a pairing actually needs it.
- Off by default, because the accelerometer sees every nudge and picking the
  remote up is not a commitment to send anything - the default should be the
  one that does not spend battery on a link usually never used.
- Flipping it does not send anything to the dock. It is the remote's own
  behaviour, and pushing it would bring the radio up purely to announce a
  setting about when to bring the radio up.
- Either way the link is never warmed with no activity or device open. On
  the activity list no button can produce an IR command at all, so warming
  there powers a radio for something that cannot happen. That holds whatever
  the switch says: it chooses between readying the link early and waiting
  for the command, not between sometimes pointless and never.

## 3.69 - 2026-09-01

- The radio no longer comes up merely because the remote woke. 3.62 warmed
  the dock link on display wake to hide the bring-up cost behind the screen
  coming up, but picking the remote off a table is not a commitment to send
  anything - it happens whenever the accelerometer is nudged. That spent
  battery on a link usually never used, and showed the dock as connected
  while the remote sat on the activity list doing nothing, which is how it
  was noticed. The radio now comes up only when something actually needs
  it: a command to relay, or pairing.
- The link is released when the display sleeps, rather than being left to
  time out. A dark screen means nobody is pressing anything, so there is no
  command that could arrive - and turning the remote face down now puts the
  dock's LED out at the same moment as the LCD instead of seven seconds
  later.
- Both go through one releaseEspNowLink(), which tells the dock before
  dropping the radio so its LED goes out with the pill rather than on a
  timeout, and which refuses while a firmware transfer, scan or RF learn is
  running - those own the radio and losing it mid-way would abandon real
  work.

## 3.68 - 2026-09-01

- The ESP-NOW hold drops from 15 seconds to 7. In an activity where most
  presses go over Bluetooth and only volume goes through the dock, a long
  hold left the pill green almost permanently, so the outline stopped
  meaning "a link is up right now" and started meaning "a dock exists".
  Seven seconds still lets a burst of volume presses pay the bring-up once.
- The remote now tells the dock when it is releasing the radio, with a link
  down packet sent while the radio is still up - afterwards there is no way
  to tell it anything. That lets the dock put its LED out at the same moment
  the pill outline goes white, rather than inferring it from silence.
- Pairs with dock firmware 1.12, whose LED mirrors the radio state.

## 3.67 - 2026-09-01

- Fixes pairing that the remote reported as successful while the dock timed
  out having heard nothing. The retry loop tested dockLinkOnline before
  sending anything, and that flag is a latch left true by any earlier
  successful send - so on an already-paired dock it was true before the
  first attempt, the loop stopped immediately, and it logged "pair ack
  acknowledged after 1 attempt" having sent exactly none. The remote
  declared success on the strength of a send it never made.
- The check now requires that something was actually sent in this exchange,
  and arming the retry clears the latch so it can only be set by an ack for
  this pairing. The attempt count in the log was also off by one.
- Pairs with dock firmware 1.10, which settles on the agreed channel at
  pairing and stops hopping.

## 3.66 - 2026-09-01

- The green link outline was hard to see for one reason: it inherited the
  pill's resting border opacity of 64, a quarter strength. The red flash is
  conspicuous only because it uses LV_OPA_COVER, so the green now does too.
  Same border width as it always had - opacity was the whole difference.
- The send pulse no longer thickens the border. A thickening outline made
  the pill's geometry jump, which is more distracting than the colour change
  it was meant to support. It now pulses to a near-white green at the same
  width and full opacity, so it reads as the same outline getting brighter
  rather than a different shape appearing.
- Both feedback styles now hold full opacity while a dock link is up, so a
  command press cannot stamp the dim resting value back over a live green.

## 3.65 - 2026-09-01

- The pill no longer fills green for a dock send. The fill announced a
  special state and held for the life of the link, which drowned out the
  resting green outline that means the radio is simply up - two different
  things competing for the same pill.
- A dock send is now the outline alone: pulsed thicker and brighter
  (3px, a lighter green) for 240ms in 40ms steps, then back to the resting
  outline. That is the green counterpart of the red flash for the remote's
  own emitter - same idea, same brevity, and the same timing the dock's own
  LED now uses, so one command looks like one event at both ends.
- Paired with dock firmware 1.08.

## 3.64 - 2026-09-01

- The status pill now reports the ESP-NOW radio rather than the pairing:
    white outline   the radio is down - nothing in flight, nothing warm
    green outline   the radio is up, from the moment pairing succeeds and
                    through the hold after a command went via the dock
    green fill      a command was just sent through the dock, held for as
                    long as the link is
  Tied to the radio, so the pill says something true at every moment. A
  pairing that is merely remembered, with the radio asleep, is not
  something to signal - and 3.63's version claimed otherwise.
- Green replaces the red flash for a dock-sent command rather than joining
  it. Red claims this remote's own emitter transmitted; green claims the
  dock did. Showing both would be a lie about one of them, so
  flashCommandFeedback() now declines while the green is up - which covers
  every parsed-protocol branch at once instead of each having to remember.
- Unlike the red flash, which is an 80ms acknowledgement of a keypress, the
  green is held for the life of the link. So the pill answers "did that go
  through the dock, and is the dock link still warm" at a glance rather
  than for a twentieth of a second.
- The fill outranks the outline while it is up, so a link-state repaint
  cannot wipe it mid-command.

## 3.63 - 2026-09-01

- Fixes pairing that reported success on the remote while the dock carried
  on blinking and then finished with its "failed" burst. The remote sent
  its pair ack exactly once, but a dock in pairing mode walks channels 1-13
  dwelling 450ms on each - a 5.85 second sweep, during which it is on the
  remote's channel about 8% of the time. One ack therefore landed roughly
  one attempt in twelve. The dock had in fact been paired the whole time as
  far as the remote was concerned, which is why it went on to work from
  WebConfig while the dock still looked like it had failed.
- The ack is now retried every 250ms for up to 30 attempts - 7.5 seconds,
  comfortably past a full sweep, so the dock is guaranteed to be on the
  remote's channel for at least one of them. It stops the moment a send is
  acknowledged at the MAC layer, which is proof the dock heard it, and says
  how many attempts it took.
- Fixes the pill going green in Settings and white again on the remote
  page. Every page slot builds its own status pill and bindPageUi() swaps
  the globals to whichever page is showing, so painting only the bound one
  left every other page's pill white. All slots are painted now.
- Pairs with dock firmware 1.07, whose LED rests lit while a remote is
  paired and dips while transmitting.

## 3.62 - 2026-09-01

- ESP-NOW is brought up on demand instead of the radio being held up all
  day. 3.61 kept the whole Wi-Fi station alive whenever a dock was paired,
  which cost standby current continuously for a radio used seconds at a
  time.
- It was doing that because ESP-NOW was tied to networkStackActive - a full
  association: connect, authenticate, DHCP, seconds of work. ESP-NOW needs
  none of it. It needs the radio powered and parked on the right channel,
  which is a mode change and a channel set, with no AP and no router
  involved. ensureEspNowLink() does exactly that and nothing else.
- The link is held for 15 seconds after each use, so a burst of presses -
  volume, volume, volume - pays any bring-up cost once rather than per
  press, then the radio is released again.
- It is also warmed on display wake, alongside the LCD and touch controller
  coming up, so the cost overlaps work that has to happen anyway. Picking
  the remote up is a reliable sign a button is about to be pressed, which
  makes the first press feel like the rest of the burst.
- The channel is remembered (NVS key enChan). A dock locks onto whichever
  channel it first heard the remote on, so standalone mode has to use that
  same channel rather than whatever the radio would default to - otherwise
  the two would be on different channels and never hear each other again.
- Bring-up is timed and logged - "ESP-NOW: link up in N ms" - so the real
  cost is measured on hardware rather than estimated. Adjust the hold from
  there if 15 seconds proves wrong.
- dockConnected() no longer means "the radio is up right now". Under
  on-demand that would blink the pill green and white every fifteen seconds
  and mean nothing. It now means a dock is paired and the last thing sent
  to it was acknowledged, which is what a person means by connected, and it
  goes white only when the dock actually stops answering.

## 3.61 - 2026-09-01

- Fixes the pill never turning green and the dock never flashing on a
  relayed command. One cause behind both: the idle shutdown took the Wi-Fi
  radio down without regard for ESP-NOW, and serviceEspNow() then stopped
  ESP-NOW with it. By the time either the link indicator or a relayed
  command was wanted, the radio had already gone. The network stack is now
  held up while ESP-NOW is on and a dock is paired - conditional, not
  permanent, so switching ESP-NOW off or forgetting the dock restores the
  old idle behaviour and its standby current with it.
- The pill also lost its colour on navigation. Every page render builds a
  new status pill with the default white outline, and the colour was only
  applied when the link \*changed\* - which had happened long before. It is
  now reapplied wherever the pill is built.
- Paired docks and Search are separate buttons. One control that both
  listed what you had and went hunting for something new made neither job
  clear, and there was no way to remove a dock from the remote at all -
  only from WebConfig. Paired docks opens a list showing each dock's name
  and MAC with a Forget button; Search does only that.

## 3.60 - 2026-09-01

- Fixes the ESP-NOW search, which could not find a dock from the LCD at
  all. It refused whenever the Wi-Fi station was down, and the remote shuts
  the network stack down when idle - so the search was almost always
  refused, which is why pairing had only ever worked from WebConfig, where
  Wi-Fi is by definition already running. Pressing Search now starts the
  station and begins scanning the moment it is up, showing "STARTING WI-FI"
  meanwhile, instead of declining and blaming the user.
- Fixes the yellow warning that appeared for about 20 milliseconds and was
  then replaced by "NO DOCKS FOUND". serviceEspNowSearchOverlay(), seeing
  no scan running, overwrote the explanation on the very next tick - so the
  real reason was visible for a single frame and a misleading one took its
  place. A blocked overlay is now a finished statement and is left alone.
- Fixes the overlay layout. The ring grew downward from a fixed top edge,
  so at full size it ran into the title and the text sat over the icon; it
  now breathes around a fixed centre and the title sits clear of its
  largest extent. Checked against the real 240x320 panel: ring 5-163, title
  172-194, hint from 198, list 240-308, with no overlap in any state.
- The backdrop is nearly opaque rather than 80%. The settings rows
  underneath were showing through and the white text landed on top of them,
  which was unreadable in a dark room - as photographed.

## 3.59 - 2026-09-01

- The dock's LED never blinked on an IR command because nothing was ever
  sent to it. ESPNOW is a separate DeviceCommand kind, so an ordinary IR
  command always went out of the remote's own emitter and the dock saw
  none of it. That was missing routing, not a fault in the dock.
- Adds "Transmit IR from": this remote, remote and dock, or dock only. On
  the Dock page in both menu styles and in WebConfig, phrased around where
  the signal comes out because that is the question a cabinet door actually
  poses. Dock-only still reports the command as sent, because it was.
- Dock RF433 and Dock LED on transmit switches, in both places. They are
  pushed to the dock over ESP-NOW and stored there, so the dock behaves the
  same however it is woken. The LED switch silences the indicator only; the
  dock still transmits.
- Changes are noticed centrally rather than from a switch callback - the
  row helpers write their bool directly and offer none - which has the
  side benefit of covering the LCD, WebConfig and a restored backup at
  once instead of each having to remember to push.
- The status pill's outline turns green while a dock is connected and
  reverts when it is not, so the pill doubles as the link indicator without
  costing any screen space. "Connected" means the dock acknowledged our
  last unicast: ESP-NOW acks every unicast at the MAC layer, so a five
  second four-byte ping is a real link check that needs nothing from the
  dock firmware. Both feedback styles now fall back to this colour rather
  than to white, or the indication would vanish at the next button press.
- New ESP-NOW search overlay, in the style of the Bluetooth pairing one.
  The old inline list gave no sign anything was happening during the 20
  second window, and when a search could not start at all - ESP-NOW off, or
  the Wi-Fi station down, both of which startEspNowScan() refuses on - it
  said so only on serial. From the screen a refused search and one that
  found nothing looked identical: an empty list. The overlay animates while
  searching, lists what it finds for tapping, says plainly why it cannot
  search, and offers real advice when nothing answers.
- WebConfig can rename a paired dock. It is the same call as pairing, since
  the firmware updates the name when the MAC is already known - no second
  endpoint to drift out of step.

## 3.58 - 2026-09-01

- Sends new dock firmware to a paired dock over ESP-NOW, so the dock can be
  updated without unplugging it from the cabinet. WebConfig gains a Dock
  pane: choose an ESP32-C3 .bin, it is stored on the SD card, then pushed to
  the dock with live progress.
- Transfer is stop-and-wait in 240 byte chunks - 4 magic + 4 seq + 2 len +
  240 is exactly the 250 byte ESP-NOW ceiling - with an ack on every chunk.
  Slower than streaming, but it cannot outrun a dock busy writing flash, and
  a lost frame costs one retry rather than the whole megabyte. The dock's
  ack carries the sequence it actually wants next, so a retry resumes
  exactly where the dock is rather than where the remote guessed.
- The image is checksummed on the SD card before a byte goes on air, and the
  same CRC32 is sent up front and again at the end. The dock only makes the
  new image bootable if its own running total matches, so a transfer that
  fails leaves the dock on the firmware it already had.
- Wrong-firmware protection, in the two places it can be caught. The chunked
  upload validates a dock image the moment it lands: the ESP32 header must
  say ESP32-C3 (chip id 5) and the image must carry an
  OPENREMOTE_DOCK_VERSION= marker. Remote firmware is an ESP32-S3 image with
  a different marker, so it fails both and is refused with a message saying
  so. A dock that accepted remote firmware would write it and then be dead
  until someone re-flashed it over USB.
- "dock" joins config/webconfig/firmware as a chunked upload target. A dock
  image is about a megabyte, which is exactly what that path exists for; the
  legacy multipart route holds far too much in RAM.
- New endpoints: POST /api/dock/firmware (legacy upload), POST
  /api/dock/update, GET /api/dock/update/status, POST
  /api/dock/update/cancel. Progress is reported by the remote rather than
  the browser, because the remote is what is actually pushing the chunks -
  the upload only gets the image as far as the SD card.
- Requires OpenRemote Dock firmware 1.05 or later, which accepts firmware
  only from the remote it is paired with. Pairing is therefore a
  precondition of updating over the air; an unpaired dock can only be
  updated over USB.

## 3.57 - 2026-09-01

- Tells a dock it has been paired, instead of leaving it to work that out
  for itself. Pairing was silent from the dock's side: the remote stored
  the new device and sent nothing back, so a dock could only infer that it
  had been paired from the first command that happened to arrive - which
  might be minutes later, or not until the next time anyone used the
  remote. Its "paired" indicator was therefore always late and looked
  broken.
- addEspNowDevice() now unicasts an EspNowPairAckPacket ("ORPA", magic plus
  the remote's name) as soon as the dock is a registered peer and can
  actually be addressed. Best effort by design: a dock that misses it still
  confirms on the first command exactly as before, so a failed send costs
  nothing but a late LED.
- Paired with OpenRemote Dock firmware 1.02, which already accepts this
  packet - the dock side needed no change, it simply stops having to guess.

## 3.56 - 2026-09-01

- 16kHz works. Across seven voice presses on hardware, five streams sent
  225/174/163/158/279 frames with zero drops, at MTU 247, DLE enabled and a
  15ms interval. This release keeps it there.
- Fixes the drop counter, which could report more drops than frames sent -
  "376 of 189 frames were refused". atvvFramesDroppedThisStream was cleared
  only where the summary printed, so a stream ending by any other path
  carried its drops into the next one. It is now cleared where the stream
  starts, together with the pending notify-failure count, so each stream is
  judged on its own evidence.
- Fixes 3.55's fallback, which condemned the link on a single bad stream -
  and did it on those contaminated counts, dropping a working 16kHz link to
  8kHz permanently. A transient bad stream on reconnect means nothing, so a
  fallback now needs three mostly-refused streams in a row, and any clean
  stream resets the count. 16kHz is the better rate and is kept unless the
  link genuinely cannot hold it.
- The counter is stored under a new key (atvv16kBad), so the flag 3.55
  wrote from bad data is no longer read and upgrading returns straight to
  16kHz. No Forget pairing needed.

## 3.55 - 2026-09-01

- 3.54 fixed the ordering and the log proves it: MTU reaches 247 before
  GET_CAPS, and capabilities now commit to codec=0x03 frame=160 - the
  format actually sent. Every notification still failed with
  BLE_HS_ENOMEM, so the mismatch was real but was not the only fault.
- onConnParamsUpdate turns out to be the THIRD NimBLE callback that was
  never implemented, after onConnect and onMtuChanged. It existed only in
  its Bluedroid form, so the actual connection interval has never once been
  visible on this build. The interval decides how much can be put on air
  per event and therefore whether a 50 frame/second stream can drain at
  all; requesting a fast one and never reading the answer is how a stream
  gets refused for want of buffers while everything else in the log looks
  correctly negotiated. It is now implemented and logged, and flags an
  interval too slow to carry the stream.
- The voice connection interval is now requested during link setup, before
  capabilities are answered, rather than when the button is pressed. By
  capabilities time the peer has usually replied, so the format can be
  chosen against the interval actually granted.
- 16kHz now additionally requires an interval of 30ms or better, and the
  format line prints the interval and names whichever condition declined
  16kHz - MTU, data length, interval, or past failure.
- Self-correcting fallback: if a 16kHz stream has more than a quarter of
  its frames refused, the remote records that this link cannot carry 16kHz
  and uses 8kHz from the next session (preferences key atvvNo16k, cleared
  by Forget pairing). 8kHz is 4000 bytes a second, half the load, and is
  the rate that gave good recognition before 16kHz was attempted at all.
  The point is that voice ends up working by itself rather than needing
  another firmware revision to find out which limit was binding.

## 3.54 - 2026-09-01

- Fixes voice on a reconnect for real. The capture showed the remote
  telling the host one thing and then doing another:
    ATVV HOST CAPS ...
    ATVV format: ADPCM 8kHz, 20 byte frames every 5ms (MTU=23 - UNUSABLE)
    ATVV capabilities: ... codec=0x01 frame=20        \<- committed to host
    BLE HID: MTU negotiated to 247
    ATVV format: ADPCM 16kHz, 160 byte frames every 20ms   \<- changed anyway
  CAPS_RESP is a commitment about the codec and frame size for the rest of
  the session. Answering it from a 23 byte MTU and then switching to 160
  byte 16kHz frames leaves the host decoding against a format nothing is
  sending.
- This is why it only ever failed on reconnects. On the first connection of
  a session the MTU was already up when GET_CAPS arrived, the two agreed,
  and voice worked. On a reconnect the host asked first, before 3.53's
  deferred MTU exchange had run.
- GET_CAPS is now held until the MTU and data length exchanges have
  finished, up to 1500ms, after which it is answered with whatever format
  is available rather than left unanswered. The hold covers only the
  capabilities reply; MIC_OPEN and MIC_CLOSE handling still runs.
- Link tuning is brought forward to just after encryption completes (150ms
  from onAuthenticationComplete) instead of waiting out 3.53's fixed 900ms
  post-connect delay. Encryption finishing is the actual condition that
  made 3.52 unsafe, so this is both earlier and better founded - and it is
  what gets the MTU up before the host asks.
- onMtuChanged no longer re-picks the format once capabilities have been
  sent; it says so instead. Silently diverging from the advertised format
  is the bug above.
- The commitment is logged as "ATVV capabilities COMMITTED" so the format
  the host was actually promised is unambiguous in a capture.

## 3.53 - 2026-08-31

- Fixes the regression 3.52 introduced: after ending an activity the remote
  would not reconnect at all, no buttons and no voice. Serial showed the
  same four lines looping:
    host connected
    MTU still at the 23 byte default - requested exchange (rc=0)
    data length extension enabled, 251 byte LL packets (rc=0)
    BLE HID: pairing failed
  then a disconnect, then the same again.
- Cause: 3.52 called ble_gattc_exchange_mtu() and ble_gap_set_data_len()
  from inside onConnect. Both re-enter the host stack from within its own
  GAP event callback, while the peer is still encrypting the link, and the
  security procedure failed every time. 3.51 got away with the MTU exchange
  alone; adding the data length request on top of it did not.
- Neither call is urgent, so both are now deferred to loop() and held off
  for 900ms after connect, letting pairing and encryption finish first.
  onConnect only records that the link needs tuning; onMtuChanged only
  flags that DLE should be re-requested. serviceBluetoothLinkSetup() does
  the work on the main task, and clears its own pending flags on
  disconnect.
- Same lesson as the 3.44 heap corruption: BLE callbacks run on the NimBLE
  host task and are not a safe place to drive the stack from.

## 3.52 - 2026-08-31

- 3.51 fixed the MTU and the log proved it: the exchange was requested,
  the peer answered 247, and the format came out "ADPCM 16kHz, 160 byte
  frames every 20ms = 50 notif/s" - 16kHz negotiated for the first time.
  Every notification still failed with status=4 code=6, BLE_HS_ENOMEM, at
  only 50 a second.
- The remaining piece is Data Length Extension, which was never requested.
  MTU and DLE are different things and both matter: MTU 247 lets a 160 byte
  notification exist, DLE decides how many link-layer packets it becomes.
  At the 27 byte LL default that frame fragments into about seven packets,
  which takes longer to put on air than the 20ms in which the next frame is
  produced. Transmission falls behind production, the mbuf pool drains
  (CONFIG_BT_NIMBLE_MSYS_1_BLOCK_COUNT is 12 on this build) and every
  notify is refused for want of a buffer.
- ble_gap_set_data_len(conn, 251, 2120) is now requested on connect and
  again once the MTU is negotiated, since a large MTU without DLE is
  precisely the combination that starves the pool. The result is logged.
- 16kHz now requires DLE as well as a large enough MTU. Without it the
  format falls back to 8kHz, which at 4000 bytes a second fits either way,
  and the format line says which condition declined it.
- Frames the controller refuses are counted and reported separately from
  frames sent. Counting a rejected frame as "sent" is how a stream that
  delivered nothing at all still printed a healthy-looking summary.

## 3.51 - 2026-08-31

- Found it. Voice after a reconnect was never a subscription problem, an
  interaction-model problem or a bond-store problem: the connection was
  running at the 23 byte default MTU. 3.50's instrumentation showed the
  whole chain in one capture:
    ATVV peer subscribe: RX/audio -> notify ON   (the peer DID subscribe)
    ATVV format: ADPCM 8kHz, 20 byte frames every 5ms (MTU=23)
    ATVV notify failed on RX/audio: status=4 code=6
    ble_gatts_notify_custom: rc=6                (BLE_HS_ENOMEM)
  status=4 is ERROR_GATT and rc=6 is out of memory: at a 23 byte MTU the
  8kHz stream needs a notification every 5ms - 200 a second - which
  exhausts NimBLE's mbuf pool, so every audio frame failed. Buttons were
  unaffected because HID sends a handful of reports, not 200 a second.
- Root cause: onMtuChanged was never implemented, for either stack, and
  onConnect had only a Bluedroid overload. BLEDevice::setMTU(247) sets our
  \*preferred\* MTU; the exchange is a procedure someone has to start, and
  the peer is not obliged to. When it did not, nothing ever noticed - the
  firmware read 23 at GET_CAPS time and locked the framing to it. Same
  shape as the CONFIG_BLUEDROID_ENABLED blocks that never compiled: a
  NimBLE callback that was simply missing.
- Adds the NimBLE onConnect and onMtuChanged overloads. onConnect logs the
  MTU and, when it is still at the default, starts the exchange itself with
  ble_gattc_exchange_mtu(). onMtuChanged re-picks the framing once the real
  MTU is known - skipped mid-stream, because the host decodes against the
  frame size advertised in CAPS_RESP.
- 8kHz framing now follows the MTU rather than being fixed at 20 bytes:
  80 bytes every 20ms (50 notif/s, matching the interval ATVV asks for at
  16kHz), or 40 bytes every 10ms, falling back to the old 20/5 only when
  the MTU leaves no choice.
- atvvStartAudio() refuses outright when the MTU cannot carry a sustainable
  frame rate, with one line saying so, instead of emitting 200 failing
  notifications a second. The format line now prints the resulting
  notifications per second and flags an unusable format explicitly.

## 3.50 - 2026-08-31

- 3.49's remembered interaction model did not fix voice on an oval
  Chromecast reconnect, so this build stops inferring and reads the peer's
  real subscription state instead of a cached copy.
- The cache was lying. atvvRxCccd->getNotifications() returns the BLE2902's
  own stored value, which is written only when a client writes the
  descriptor and is never cleared on disconnect. That is how serial could
  print, with no link at all:
    ATVV subscriptions: connected=no RX=notify CTL=notify
  On a warm reconnect that stale "notify" let the audio gate pass, so the
  remote started a stream and pushed frames at a peer that had never
  subscribed on this connection - link up, buttons working, no audio. It
  also explains why the AUDIO_START refusal added in 3.44 never appeared in
  any log: the gate never refused.
- Adds atvvRxPeerSubscribed / atvvCtlPeerSubscribed, set from NimBLE's
  onSubscribe (the actual GAP subscribe event) and cleared on every
  disconnect, so they describe the current connection and nothing else.
  Every subscribe or unsubscribe is logged with its subValue.
- Adds an onStatus handler on both notify characteristics, which catches the
  case the flags cannot: a notification the host stack itself rejects, with
  its status and code. Rate limited to one line per 500ms with a suppressed
  count, since audio runs at about 50 frames a second.
- Deliberately diagnostic, not corrective: when the cache says subscribed
  but no subscribe event arrived this connection, the stream still starts
  and a warning names the discrepancy. This build is meant to identify the
  fault precisely without changing what goes on the air, since two
  reasoned-but-unconfirmed fixes in a row did not land.
- The periodic subscriptions line now prints the descriptor cache and the
  real per-connection state side by side, so a disagreement between them is
  visible at a glance.

## 3.49 - 2026-08-31

- Fixes voice being dead after a reconnect on the oval Chromecast while the
  Google TV box was fine. Same firmware, same reconnect, different hosts -
  and the difference is which of the two ATVV interaction models is in
  force.
- The models are not interchangeable at the microphone. Under hold-to-talk
  the remote starts the audio stream itself. Under on-request it sends
  START_SEARCH and then waits for the host to send MIC_OPEN before any audio
  moves at all.
- onConnect() reset atvvInteractionModel to on-request on \*every\*
  connection, and only an incoming GET_CAPS could put it back. A host that
  skips GET_CAPS on a warm reconnect - already bonded, already knows our
  capabilities - therefore left the remote sitting in on-request waiting for
  a MIC_OPEN that was never coming. Buttons carried on working because they
  are plain HID, which is exactly how it presented: reconnects fine, no
  audio. Note atvvHostCodecs was never reset this way; the model was the odd
  one out.
- The negotiated model is now remembered across reconnects and reboots
  (preferences key atvvModel) and restored on connect instead of being
  downgraded. An incoming GET_CAPS still overwrites it, so the host always
  wins when it does speak. Forgetting the pairing forgets the model too.
- The connect line now names the model in force, and the MIC_OPEN timeout
  says both the model and whether the host sent GET_CAPS on this connection
  - so "timed out waiting for MIC_OPEN (model=on-request, host has NOT sent
  GET_CAPS this connection)" identifies this failure on sight.

## 3.48 - 2026-08-31

- Found why pairing still failed once 3.47 kept the remote awake for it.
  With the radio finally staying up, the TV got all the way through and the
  real error surfaced:
    E NimBLE: ble_store_config_write_rpa_rec rc=27
    BLE HID: pairing complete
    BLE HID/ATVV: host disconnected
  rc=27 is BLE_HS_ESTORE_CAP - the bond could not be persisted, so the TV
  dropped the link immediately after pairing appeared to succeed.
- The contradiction in that log is the clue: the same run reported "0
  bond(s) stored before pairing". ble_store_clear() only iterates OUR_SEC,
  PEER_SEC and CCCD. It never touches BLE_STORE_OBJ_TYPE_PEER_ADDR, the RPA
  records - and those still occupy bond capacity. So every Forget pairing
  left its RPA record behind, the array filled after enough cycles, and the
  bond count kept reading zero because it only ever counted PEER_SEC.
  Forget pairing was quietly making the problem worse, since the function it
  called is precisely the one that skips these records.
- clearBluetoothStoreRecords() now empties all four types through
  ble_store_util_delete_all() and logs before/after counts per type, so the
  store's real state is visible instead of inferred. Both Forget pairing and
  the pre-pairing capacity check use it.
- The pre-pairing check is no longer "bonds >= 3". bluetoothStoreAtCapacity()
  tests PEER_SEC and the RPA records, because it was the RPA array
  overflowing that actually blocked new bonds.
- Pairing progress overlay, in the style of the voice overlay. Full-screen
  overlay on lv_layer_top() with a breathing ring and a Bluetooth glyph that
  carries the state in its colour: blue advertising, amber connecting (and
  breathing faster), green tick on success, red cross on failure with the
  reason spelled out - no device responded, keys rejected, TV disconnected
  early, or the radio would not start. Success holds the green tick for
  1.6s then returns to the menu; a failure clears after 6s or on a tap, and
  tapping while it is advertising cancels pairing rather than leaving a
  three minute overlay with no way past it.
- The BLE callbacks that drive it run on the NimBLE host task, so they only
  publish a requested state and a reason enum through two volatile bytes.
  serviceBlePairingOverlay(), on the LVGL task, owns every widget. No
  lv_obj_t is touched from the host task - that cross-task shortcut is what
  corrupted the heap in 3.44.
- Sleep is now held off entirely while the Bluetooth settings page is open,
  as requested: the display keeps the QR page's long timeout instead of the
  user's normal short one, and light and deep sleep both defer.
- lv_conf.h enables LV_FONT_MONTSERRAT_48 for the overlay's glyph and tick.
  The built-in Montserrat faces carry the FontAwesome symbol range, so
  LV_SYMBOL_BLUETOOTH, LV_SYMBOL_OK and LV_SYMBOL_CLOSE come with it.

## 3.47 - 2026-08-31

- Fixes pairing never completing on either the oval Chromecast or the
  Google TV box. Nothing to do with the bond store, the WebConfig teardown
  or either TV: the remote was falling asleep in the middle of its own
  pairing window. Serial showed the loop plainly - "advertising for
  pairing", "suspended (light sleep)", "movement wake", "advertising for
  pairing" - so the TV kept losing the advertiser it was trying to bond
  with, and each nudge of the remote restarted the attempt from scratch.
- Both sleep paths guarded on bluetoothActivitySessionRequired(), which
  only reports an established BLE activity. An open pairing window is not
  one, so pairing sailed past the guard and enterLowPowerWait() called
  stopBluetoothRadio(), stopping the advertising the TV needed. Note that
  bluetoothRuntimeRequired() \*does\* return true for blePairingMode - the
  stack was allowed to run, it was just being suspended out from under
  itself by a different code path.
- Adds bluetoothPairingWindowOpen() and guards light sleep and deep sleep
  with it. The display is still allowed to sleep during pairing, since that
  costs nothing and the radio is what matters. The hold is bounded by the
  existing 3 minute blePairingUntilMs window and ends the moment
  bleConnected goes true, so it cannot keep the remote awake indefinitely.
- The light sleep hold logs once per window rather than every loop, and the
  deep sleep deferral line gained a pairing= field.

## 3.46 - 2026-08-31

- Diagnostics for pairing getting stuck with no message on screen or on
  serial. No behaviour change; this build only makes the two silent paths
  speak up, because both of them currently fail by doing nothing.
- applyBluetoothState() now reports every input to its shouldRun decision
  when it declines to start the stack. Previously, deciding not to run was
  indistinguishable from running fine: startBluetoothPairing() sets
  blePairingMode and calls this, and if shouldRun came out false the
  function returned silently and the pairing spinner stayed up for ever.
  webConfigPausedBle is in that set and is cleared in exactly one place -
  openSettingsView() leaving the QR page - so it is the one most likely to
  be stuck on.
- The stack init is now bracketed and timed. BLEDevice::init() ends with an
  untimed `while (!m_synced)` spin waiting for the NimBLE host to sync, and
  deinit() clears m_synced. Until 3.44 that ran once per boot; the WebConfig
  teardown made it a repeating cycle, so a host that does not resync now
  parks the calling task there for ever with the UI frozen. If that is what
  is happening, "initialising stack..." will print with no completion line
  after it.

## 3.45 - 2026-08-31

- Fixes the panic 3.44 introduced. Opening WebConfig during an active BLE
  activity died with "CORRUPT HEAP: Bad tail" and an assert in
  multi_heap_free. The decoded backtrace put the fault in the NimBLE host
  task, not in the teardown call itself:
    ble_hs_hci_evt_disconn_complete -> ble_gap_rx_disconn_complete
      -> ble_gap_conn_broken -> BLEServer::handleGATTServerEvent
        -> BLEServer::removePeerDevice -> map::erase -> operator delete
- BLEServer::disconnect() only requests the link drop; the disconnect lands
  later on the host task, which calls back into removePeerDevice(),
  onDisconnect() and BLESecurity::resetSecurity(). 3.44 deleted the server
  out from under that. The old code's delay(120) had been covering exactly
  this, and 3.44 moved the teardown in front of it.
- BLEDevice::deinit() cannot fence this itself: it deletes m_pServer before
  it calls nimble_port_stop(), so the host task is still live while the
  server it is writing to is freed. The wait therefore has to happen before
  deinit is called at all.
- shutdownBluetoothStack() now waits for bleConnected to clear (600ms cap,
  and it logs how long it took or that it timed out) before touching
  anything. removePeerDevice() runs before onDisconnect(), so that flag
  dropping proves the map erase is already done; a 150ms settle covers the
  rest of the event handler, and advertising is stopped again afterwards
  because the disconnect handler can restart it.
- Teardown order swapped: deinit() first, then the two objects the library
  does not own. nimble_port_stop() inside deinit() is what guarantees
  nothing can call into any of it again.

## 3.44 - 2026-08-31

- WebConfig after a BLE activity: 3.43 was not enough. The heartbeat came
  back at heap=8,872 bytes, dipping to 5,140 while serving, so moving the
  command bindings to PSRAM bought about 9.6kB and BLE plus Wi-Fi took it
  straight back. The reason is that pausing BLE never released any memory:
  stopBluetoothRadio() stops advertising and drops the link, but leaves the
  NimBLE host and the BT controller initialised and still holding their
  internal-RAM allocations. Wi-Fi and the web server can only allocate from
  internal RAM, so a suspended-but-initialised stack starves them exactly as
  much as a busy one.
- Entering the WebConfig page now calls the new shutdownBluetoothStack(),
  which deletes the objects the library does not own (BLEHIDDevice and
  BLESecurity - the HID destructor is empty and BLESecurity owns nothing, so
  both are safe, and leaking one of each per session would defeat the
  point), then calls BLEDevice::deinit(false) to release the host and
  controller for real. Leaving the page rebuilds everything through the
  existing applyBluetoothState() path, which already handles bleReady being
  false by recreating the server, the HID device and the ATVV service.
- deinit(false), not deinit(true), and the distinction matters: passing true
  calls btMemRelease(BT_MODE_BLE), which hands the controller's static
  region to the heap permanently and blocks re-init until a reboot. Correct
  for deep sleep, fatal here, because leaving WebConfig has to bring BLE
  back.
- BLEDevice::deinit() deletes the BLEServer, so bleServer, the HID report
  characteristics and every ATVV pointer dangle the instant it returns. All
  of them are cleared in one place, along with the per-connection ATVV state
  (subscriptions and atvvAudioStarted) that is meaningless without them.
- The transition now prints free heap before and after the release, so the
  size of the win is measured rather than assumed, and the WebConfig server
  prints heap on listen and on stop.
- Voice search after a reconnect: the refusal path said only "Chromecast
  audio notifications are off". It now prints the RX and CTL subscription
  state along with connected and bonded, because the existing "ATVV
  subscriptions:" line only logs on a change - so a reconnect that comes up
  with notifications already off printed nothing at all, which is why the
  reconnect logs were silent about it. Diagnostic only; no behaviour change
  on that path yet.

## 3.43 - 2026-08-31

- Found why WebConfig is unreachable after a BLE activity, using 3.41's
  heartbeat. It is not Wi-Fi and not a hang: the worker loop was running
  normally at roughly 500 iterations a second while free internal heap sat
  at 10,636 bytes. lwIP accepts the TCP connection - port 80 answers in 9ms
  from outside - but the HTTP server cannot allocate what it needs to read
  the request and reply, so the socket is accepted and then nothing
  happens. Same boot had reported 164,652 bytes free before the activity
  started.
- Moved PageUi::commandBindings from internal RAM to PSRAM. As a fixed
  array it occupied MAX_DEVICE_COMMANDS \* 12 bytes in each of the four page
  slots: 9,600 bytes of the heap the Wi-Fi driver and HTTP server allocate
  from. 7,200 of those were added by 3.26 raising the command ceiling from
  50 to 200 - a cost measured and noted at the time as a risk, and this is
  that risk arriving. The bindings are only read while rendering a page, so
  PSRAM is the right home; there are 7MB of it free and the internal heap
  is better spent on the radio. Static internal RAM: 37.5% -> 34.6%.
- Allocated with the other runtime tables so a failure is caught there
  rather than as a null dereference during a render.
- Whether ~9.6KB is enough on its own is not yet known: BLE and Wi-Fi
  running together are what consume the bulk of it. The heartbeat reports
  free heap every 5 seconds, so the next capture answers that directly
  rather than by inference.

## 3.42 - 2026-08-31

- Fixed being unable to re-pair after deleting a pairing. NimBLE stores at
  most CONFIG_BT_NIMBLE_MAX_BONDS (3) peers; once full it cannot write a
  new peer's record and reports ble_store_config_write_rpa_rec rc=27
  (BLE_HS_ESTORE_CAP), seen on hardware. There is no error on screen for
  this - pairing just never completes, or completes while the voice service
  never starts.
- Two changes so that state is both visible and escapable:
    \* startBluetoothPairing() now counts the stored bonds, logs the count,
      and clears the store if it is already at the limit - making room
      before advertising rather than failing part way through a pairing.
    \* The Forget button is no longer hidden when bleBonded is false. That
      flag is cleared the moment a pairing is deleted, while the NVS
      records that actually consume the 3-bond limit remain. Hiding the
      button left those records with no way to be removed, which is
      precisely how a remote reaches "I deleted it and now I cannot
      re-pair" with nothing on screen to explain it. It now reads
      "Clear pairing data" when nothing is bonded.

## 3.41 - 2026-08-31

- Added a heartbeat to the WebConfig HTTP worker while investigating
  WebConfig being unreachable after a BLE activity. What the network says
  about that state, measured against the remote rather than guessed:
    \* ARP resolves, and the MAC is an Espressif one - the remote is on the
      LAN at layer 2
    \* TCP to port 80 connects in 9ms - the listener is genuinely up, and
      "WebConfig server: listening on port 80" was truthful
    \* an HTTP request then returns ZERO bytes and hangs indefinitely
    \* ICMP does not answer either
  So this is not a Wi-Fi failure and not a failure to start the server, as
  it had appeared from the LCD side. lwIP accepts the connection while the
  worker loop does not process it.
- From outside there is no way to tell whether the task is wedged inside
  handleClient() or has stopped running, and those need opposite fixes. The
  loop now counts iterations and reports every 5s with free heap and
  sdReady, and separately reports any single handleClient() call taking
  over a second. A counter that keeps climbing while requests hang means
  handleClient() is the problem; a counter that stops means the task is
  blocked or gone.
- Deliberately no speculative fix here. Raising the worker's priority (it
  is 1, against the ATVV audio task's 2 on the same core) is the obvious
  guess, but the audio path only just started working correctly and is not
  worth destabilising on a hunch that the next log can confirm or kill.

## 3.40 - 2026-08-31

- Matched Google's ATVV 1.0 audio format properly, from the spec rather
  than from what happened to work.
- THE ADPCM NIBBLE ORDER WAS WRONG, and had been for the life of this
  feature. The encoder packed "low | (high \<\< 4)", putting the FIRST sample
  of each pair in the low nibble; ATVV specifies HIGH nibble first. Every
  sample pair therefore arrived transposed. That is not a subtle loss: IMA
  ADPCM is differential, so each sample decodes against the predictor state
  the previous one left, and swapping them makes the decoder track a signal
  that was never sent. This corrupts the stream at 8kHz as much as at
  16kHz, and is the most likely reason recognition stayed poor after the
  capture path had been measured clean (495 frames, 0 underruns).
- Added ADPCM 16kHz (codec 0x02), with 160-byte frames every 20ms - the
  spec's preferred framing, and exactly 320 samples of 16kHz audio at
  64 kbit/s. The microphone has always sampled at 16kHz and was being
  decimated to 8kHz, so this stops discarding half the captured bandwidth,
  including the top octave where fricatives live.
- Fewer, larger notifications is also better for the radio: 50 per second
  instead of 200. The occasional BLE_HS_ENOMEM at the old rate was mbuf
  pressure, and this reduces the packet count fourfold at double the data.
- Requests an ATT MTU of 247 at BLE init. Nothing ever asked for more than
  the default 23 (20 bytes of payload), so a 160-byte notification could
  never have fitted and 16kHz would have silently fallen back forever.
- Falls back to 8kHz cleanly and deliberately: 16kHz requires the host to
  advertise codec 0x02/0x03, spec version 1.0, AND a negotiated MTU of at
  least 163. Any of those missing keeps the old format, which is the spec's
  own documented bandwidth fallback. Guessing wrong here costs silence, not
  just quality, so all three are checked and the decision is logged.
- The bundled test phrase is 8kHz data in flash, so a test stream forces
  8kHz framing regardless of negotiation - otherwise it would be announced
  as 16kHz and decoded at twice its real rate.
- Verified the packing and geometry against the spec before shipping:
  first sample lands in the high nibble, and 160 bytes / 20ms works out to
  320 samples and 64 kbit/s exactly.

## 3.39 - 2026-08-31

- Made the ATVV opcode names direction-aware. 0x0A is AUDIO_SYNC when the
  remote sends it and GET_CAPS when the host does, and the name lookup did
  not know which way a packet was going - so every outgoing AUDIO_SYNC
  printed as "GET_CAPS". Reading a log, that looks exactly like the host
  asking for capabilities, and it sent this investigation the wrong way
  more than once: the host's real GET_CAPS arrives at connection time, not
  during a voice press, so a capture taken around the button press contains
  no host traffic at all and the only "GET_CAPS" in it is the remote's own
  notify.
- Outgoing CTL notifies now log as AUDIO_SYNC; only genuine TX writes from
  the host log as GET_CAPS.

## 3.38 - 2026-08-31

- Fixed Settings > About disappearing from the menu, a regression from
  3.28. renderSettingsHomeOmote() sizes its card from a hardcoded
  "const int rowCount = 9", and adding the Dock row made ten. The card was
  left exactly one row short, so About was drawn outside its bounds and was
  simply not there. The classic menu style was unaffected - it positions
  rows absolutely inside a scrolling container, which grows on its own.
- Only the OMOTE style carries this hazard, because the card height is
  fixed at construction and cannot notice a row being added. Noted in a
  comment beside the constant, with the ten rows listed, so the next person
  to add one sees what has to change with it.

## 3.37 - 2026-08-31

- Log the host's GET_CAPS decoded and verbatim. Recognition is still poor
  with a healthy stream (a live capture reported 495 frames sent and 0
  underruns, with a single notify failure), so what is left is the audio
  content rather than the transport - and the largest remaining lever is
  that the microphone samples at 16kHz while ATVV is told the codec is
  ADPCM 8kHz, so half the captured bandwidth is discarded before it is
  ever encoded.
- Whether 16kHz can be used depends on what the host advertises, and this
  firmware has never looked. GET_CAPS bytes 3-4 sit between the version and
  the interaction-model byte already read at [5], and in the ATVV messages
  seen so far they carry the supported-codec field. That reading is an
  inference, so the raw bytes are printed alongside the decode - the log is
  correct even if the interpretation is not.
- Nothing about the audio path changes here. Moving to 16kHz would double
  the frame rate at the negotiated 20-byte frame size, and rc=6
  (BLE_HS_ENOMEM) still appears occasionally at the current rate, so it is
  not a change worth making on a guess about which codecs are on offer.

## 3.36 - 2026-08-31

- Validate a staged firmware image BEFORE erasing the OTA partition.
  "Could Not Activate The Firmware" is what Update reports when every byte
  was written but esp_ota_set_boot_partition() refused the result, and it
  names no cause. On hardware it turned out the staged file was 2433116
  bytes while the .bin being installed (3.35) is 2440208 - 7092 bytes lost
  silently in transfer. Nothing detected that: the legacy
  /api/firmware/stage path checks only that the first byte is 0xE9 and the
  total is under a cap, so a short upload is committed and only fails much
  later, after a full erase-and-write cycle, with a message that points
  nowhere.
- An ESP32 image describes its own length - a 24-byte header then
  segment_count records of (load_addr, length, data). Walking that table
  costs nothing and catches truncation, a wrong-chip binary, or a factory
  image offered where an app image belongs. A short image is now refused up
  front with the staged byte count in the message, so the next failure says
  "the upload was truncated" instead of "could not activate".
- Also checks the chip id is 0x0009 (ESP32-S3). A .bin for another target
  writes perfectly and then cannot be activated, which is indistinguishable
  from corruption without this check.

## 3.35 - 2026-08-31

- Fixed Forget pairing not actually emptying the bond store, and the
  NimBLE "ble_store_config_write_rpa_rec rc=27" that followed from it.
  rc=27 is BLE_HS_ESTORE_CAP - store capacity exceeded, not a write error.
  CONFIG_BT_NIMBLE_MAX_BONDS is 3, so a store that is not really being
  cleared fills after a few pair/forget cycles, and NimBLE can then no
  longer record a peer's resolvable address.
- The cause was in 3.31's own fix. It used
  Preferences::begin("nimble_bond", false) and treated a true return as
  proof the namespace existed - but begin() in read-write mode CREATES a
  missing namespace and always returns true. It could have been clearing
  nothing and still logging "erased (ok)". The pairing disappeared from the
  UI only because bleBonded was set false alongside it, which made a
  cosmetic fix look like a real one.
- Now uses the NVS API directly: nvs_open(..., NVS_READONLY) returns
  ESP_ERR_NVS_NOT_FOUND for a namespace that genuinely is not there, which
  is a real existence test, then nvs_erase_all() + nvs_commit(), then
  reopens read-only to confirm. The log reports the actual result and
  whether the namespace survived, instead of asserting success.

## 3.34 - 2026-08-31

- Rebuilt the microphone signal chain. Recognition was far worse than a
  real Chromecast remote, and two defects in the old capture loop explain
  most of it:
    \* Keeping every second sample is decimation with no anti-alias filter.
      Everything above 4kHz in the 16kHz capture folded straight back into
      the 0-4kHz band. Measured on the old chain: a 4/5/6/7kHz tone came
      through at full amplitude, indistinguishable from real speech.
      Fricatives - s, sh, f, t - carry most of their energy up there, so
      the damage landed on exactly the consonants a recogniser depends on,
      and no later stage can undo it.
    \* ">> 14" on a 24-bit sample left-justified in a 32-bit I2S word is a
      12dB gain, and constrain() then hard-clipped at a quarter of full
      scale. Ordinary speech clipped, and clipping makes broadband
      harmonics which then aliased as well.
- New chain per sample: DC blocker (one-pole, ~20Hz - MEMS mics carry a
  large offset that otherwise eats ADPCM dynamic range), 12dB gain with a
  soft knee at 75% instead of a wall, then a 23-tap windowed-sinc low-pass
  at 3.4kHz. Every one of the 80 captured samples is filtered; only then is
  every second one kept. Filter and DC state are file-scope because they
  have to run continuously across frames - resetting per 5ms frame would
  inject a step discontinuity 200 times a second.
- Verified against the real fixed-point maths rather than assumed. Speech
  band unchanged (-0.0dB at 1-2kHz, -2.2dB at 3kHz); alias rejection now
  -38dB at 4kHz, -43dB at 5kHz, -48dB at 6kHz, -56dB at 7kHz, against 0dB
  for all of them before. A constant input settles to exactly 0, so the DC
  blocker works.
- Still 8kHz ADPCM. Whether the codec itself can be raised to 16kHz depends
  on what the host advertises in its GET_CAPS, which the firmware logs but
  has not been captured yet - the mic already samples at 16kHz, so that
  change would be a decode-side negotiation, not a capture change.

## 3.33 - 2026-08-31

- Instrumented the firmware installer after repeated "install failed"
  reports that carried no usable detail. What is already established: the
  .bin is structurally valid (7 segments, all in range, correct ESP32-S3
  chip id, SHA appended - checked byte by byte off the build output), and
  the upload arrives intact (the chunked path verifies both byte count and
  CRC-32 end to end, and logged "committed received=2438896", the exact
  file size). Despite that, esp_ota_end() reports "invalid segment length
  0xba4707b2" - garbage where a segment header should be.
- handleFirmwareInstall() previously reported one generic message at the
  very end, so a failure in begin(), mid-write or at verification all
  looked identical. It now logs the staged size and free heap up front,
  reports Update.begin() failure separately with its error string, detects
  a short write with its offset, and refuses an image where the bytes that
  reached flash do not equal the staged size - a silent short read leaves a
  truncated image that still has a valid header, which is exactly the shape
  of this failure.
- Calls Update.abort() before beginning. Update is a singleton and a
  previous aborted attempt can leave state that makes begin() misbehave;
  "tried a lot of times" makes that worth eliminating.
- Read buffer 1KB -> 4KB to match the flash sector the OTA writer works in.

## 3.32 - 2026-08-31

- Fixed the Chromecast cutting Voice Search off part-way through a
  sentence. When an I2S read missed its window the firmware filled the gap
  with encoded silence. Silence is real audio content to a speech
  recogniser - mid-sentence it is indistinguishable from the user going
  quiet, so Google's endpointer closed the microphone and stopped
  listening. The stream was being told to stop by its own filler.
- Misses were near-inevitable rather than exceptional: the capture buffer
  was 4 x 80 samples = 20ms at 16kHz, while the audio task consumes 80
  samples every 5ms. That is exactly real time, leaving 20ms of total slack
  for BLE notifies, LVGL redraws and SD work. Raised to 8 x 240 = 120ms,
  and the read timeout from 12ms to 20ms.
- A missed read now sends nothing at all instead of fabricated silence. A
  brief hole in the packet stream is something the decoder rides out; audible
  silence is not.
- Added a capture-underrun counter, reported with the frame count when a
  stream ends, so how often this happens is now measurable instead of
  inferred.
- Corrected the Forget pairing log line, which still claimed the Bluetooth
  stack "will be started to clear bonds" - 3.31 erases NVS directly and
  never starts it.

## 3.31 - 2026-08-31

- Fixed 3.30's Forget pairing doing nothing at all ("forget pairing
  abandoned - Bluetooth stack would not start"). 3.30 tried to start BLE so
  the bond store would exist, but applyBluetoothState() only starts the
  radio when bluetoothRuntimeRequired() is true - a live BLE activity or an
  open pairing window - and refuses outright while webConfigPausedBle is
  set. Wanting to delete a bond satisfies none of those, so it could only
  ever time out. Starting the stack was the wrong idea entirely.
- Bonds are NVS records and outlive the radio, so with the stack down they
  are now erased in place from NimBLE's "nimble_bond" namespace, and only
  through ble_store_clear() when the host genuinely exists. The NVS branch
  reports whether the namespace was even there rather than assuming, since
  a silent success is the exact failure this whole sequence began with.
- Every remaining BLE call on this path is guarded on bleReady, including
  the trailing stopAdvertising() that produced the original
  "BLE is not initialized" line.

## 3.30 - 2026-08-31

- Fixed 3.29's Forget pairing still crashing the ESP32: Guru Meditation
  LoadProhibited, EXCVADDR 0x44, immediately after "forget pairing
  requested". The serial log showed the real precondition one line earlier -
  "BLE is not initialized" from stopAdvertising(). With Bluetooth off, or
  the radio torn down for a WebConfig session, there is no NimBLE host, so
  3.29's deferred handler saw bleConnected false, ran on the very next
  loop() pass, and called ble_store_clear() into a host that does not
  exist. 3.28 crashed for a context reason and 3.29 for a lifetime one;
  both looked like "Forget pairing reboots the remote".
- The whole path is now guarded on bleReady. Nothing touches the BLE API
  when the stack is down, and because bonds live in NVS and outlive the
  radio, the handler starts Bluetooth (once, not per loop pass) and clears
  on a later pass rather than skipping the request - silently doing nothing
  is what the original 3.27-and-earlier bug already did. The bound is 6s,
  enough to cover BLEDevice::init() from cold, after which it gives up
  loudly instead of retrying forever.

## 3.29 - 2026-08-31

- Fixed 3.28's Forget pairing rebooting the ESP32. 3.28 called
  ble_store_clear() directly from forgetBluetoothPairing(), which runs in
  two contexts that must not touch NimBLE host state: an LVGL event
  callback on core 1, and the HTTP Bluetooth action handler on core 0. It
  also blocked that callback in a delay() loop waiting for the disconnect,
  and tried to delete keys while the link could still be up - NimBLE will
  not remove a bond an active connection is using.
- Split into a request and a completion, matching how bleBondStateSavePending
  and bleDeviceProvisionPending already defer work out of callback context
  here. forgetBluetoothPairing() now only stops advertising, drops the link
  and raises a flag; serviceForgetBluetoothPairing(), called from loop() via
  serviceBluetooth(), does the actual clear once the disconnect has landed,
  with a bounded 1.5s wait so a peer that never acknowledges cannot leave
  the Forget button silently doing nothing.

## 3.28 - 2026-08-31

- Fixed "Forget pairing" not actually forgetting: the remote disconnected,
  reported success, and then the peer reconnected using keys that were
  still in NVS. Same root cause as 3.27's connection-parameter bug -
  the bond removal was inside #if defined(CONFIG_BLUEDROID_ENABLED) and
  this is a NimBLE build, so it never compiled. Nothing removed the bond
  at any point. Replaced with ble_store_clear() under CONFIG_NIMBLE_ENABLED,
  Bluedroid kept for other builds, and an unrecognised stack is now a hard
  #error rather than a silent no-op. Advertising is stopped and the link
  dropped (with a bounded wait for the disconnect to land) BEFORE the keys
  go, since NimBLE will not delete keys still in use by a live connection.
  blePeerAddressValid is cleared too.
- Moved ESP-NOW out of Settings > Debug into its own Settings > Dock page.
  It sat under Debug while it was an experiment; it is a real feature now,
  and burying dock pairing among touch and display diagnostics both hid it
  and implied it was a developer toggle. Both menu styles updated, and the
  classic Debug page's driver section moved up 100px to close the gap the
  two removed rows left.
- Fixed the ESP-NOW device picker staying on screen after navigating away.
  It is parented to screenRoot rather than content so it can float above
  the page, which also means renderSettingsPage()'s rebuild of content
  could not remove it and it survived as a panel stuck over whatever page
  came next. openSettingsView() now closes it on any view change, and
  cancels the scan behind it so the radio is not left searching invisibly.

## 3.27 - 2026-08-30

- Fixed Voice Search sending no audio at all to a 2020 "Chromecast with
  Google TV", while the same build worked on a Google TV Streamer. A
  serial capture showed every single audio frame failing with
  ble_gatts_notify_custom rc=6 - BLE_HS_ENOMEM - so the peer genuinely
  received nothing, which is why even the pre-recorded test phrase
  produced "nothing was received" there.
- Root cause: requestBluetoothConnectionProfile() was wrapped entirely in
  #if defined(CONFIG_BLUEDROID_ENABLED), with a bare (void)idle in the
  #else. This firmware builds against NimBLE
  (CONFIG_BT_NIMBLE_ENABLED=y in the framework sdkconfig), so that branch
  was never compiled and the remote never requested connection parameters
  at any point in its life - the link simply ran at whatever interval the
  peer chose. The Streamer happens to choose something fast enough for a
  20-byte ATVV frame every 5ms; the older Chromecast chooses a slower one,
  NimBLE's mbuf pool (MSYS1_BLOCK_COUNT=12) drains, and every notify is
  refused from then on. Nothing in the ATVV negotiation was wrong.
- Rebuilt it as requestBluetoothConnectionProfileMode() with a real NimBLE
  path (requestConnParams(conn_handle, ...)), keeping the Bluedroid path
  for any future build, and made an unrecognised stack a hard #error
  instead of a silent no-op - that silence is what hid this.
- Added a third connection profile for voice: 7.5-15ms interval, latency 0,
  requested on AUDIO_START and released back to the responsive profile in
  atvvStopAudio(). Latency has to be 0 for a continuous stream, because a
  non-zero value lets the peer skip connection events entirely.
- Fixed live microphone audio arriving with chunks missing (reported as
  "jumbled", and separate from the above - it affects the Streamer too).
  The audio task scheduled each frame with millis() + 5ms AFTER sending the
  previous one, so the true period was 5ms plus the I2S read and BLE notify
  time. The remote therefore produced audio slower than real time while the
  microphone kept filling at a fixed rate, overrunning the capture buffer.
  The schedule now advances from the previous deadline, with a resync if it
  ever falls more than four frames behind rather than burst-sending a
  backlog into the same BLE buffers that caused the original failure.

## 3.26 - 2026-08-30

- Fixed a command added to a file-backed (IRDB) device from WebConfig
  being sendable from the LCD but not from WebConfig itself, which
  reported "Device command was not found". The .ir file on the card was
  written correctly, but the HTTP upload handler never reloaded the
  runtime model - unlike the USB .ir import path, which has always called
  loadRuntimeConfig() after writing. So the running model, and the command
  ids WebConfig tests against, stayed pre-edit until something else
  happened to reload. handleDeviceFileUploadData() now reloads on success
  too, so both import routes behave the same.
- Raised MAX_DEVICE_COMMANDS from 50 to 200. 50 was not a safe headroom
  number, it was landing exactly on real hardware: a full ONKYO TX-NR616
  map is 50 commands, so that device could not take a single added button.
  Devices live in PSRAM (ps_malloc, 8MB), and this is a fixed array inside
  Device, so the extra ceiling costs roughly 12 devices \* 150 \* sizeof
  (DeviceCommand) - a few hundred KB against 8MB. Changed to uint16_t
  because 200 no longer reads naturally as a uint8_t bound.
- A ceiling still exists because the array is fixed; anything past it is
  dropped when the file is re-read, so WebConfig 2.49 refuses at the same
  number rather than appearing to accept commands the firmware will
  silently discard.
- Measured cost, not assumed: internal RAM went 33.7% -> 35.9% (+7,200
  bytes). That is not the device model, which is in PSRAM - it is the
  global PageUi pageUi[4], where each slot carries
  UiCommandBinding commandBindings[MAX_DEVICE_COMMANDS] at 12 bytes each:
  4 \* 150 \* 12 = 7,200 exactly. Internal RAM matters here because the
  Wi-Fi driver needs it (see 1.28's white-screen reboot loop), so it was
  worth pinning down rather than waving through. ~210KB internal remains
  free. If Wi-Fi or BLE ever destabilises after this, halving
  MAX_DEVICE_COMMANDS to 100 halves that 7.2KB and still doubles the old
  ceiling.

## 3.25 - 2026-08-22

- Root-caused and fixed the activity slide-to-open thumb not "grabbing"
  on a fast swipe, using 3.24's diagnostic touch log against real
  hardware: touch reads land roughly every 62ms in practice (LVGL's own
  indev default is 30ms - loop() isn't keeping up with it), and every
  failed grab's first captured touch sample was already 10-30px past
  the ~22-40px icon on X (Y barely moved) - the actual touch-down was
  almost certainly on the icon, but by the time the coarse polling
  caught up, the finger had already slid past it, so LVGL never saw a
  PRESS land on the thumb and the drag never started at all.
- Fixed with a new invisible "grabZone" object per activity row,
  thumbSize+70 wide but exactly thumbSize tall (matching the visible
  thumb's height, not more) - carries the click/drag/release handling
  instead of the small visible thumb. Deliberately not
  lv_obj_set_ext_click_area(): that pads all 4 sides equally, and these
  cards sit only ~6-8px apart, so a same padding generous enough to
  cover the ~30px horizontal overshoot would have bled vertically into
  the row above/below and let a touch intended for a neighbouring
  activity graze this one's thumb instead. grabZone only widens
  horizontally, where the overshoot actually happens.
- activitySliderEvent() already computes the thumb's position from the
  live touch point on every PRESSING event via lv_indev_get_point(),
  not from the object that was clicked, so redirecting the event
  source to grabZone (thumb itself no longer clickable) doesn't change
  the drag feel at all once it's grabbed - only makes it reachable by a
  fast swipe. Applied to both activity slider builders
  (renderActivitiesPage() and the nested-tile variant).

## 3.24 - 2026-08-22 - Diagnostic build only

- Investigating a reported "click, hold, slide" symptom: a quick
  tap-and-drag isn't recognised as a slide, but pressing, pausing, then
  sliding works. Debug > Touch's live overlay showed a visible gap
  between the trail's first and second dot, tight spacing after that -
  but addTouchTrailPoint() throttles its dots to one every 70ms
  specifically for the visual overlay, so that spacing doesn't actually
  reflect real touch-read cadence and isn't reliable evidence either
  way.
- Added unthrottled Serial logging of every accepted touch PR/REL
  sample with its millis() timestamp and delta from the previous
  sample (gated on the same Debug > Touch toggle, so it stays silent
  normally). This will show whether a real gap exists in the raw touch
  reads right after touch-down specifically, or whether reads are
  arriving at a normal steady rate and the "click, hold, slide" feel is
  coming from somewhere else (LVGL's own scroll-start threshold, a
  redraw stall, etc). No behavioural change in this build - logging
  only.

## 3.23 - 2026-08-22

- Added face-down auto-sleep: placing the remote screen-down for more
  than 800ms now puts the display into light sleep immediately, rather
  than waiting for the normal screen-timeout to elapse. Entering light
  sleep this way also arms the existing deep-sleep countdown exactly as
  the normal timeout path does - enterDisplaySleep() already sets
  nextDeepSleepAttemptMs from deepSleepMinutes, so no separate timer
  was needed for that half of the request.
- The Z-axis threshold (+700) was set from real hardware readings, not
  guessed: Settings > Debug > Accelerometer's existing live overlay was
  used to confirm this unit reads Z ~ -900 screen-up and Z ~ +900
  screen-down at rest, before picking a threshold with margin either
  side of on-edge/vertical orientations. serviceFaceDownSleep() samples
  the LIS3DH every 50ms (not every loop() tick) while awake, and resets
  its sustained-orientation timer immediately on any reading below the
  threshold, on a failed read, or once already asleep.

## 3.22 - 2026-08-22

- Fixed the red physical-nav focus outline showing up on the settings
  menu even when it was reached by a normal touch tap/swipe, not the
  Stop+Forward physical combo - confirmed on real hardware today.
  renderSettingsPage() was unconditionally treating "a settings screen
  just appeared" as activity, resetting physicalNavLastKeyMs to now and
  forcing physicalNavOutlineHidden false on every single render - touch
  entry included. physicalNavFocusChanged() then compounded it: LVGL
  auto-focuses the first row the instant it's added to the group during
  that same render, and the focus callback started the breathing
  animation unconditionally on every focus change, again with no
  distinction between a genuine physical D-pad move and that automatic
  first-row focus.
- Fixed by removing the forced reset in renderSettingsPage() entirely -
  physicalNavLastKeyMs is already kept current by serviceKeypad()'s
  existing "if (pressed) physicalNavLastKeyMs = now" on every physical
  button press while Settings is showing (that already covers the
  Stop+Forward combo that enters it and any D-pad/OK/Back press
  afterwards), so no separate reset was actually needed - and by making
  physicalNavFocusChanged() check that same recency before starting the
  breathing animation, rather than starting it unconditionally on every
  focus change. A focus change with no physical button pressed in the
  last 2s (touch tap/swipe into Settings, or a same-screen rebuild
  triggered by a touch toggle) now sets the newly-focused row's outline
  width straight to 0 instead of ever animating it visible.

## 3.21 - 2026-08-22

- Fixed a second, separate source of BuyDisplay touch latency left over
  after 3.20 - confirmed still present on real hardware today.
  lvTouchRead()'s own "require one confirming read at a similar
  position before accepting a new touch-down" debounce (a ghost-touch
  guard against electrical noise, distinct from readTouchSample()'s
  double-read match loop fixed in 3.20) was still running
  unconditionally for every panel - it costs one full LVGL indev poll
  cycle of latency on every touch-down, on top of whatever
  readTouchSample() itself takes. Now also gated on
  displayModuleChoice == 0 (Adafruit only), matching 3.20's fix -
  BuyDisplay's first touch-down read is accepted immediately.

## 3.20 - 2026-08-22

- Removed the "Touch Driver" dropdown (Adafruit/FT5x06/BuyDisplay) and
  the touchDriverChoice setting entirely, along with its NVS key
  ("touchDrv") and the now-dead LovyanGFX Touch_FT5x06 attach path
  (attachLgfxTouch()/lgfxTouch member). With the BuyDisplay panel now
  confirmed working over Wire, both remaining code paths under this
  dropdown (Adafruit and BuyDisplay) had been byte-for-byte identical
  since 3.09/3.17 - the option never did anything. FT5x06 was a
  genuinely different code path (bypassed Wire via LovyanGFX's own
  driver) but nothing in this project's hardware history since 2.09 has
  used it, so it goes too rather than leaving unreachable dead code
  behind. readTouchSample() no longer branches on it at all - one Wire-
  based read path, used unconditionally.
- Fixed the multi-millisecond delay before a BuyDisplay touch registers.
  readTouchSample()'s 5x back-to-back double-read match loop (added in
  2.38 specifically to filter ghost touches reported on the Adafruit
  panel) was still running for every touch regardless of which panel is
  fitted - each retry is a real I2C round-trip, so genuine BuyDisplay
  touches were being held for several extra reads before being
  accepted, even though BuyDisplay has shown no ghost-touch symptoms.
  Now gated on displayModuleChoice == 0 (Adafruit only, via the
  existing Settings > Debug > Module dropdown) - BuyDisplay accepts a
  touch on the very first matching read.

## 3.19 - 2026-08-22

- Fixed keypad-adjusted sliders on the Display and Buttons pages
  visibly moving their number label but never actually applying or
  saving - confirmed on real hardware today via Gamma specifically,
  same bug class in both places. displaySliderEvent()/buttonSliderEvent()
  both gated their real work (rebuildDisplayColourLut() for Gamma/
  Saturation, and saveSettings()/scheduleRuntimeSettingsSave() for
  every slider on both pages) behind LV_EVENT_RELEASED - correct for a
  touch drag, which fires VALUE_CHANGED continuously and RELEASED only
  once when the finger lifts, but LVGL's keypad indev never sends
  RELEASED for anything except LV_KEY_ENTER (confirmed directly in
  indev_keypad_proc - only ENTER's release branch calls
  lv_event_send(..., LV_EVENT_RELEASED, ...)). A D-pad Left/Right press
  was moving the underlying variable and the label (both driven by the
  unconditional VALUE_CHANGED branch above), then silently never
  reaching the RELEASED-gated commit at all.
- Fixed by also checking lv_indev_get_type(lv_indev_get_act()) ==
  LV_INDEV_TYPE_KEYPAD in both handlers and running the same commit
  logic immediately when true. This does not touch touch behaviour at
  all - a keypad press has no drag-vs-final-value distinction the way
  a touch drag does (each press is already one complete, atomic
  adjustment), so there is no equivalent of "wait for the drag to
  finish" to preserve, and no risk of the LUT rebuild running dozens
  of times per interaction the way it would if this fired on every
  touch-drag VALUE_CHANGED too.

## 3.18 - 2026-08-22

- Root-caused and fixed D-pad Left/Right not adjusting a focused
  slider - confirmed on real hardware today, and it was never a
  transport problem (3.17's slider/dropdown key routing was correct).
  scrollSafeSliderEvent() - built to tell a real slider drag apart from
  a touch-scroll gesture that happens to start on top of a slider -
  listens for LV_EVENT_VALUE_CHANGED and reverts the slider straight
  back to its last committed value unless state->tracking/horizontal
  (both only ever set by a real LV_EVENT_PRESSED+drag) are true. A
  keypad LEFT/RIGHT press changes the value and fires that same event
  directly, with no press/drag ever seen first, so every keypad-driven
  change was landing in the "not a confirmed drag" branch and being
  undone immediately - the value visibly changed for a fraction of a
  frame and then silently reverted. Fixed by checking
  lv_indev_get_type(lv_indev_get_act())==LV_INDEV_TYPE_KEYPAD in that
  handler and accepting the change outright when true: a discrete
  keypress has no scroll-vs-adjust ambiguity to resolve the way a
  touch drag does, so there's nothing to gate.
- Fixed D-pad Left/Right doing nothing when focused on a plain button
  with no built-in meaning for those keys - confirmed via the
  Soft/Hard reboot buttons sitting side by side, where LEFT/RIGHT was
  the natural thing to try and silently did nothing. New
  physicalNavFocusedWantsLeftRight() (an open dropdown, or now also a
  slider - lv_obj_check_type() against lv_slider_class) decides
  whether LEFT/RIGHT go to the focused widget itself or fall back to
  LV_KEY_PREV/NEXT, the same group-navigation keys Up/Down already
  use - so on anything that doesn't want them for itself, Left/Right
  become a second way to move between rows.
- Simplified Back/Menu/Return to Back alone (3.16) is unaffected by
  the above - Back was never mapped through this fallback.
- Fixed the focus outline still rendering LVGL's own default-theme
  blue on switches and sliders despite 3.17's colour change. The
  default theme (lv_theme_default_init, blue primary - see
  styleOmoteSwitch()'s existing comment on it) applies its own built-in
  LV_STATE_FOCUSED outline on LV_PART_INDICATOR for those widgets - a
  different part than the LV_PART_MAIN this style targeted by
  default - so both were rendering at once, and the theme's own blue
  one was what showed. addPhysicalNavFocusable() and the breathing
  animation now both apply to LV_PART_INDICATOR as well as
  LV_PART_MAIN, so red wins regardless of which part a given widget's
  theme style happens to use.
- Reduced the outline back to its original size (3px base, 2-6px
  breathing) - now red, it doesn't need the extra thickness 3.16 added
  to stand out.
- Added a 2s idle timeout: with no physical button pressed for that
  long, the outline (and its breathing animation) hides - zero width,
  animation stopped - until the next press brings it straight back by
  simply restarting the breathing animation. Tracked in
  physicalNavLastKeyMs, updated on every keypress while the settings
  page is showing and whenever a settings screen appears at all
  (renderSettingsPage()), and checked every loop() tick in the new
  servicePhysicalNavIdleHide().

## 3.17 - 2026-08-22

- Changed the physical-nav focus outline from the cyan/blue modal
  accent (60,180,220) to red (255,69,58) per request - the same red
  WebConfig already uses as its own system accent, not a new colour.
- Added "BuyDisplay" as a third Touch Driver option (Adafruit/FT5x06/
  BuyDisplay, both menu styles) per request. Every branch that reads
  touchDriverChoice already tests specifically for == 1 (FT5x06's
  native LovyanGFX attach), so value 2 falls through to the same
  Wire-based 0x38/register-0x02 read path as Adafruit with no new
  read code - this is deliberate, not an oversight: the actual
  BuyDisplay touch IC still isn't confirmed (see 3.09's changelog -
  their site blocked automated fetches), so "BuyDisplay" behaves
  identically to "Adafruit" today. It exists as a selectable, labelled
  option and a place to put a real distinction later if testing shows
  one is needed (e.g. rotated/mirrored coordinates), not as evidence a
  different chip has been confirmed or implemented.

## 3.16 - 2026-08-22

- Simplified physical Settings navigation per request: Menu and Return
  no longer do anything special - Back alone does both jobs. One press
  steps a subpage back to Settings Home; a second press, from Home
  itself, exits to Activities (what Return used to do alone). Menu (4)
  is now an unbound key while Settings is showing, same as any other
  button that isn't part of navigation.
- Fixed the sleep timer not resetting on physical button presses once
  the display was already awake. lastWakeMs (the sleep-timeout
  reference point) was previously only touched inside wakeDisplay(),
  which only runs when the display was asleep - pressing buttons on an
  already-awake remote did nothing to defer the timeout, so the screen
  could sleep during active use. Now set unconditionally on every
  press in serviceKeypad().
- Fixed the focused row's position (both which row, and the page's
  scroll offset) being lost back to the top of the screen on a
  same-screen rebuild - toggling a switch, moving a slider, the
  ESP-NOW device list refreshing, anything that calls
  renderSettingsPage() again for the screen already showing.
  renderSettingsPage() now distinguishes that from a genuine
  navigation to a different screen (settingsView vs.
  physicalNavLastRenderedView): only on a same-screen rebuild does it
  capture which registered object (by index, via a new
  physicalNavRegisteredObjs[]/physicalNavRegisteredCount pair
  addPhysicalNavFocusable() now maintains alongside the group itself)
  was focused and the content panel's scroll_y before clearing, then
  re-focuses the same index and restores the scroll position once the
  new rows finish registering. A real navigation still lands on the
  first row at the top, as before.
- Thickened the focus outline (3px base / 2-6px breathing -> 4px base
  / 3-9px breathing) and extended it to the Soft/Hard reboot buttons on
  both menu styles, which were built with plain makeButton()/
  makeOmoteButton() outside makeSettingRow()/makeOmoteRow() and so were
  never reachable by D-pad at all before this - not just thin, entirely
  unfocusable. The ESP-NOW device modal's buttons remain unwired for
  now - it wants the same separate-group treatment given to the reboot
  confirmation popup (3.13), not a quick add to the page-level group,
  and that's a large enough piece to do properly rather than rushed.
- Not fixed this round: D-pad Left/Right still not adjusting a focused
  slider. Traced through LVGL's actual source (lv_indev.c,
  lv_slider.c) and structurally it should already work the same way
  the dropdown fix (3.14) did - LV_KEY_LEFT/RIGHT are sent unconditionally
  to the focused object, and lv_slider.c's own LV_EVENT_KEY handler
  responds to exactly those keys with no gating found. No blocking
  mechanism was found by reading the source, so nothing was changed
  here rather than ship a guess - needs more detail from hardware
  (does the value visibly change at all, even slightly?) to root-cause
  correctly instead of guessing.

## 3.15 - 2026-08-22

- Fixed selecting "BuyDisplay" in Display Module (3.09) not actually
  fixing the inverted colours after reboot - confirmed on real
  hardware today. Root cause: displayInverted is persisted in two
  places, not one. NVS ("invert"), which 3.09's
  displayModuleDropdownEvent() correctly wrote; and settings{} inside
  runtime.json on the SD card, which WebConfig's own Display page
  toggle reads/writes and which applySettingsJson() treats as
  authoritative on every boot - it reads the SD copy, then
  unconditionally calls saveSettings(), which writes whatever it just
  read straight back over NVS. Since the SD copy was never touched by
  the Display Module dropdown, the very next boot silently reverted
  the NVS fix back to the stale SD value before rebuildDisplayColourLut()
  ever ran. dispDrv/touchDrv, which the Display Module row was modelled
  on, don't have this problem - they're NVS-only hardware config with
  no SD-side counterpart, so nothing overwrites them at boot.
- Fixed by also calling persistSettingsToRuntimeConfig() from
  displayModuleDropdownEvent(), writing the current in-memory
  displayInverted to the SD copy immediately - before the reboot
  confirmation prompt can even be answered - so both copies agree by
  the time the remote actually restarts.
- Not independently re-verified beyond compiling - reported back as
  still wrong if this doesn't hold up on hardware.

## 3.14 - 2026-08-22

- Fixed D-pad Up/Down doing nothing inside an open dropdown - moving
  the row focus behind it and closing the dropdown instead - confirmed
  on real hardware today. Root cause, found by reading LVGL's actual
  indev source rather than guessing: the keypad indev
  (indev_keypad_proc in lv_indev.c) only ever calls
  lv_group_focus_next()/lv_group_focus_prev() for LV_KEY_NEXT/
  LV_KEY_PREV specifically - literally every other key, LV_KEY_UP/DOWN
  included, is sent straight to whatever object is currently focused
  via lv_group_send_data() and never touches focus. D-pad Up/Down were
  mapped to NEXT/PREV (3.10) so ordinary row-to-row scrolling would
  work, which meant they could never reach lv_dropdown.c's own
  LV_KEY_UP/DOWN handling (confirmed in its source: exactly those keys
  move the highlighted option when the list is open) - the indev's
  NEXT/PREV branch moved focus to the next row before the dropdown
  ever saw the keypress.
- Fixed with physicalNavFocusedDropdownOpen(): checks whether the
  group's currently focused object is a dropdown (lv_obj_check_type()
  against lv_dropdown_class) that lv_dropdown_is_open() says is
  actually open right now. Only then does D-pad Up/Down send true
  LV_KEY_UP/LV_KEY_DOWN instead of NEXT/PREV - every other case (a
  closed dropdown, a switch, a plain row) is completely unaffected and
  still scrolls between rows exactly as before. Re-evaluated on every
  single keypress, so it self-corrects the moment the dropdown closes
  again (a selection made, or Menu/Back pressed).
- Not independently re-verified beyond compiling - reported back as
  still wrong if this doesn't hold up on hardware.

## 3.13 - 2026-08-22

- Fixed physical Settings navigation wrapping back to the top after the
  ESP-NOW row in Debug - confirmed on real hardware today. Root cause:
  only makeSettingRow()/makeOmoteRow()'s clickable rows and switches
  were ever added to physicalNavGroup (3.10). Every dropdown and every
  settings-page slider - both menu styles - was built directly with
  lv_dropdown_create()/lv_slider_create() outside those two helpers, so
  none of them were in the group at all; D-pad Down at the last
  registered row had nothing left to reach and LVGL's default group
  wrap took it back to the first item. Per the request to cover
  "switches, dropdowns, sliders, EVERYTHING": wired
  addPhysicalNavFocusable() into makeOmoteDropdownRow() (the shared
  Omote dropdown-row helper - covers Module/LCD Driver/LCD Clock/
  Buffering/Pressure/Touch/Wake in one place), makeDebugRowDropdown()
  (the 5 row-calibration dropdowns), makeMicrophoneSourceRow(), the 8
  classic-style single-dropdown debug rows (Display Module through
  Menu Style), the classic Wake dropdown, and both shared slider
  builders behind the Display and Buttons pages' sliders. The
  standalone brightness overlay slider (a touch-only popup outside the
  Settings page entirely) was deliberately left out - it isn't part of
  the Settings D-pad tree this feature covers.
- Added D-pad/OK navigation to the reboot-confirmation popup (shown
  after changing a driver/module dropdown) per request - "so I can hit
  Cancel or Reboot". LVGL's lv_msgbox already handles Left/Right
  between buttons and OK/ENTER to activate once its internal button
  matrix is keypad-focused; the only work needed was finding that
  matrix (no public accessor in this LVGL version - found by checking
  each child's type against lv_btnmatrix_class) and giving it
  somewhere to be focused. Given its own group,
  physicalNavModalGroup, swapped onto physicalNavInputDevice while the
  popup is open and back to physicalNavGroup when it closes (either
  button) - added to the same page-level group instead, the settings
  row underneath a just-opened popup would also still be reachable by
  D-pad, which doesn't make sense while a modal is up.
- Added a "breathing" idle animation to the focus outline per request -
  its width animates 2px to 6px and back (900ms each way, ease-in-out,
  infinite) via a local per-object style, which always wins over the
  shared physicalNavFocusStyle's fixed 3px so the two don't fight.
  Runs via the same lv_group_set_focus_cb() callback already handling
  scroll-into-view, on whichever object is currently focused - both
  physicalNavGroup and physicalNavModalGroup share it, so it follows
  focus into and out of the reboot popup too. Explicitly stopped
  (physicalNavStopBreathing(), deleting the anim and clearing the
  tracked target) at the same point the group itself is cleared in
  renderSettingsPage(), since the animation's target object is about to
  be deleted by the next screen's rebuild and leaving a dangling
  pointer around for the anim to tick against next would be a real
  use-after-free, not just a cosmetic glitch.
- Not independently re-verified beyond compiling - reported back as
  still wrong if any of this doesn't hold up on hardware.

## 3.12 - 2026-08-22

- Fixed the physical Settings navigation focus indicator (3.11) not
  being visible once the focused row scrolled past the bottom of the
  list - confirmed on real hardware today. LVGL does not auto-scroll a
  newly-focused object into view on its own; the outline was moving
  correctly, just off-screen. Added physicalNavFocusChanged(), wired
  via lv_group_set_focus_cb() on physicalNavGroup (set up in setup()
  alongside the group itself), which calls
  lv_obj_scroll_to_view_recursive() on whatever the group focuses -
  every D-pad Up/Down move, and the initial auto-focus when a screen's
  rows are first registered. Recursive because a row sits inside a
  card inside the scrollable content panel on the Omote menu style,
  not just one scroll container deep.
- Not independently re-verified beyond compiling - reported back as
  still not visible if this doesn't fix it.

## 3.11 - 2026-08-22

- Fixed 3.10's physical Settings navigation having no visible focus
  indicator - confirmed on real hardware today. Root cause:
  makeOmoteRow()'s row calls lv_obj_remove_style_all(), which strips
  LVGL's default theme focus outline along with everything else, and on
  makeSettingRow()'s row (which doesn't remove_style_all) the theme
  default wasn't distinct enough against this panel's own styling
  either way. Added an explicit physicalNavFocusStyle - a 3px outline
  in the same accent colour (60,180,220) already used for the ESP-NOW/
  device picker modal borders - applied via a new addPhysicalNavFocusable()
  helper that both replaces every direct lv_group_add_obj() call in
  makeSettingRow()/makeOmoteRow() and attaches the outline for
  LV_STATE_FOCUSED, so anything added to the physical-nav group is
  guaranteed visible focus regardless of what else that widget's own
  styling touches. LVGL focuses the first object added to a group
  automatically, so a row should already be highlighted immediately
  on entering Settings, before any D-pad press.
- Not independently re-verified beyond compiling - reported back as
  still not visible if this doesn't fix it.

## 3.10 - 2026-08-22

- Added physical-button Settings navigation. Holding Stop+Forward
  together, from anywhere, jumps straight into Settings > Home and
  locks touch out (lvTouchRead()'s new physicalNavTouchLocked check,
  same early-return shape as the existing pageStripRendering guard).
  While the Settings page is on screen - reached via the combo, or a
  normal touch tap into it, touch is NOT disabled in the latter case -
  D-pad Up/Down/Left/Right and OK drive a real LVGL keypad indev
  (physicalNavGroup/physicalNavInputDevice, LV_INDEV_TYPE_KEYPAD) bound
  to a group that makeSettingRow()/makeOmoteRow() now auto-populate
  with every clickable row and switch they create. Physical Menu and
  Back both jump to Settings Home - currently identical, because
  Settings has no multi-level stack today (backToSettings() already
  only ever goes to SETTINGS_HOME, touch included). Physical Return
  leaves Settings entirely for the Activities landing page and
  restores touch (exitPhysicalSettingsNav(), reusing the same
  backToSettings()-then-page-switch shape servicePageStripChange()
  already uses when swiping away from Settings).
- No physical button starts a new IR/BLE/RF command while the Settings
  page is showing, regardless of how it was entered - the press-side
  beginHeldIrCommand()/voice-search-start block in serviceKeypad() is
  now gated on !settingsPageShowing. The release side is deliberately
  NOT gated: a command whose press fired immediately before Settings
  opened (Stop and Forward's own presses, which trigger the combo but
  are not suppressed - see below) still gets a clean endHeldIrCommand()
  release, rather than being left permanently "held".
- The combo does not delay or buffer Stop/Forward's individual presses
  to detect the combo before acting - both still fire their normal
  bound command immediately, exactly as if pressed separately, in
  addition to triggering entry once both are down. Buffering to
  suppress that would add real latency to every ordinary Stop or
  Forward press just to serve a rarely-used combo; documented here as
  a deliberate tradeoff, not an oversight.
- Scope: the root Settings menu (renderSettingsHome/Omote) is fully
  wired and is what was actually exercised while building this. Every
  other settings screen built from makeSettingRow()/makeOmoteRow() gets
  the same focus/group registration "for free" since it's the same
  shared helper, but none of those screens have been individually
  walked - dropdowns, sliders and anything not built from those two
  helpers (e.g. the ESP-NOW/RF433 modals, ir/backup pickers) are not
  wired at all yet. Expect this to need real per-screen iteration once
  tested on hardware, same as every other UI feature in this project's
  history.
- Not verified on hardware yet.

## 3.09 - 2026-08-22

- Added a "Display Module" dropdown to Settings > Debug (both menu
  styles), Adafruit/BuyDisplay, alongside the existing LCD Driver/Touch
  Driver dropdowns. Confirmed on real hardware today: BuyDisplay's 2.8"
  240x320 capacitive panel comes up with colours inverted relative to
  the Adafruit panel this firmware was originally built against.
  Selecting BuyDisplay sets a matching default for the existing manual
  "Invert Colours" switch on the Display page (persisted separately as
  "invert" in NVS, unchanged) - it does not lock that switch, so it can
  still be overridden afterwards if a particular panel needs something
  different. Reboot required, same as every other panel-init choice in
  this section. Persisted as "dispMod" in NVS, preserved across a
  factory reset alongside "dispDrv"/"touchDrv".
- The requested "BuyDisplay" option for the Touch Driver dropdown is
  deliberately NOT added yet. The existing "Adafruit" touch driver
  already speaks the standard FocalTech FT5x06/FT6206/FT6236 register
  protocol (address 0x38, register 0x02, 5-byte point/X/Y read - see
  readTouchSample()), and circumstantial evidence points at this
  BuyDisplay panel using an FT6206-family chip, but this was not
  confirmed against BuyDisplay's own documentation - their site blocked
  automated fetches. Writing a distinct touch driver for an unconfirmed
  chip would be a guess wired to real hardware, not a fix. Try the
  existing "Adafruit" driver as-is first (it may already work, given
  the address/protocol match); if touches are mirrored/rotated only,
  that is a coordinate-math fix in readTouchSample(), not a new driver.
  Only build a genuinely distinct driver once a real symptom (wrong
  chip entirely, no response at 0x38, etc.) confirms it's needed.
- Not verified beyond the colour-inversion fix - no confirmation yet
  that touch works via the existing driver.

## 3.08 - 2026-08-22

- Added RF433 code learning, relayed through a paired ESP-NOW dock -
  the remote itself has no RF433 receiver, only the dock will, so this
  is a request/response relay rather than a local capture like IR
  learn. Two new packet types on top of 3.07's ESP-NOW link:
  EspNowRfLearnStartPacket (remote -> dock, "open a 15s RF433 receive
  window") and EspNowRfLearnResultHeader + trailing timings (dock ->
  remote, "here's what was captured", or ok=0 for nothing seen). Both
  are magic-tagged (ORLS/ORLR) distinctly from the pairing announce
  (OREN) and outbound command (ORCM) packets already in place, so
  onEspNowDataRecv() can tell all four apart.
- The captured code's rawCount/timings layout is identical to
  EspNowCommandHeader's RAW encoding on purpose - a learned RF code and
  a command about to be sent are the same shape on the wire, so no
  separate RF command path was needed anywhere else in the firmware.
  Once captured, WebConfig tags the resulting command with
  command.espNow={mac,transport:"rf433"}, which loadRuntimeModel()
  already understands from 3.07 - RF retransmission needed zero new
  firmware code beyond the learn relay itself.
- onEspNowDataRecv() is now armed during either espNowScanActive
  (pairing) or rfLearnActive (this), never both meaning anything at
  once, and a learn result is only accepted from the specific paired
  MAC that session actually asked - a stray or spoofed packet from
  elsewhere can't complete a learn with garbage data.
- New /api/rf/learn/start (POST, optional {mac} - auto-selects the sole
  paired device if only one exists), /api/rf/learn/status (GET) and
  /api/rf/learn/cancel (POST), deliberately shaped identically to the
  existing /api/ir/learn/\* endpoints (same state names: listening/
  captured/error/idle) so WebConfig's JS is a close copy rather than a
  new design.
- Fixed a real gap found while wiring this up, same failure class as
  3.06's Global Cache bug: WebConfig's buildRuntimePayload() explicitly
  passed command.ir/.hid/.homebridge through to the sync payload but
  had no command.espNow case, so a learned RF command's routing would
  have silently vanished on sync. Also fixed in two more places that
  copy a command's fields - openLearnModal()'s edit-existing-device
  rehydration and finishLearnDevice()'s draft-to-device conversion -
  both dropped it too before this entry.
- Per user instruction, dock firmware is not part of this round - these
  endpoints and the wire protocol exist and build clean, but nothing
  currently answers a learn request or a paired dock's RF433 receiver
  exists yet. Not verified on hardware.

## 3.07 - 2026-08-22

- Added ESP-NOW as a new command transport, spelled "ESP-NOW" throughout
  (Espressif's own spelling) rather than "Espnow"/"ESPNow"/"Esp-Now" -
  user-visible strings, function names and settings keys all follow it.
  Lets a command be sent to a paired ESP-NOW peer (a future IR/433MHz
  "blaster dock", not built yet - deliberately out of scope this round)
  instead of, or as well as, the remote's own IR LED, without needing
  the two devices to share a Wi-Fi network beyond both being STA-joined
  to the same AP for channel agreement (Espressif's own coexistence
  table rates ESP-NOW TX as stable alongside a connected BLE link in
  every state; RX is only rated stable in STA mode, which is why
  pairing/discovery - the only time this firmware listens - requires
  Wi-Fi STA already being up, same as sending does).
- New DeviceCommand::Kind::ESPNOW, dispatched from sendDeviceCommand()
  alongside the existing PARSED/RAW/BLE_HID/HOMEBRIDGE branches. The
  envelope (buildEspNowPayload()) reuses whatever the command already
  resolved to - protocol/address/command for PARSED, rawTimings/
  frequencyKhz for RAW - so Pronto, Global Cache, learned and raw codes
  all reach a peer exactly as they'd reach the local IR LED, with no
  second decode path. Classic ESP-NOW's 250-byte payload cap means a
  long raw-timing capture can be too big for one packet; rather than
  silently truncating it (the exact failure class fixed in 3.06's
  Global Cache bug), buildEspNowPayload() refuses to send and logs
  the timing count and byte size so the failure is visible.
- Peers are TX-only in normal use. The recv callback is only armed
  during an explicit, user-initiated pairing window
  (espNowScanActive), which is what a dock is expected to answer with
  a broadcast announce packet (EspNowAnnouncePacket, magic-tagged so
  random 2.4GHz noise can't be mistaken for one). Outside that window
  incoming ESP-NOW frames are ignored entirely.
- Paired devices (MAC + friendly name, up to MAX_ESPNOW_DEVICES) and
  the espNowEnabled switch live inside settings{} in runtime.json -
  "espNowDevices" as an array, "espNowEnabled" as a bool - so they
  round-trip through applySettingsJson()/persistSettingsToRuntimeConfig()
  the same way every other setting does, and are therefore already
  included in every backup/restore and the USB recovery path with no
  separate mechanism needed, per feature request.
- Radio lifecycle (startEspNow()/stopEspNow()) is gated behind
  networkStackActive && !setupApActive, so ESP-NOW is unconditionally
  off while the QR setup page or WebConfig's AP is being served - it
  never competes with that radio state, per explicit instruction.
- New HTTP API for WebConfig: GET/POST/DELETE /api/espnow/devices to
  list, manually add (name+MAC) and remove a paired device, and POST
  /api/espnow/scan/start, GET .../scan/status, POST .../scan/cancel for
  a 20s pairing window, mirroring the existing async start/status/cancel
  shape already used by /api/ir/learn/\*.
- New on-device flow: a "Search for devices" button inside a new
  "ESP-NOW Devices" screen (opened from Settings > Debug, mirroring
  showDevicePicker()'s modal/list construction) runs the same scan
  state machine directly rather than through HTTP, listing discovered
  candidates as tappable rows to add, and existing paired devices as
  rows with a delete button each.
- Command authoring (which paired device a given command targets, and
  IR vs 433MHz transport) is a WebConfig-side change tracked in that
  changelog, not this one - this entry only covers what the remote
  itself needed to receive and act on an ESP-NOW-kind command.
- Not verified on hardware - no dock firmware exists yet (explicitly
  out of scope this round), so nothing has answered a real pairing
  broadcast or received a real command packet. Builds clean.

## 3.06 - 2026-08-21

- Added Pronto Hex IR code support: a new "pronto" command type,
  decoded by loadProntoTimings() - a sibling to the existing
  loadRawTimings() - into the same rawTimings/frequencyKhz fields every
  other RAW command already uses, so nothing downstream (transmit,
  held-repeat, WebConfig, Studio) needs to know a command originated as
  Pronto at all.
- Wired into both places that already parse IR commands, not just one:
  loadRuntimeModel()'s JSON devices loop (ir.type=="pronto") for
  commands added through WebConfig, and loadIrDeviceFileIntoRuntime()'s
  .ir line parser (type: pronto) for .ir files Studio copies to the SD
  card over USB. Decoding in only one of the two would have silently
  missed the other - a .ir file's own on-device parser is firmware code,
  not something WebConfig's or Studio's JavaScript/Python ever sees.
- Format: word[0] must be 0x0000 (the raw/learned format - the only one
  interpreted; 0100+ preset-carrier codes use a completely different,
  protocol-specific meaning for the remaining words and are rejected
  outright rather than silently mis-decoded). word[1] is a carrier
  divisor (Hz = 4145146 / word[1]); word[2]/word[3] are once/repeat
  burst-pair counts. Only the "once" section is kept - this firmware's
  held-button repeat already just re-sends the same array for every
  raw-timing command regardless of source, so a distinct repeat section
  has no home in the data model without a larger change, not attempted
  here. The repeat section is still walked and range-checked (values
  discarded) so a code that claims repeat pairs but is truncated before
  supplying them is rejected as malformed rather than silently loading
  an incomplete "once" section as if it were whole.
- appendIrDeviceFileSummary() (the .ir listing/summary builder used for
  display, not runtime loading) also gained a "pronto" case so a Pronto
  command shows as "Pronto Hex" rather than the generic default.
- Not verified on hardware.

## 3.05 - 2026-08-17

- Added a "Bluetooth Sleep" switch to Settings > Debug, on both menu
  styles. Off (the default, and the only behaviour this firmware has had
  since 2.94) keeps 2.95's idle BLE connection profile: the link never
  disconnects, it just requests a slower cadence once idle. On brings
  back the 2.93 mechanism that was reverted in 2.94 - releasing the BLE
  session once the screen has been off for the Deep Sleep interval, which
  lets the remote reach real light/deep sleep instead of sitting in
  modem-sleep for as long as a Chromecast activity stays selected. That
  trade-off was judged unacceptable as a \*default\* in 2.94 (it pauses
  Chromecast playback for about half a second on every disconnect, and
  the deep-sleep wake that follows is an unavoidable ~3s cold boot - both
  documented at length in the 2.94 entry) - but the code was correct and
  some users may prefer the extra battery life over the reconnect cost,
  so it returns here as an explicit opt-in rather than being deleted.
- Reintroduces bleActivitySessionReleased and
  releaseBleActivitySessionForSleep() essentially unchanged from 2.93,
  gated behind the new bluetoothSleepEnabled flag at both the trigger
  site in loop() and inside bluetoothActivitySessionRequired() itself, so
  every other sleep guard that already consults that function - light
  sleep, deep sleep, BLE connected idle - is unaffected when the switch
  is off. wakeDisplay() clears the release before applyBluetoothState()
  runs, same as 2.93, so any button or motion brings the link straight
  back regardless of the switch position.
- Persisted in NVS ("bleSleep") and runtime.json
  ("bluetoothSleepEnabled"), and preserved across a factory reset
  alongside the other Debug menu toggles.
- Not verified on hardware.

## 3.04 - 2026-08-17

- 3.03's boot log confirmed the duplicate-LUT-rebuild fix: "calibrated"
  dropped from a 520ms stage to a 0ms delta from "config", and total boot
  fell from 4038ms to 3531ms. It also delivered the requested .ir-file
  timing: "Runtime model: 6 devices, 3 activities (.ir file load:
  173ms)" against a 729ms "model" total - meaning the \*other\* ~556ms of
  "model" is essentially the one remaining rebuildDisplayColourLut() call
  (matches the ~520ms measured for that call in isolation before 3.03),
  which is now the single largest lever left after the SD mount itself.
- Cut rebuildDisplayColourLut()'s own cost rather than just calling it
  less often. It builds a 65536-entry RGB565 table and previously called
  powf() 3 times per entry - 196,608 calls total. The saturation mix
  blends in luminance, which depends on all three channels, so the value
  fed to each pow() call cannot be reduced to one lookup per channel
  level - but that value is always a float in [0,1], and the final result
  is rounded to 5 or 6 bits regardless of how precisely pow() was
  evaluated, so quantising the \*input\* to pow() to 8 bits (256 levels)
  before looking it up discards nothing the final rounding was not
  already going to discard - the same margin a standard 8-bit sRGB gamma
  LUT relies on. Precomputing pow() once at that resolution cuts 196,608
  calls to 256; everything else in the function - the saturation mix, the
  luminance calculation, the final 5/6-bit rounding - is unchanged.
- rebuildDisplayColourLut() now prints and times its own cost
  ("Display calibration: gamma X, saturation Y% (Nms)") regardless of
  which of its two call sites triggered it, so the next log confirms the
  actual reduction on real hardware instead of resting on the reasoning
  above.

## 3.03 - 2026-08-17

- 3.02's boot log, from real hardware: Config sub-stages sensors=3
  sd_mount=981 webconfig_check=16 irdb_load=18 runtime_config=1093;
  Runtime config timing read=69 parse=289 model=728; Boot stages
  panel_black=548 config=2664 calibrated=3184 (a 520ms jump on its own)
  ui_built=3207 (only 23ms after calibrated) first_frame=3678.
- ROOT CAUSE of the 520ms "calibrated" stage: rebuildDisplayColourLut()
  was called twice per boot with provably identical inputs. It builds a
  65536-entry RGB565 gamma/saturation lookup table using six powf() calls
  per entry - about 393,000 transcendental calls, once inside
  loadRuntimeModel() (by way of applySettingsJson(doc["settings"]), which
  it ends with unconditionally) and again explicitly in setup() right
  after applyClockMode(), with nothing in between able to change
  displayGamma or displaySaturation. setup()'s "calibrated" stage was
  ensureDisplayFlushBuffers() + this call + applyDisplayControllerSettings()
  and nothing else, which is why its cost (520ms) reads as almost entirely
  one redundant LUT rebuild. loadRuntimeConfig()'s return value is now
  captured, and the setup()-level call only fires when it was false (no SD
  card, no runtime.json, or a parse failure) - the one path where the
  config-load call never ran at all and this remains the only place the
  LUT is ever built from the NVS-loaded values.
- rebuildPages(), also called from inside applySettingsJson() at boot
  (before setupLvgl()/setupUiRoot() have even run) was investigated as a
  second possible duplicate-work source and ruled out: it only writes a
  few entries into a small pages[] array and calls
  configurePageStripDirections() - no LVGL objects, trivially cheap
  regardless of how many times it runs. It is not part of this fix.
- loadIrDeviceFilesIntoRuntime(), called from loadRuntimeModel() just
  before the "model" timing bucket closes, opens and line-parses every
  .ir file in /devices via String-based readStringUntil() - real SD I/O
  hidden inside what looks like pure struct population, and a plausible
  second large cost inside the 728ms "model" figure. It is NOT touched
  here: it does correctness-critical parsing of the user's actual
  devices, and rewriting it blind risks silently breaking a device rather
  than just being slow. It is now timed separately and reported as
  "Runtime model: N devices, M activities (.ir file load: Xms)" so the
  next log says definitively whether it is worth the more careful rewrite
  warranted for code this important.

## 3.02 - 2026-08-17

- The user reported seeing the panel flash black, then white for a
  noticeable while, then black again, before the real UI finally painted.
  The existing code already tries to hide this: the backlight is held off
  by lcdPowerOn()/initBacklightPwm() until lcdBacklight(true) runs at the
  very end of setup(), with a comment on that line reading "The LCD
  controller may power up white. Keep its backlight off until LVGL has
  restored and flushed the real first frame." That the user is seeing
  white at all is direct evidence that guard is not fully effective on
  this hardware, whatever the exact electrical reason (backlight gating,
  light bleed, or the ILI9341's own reset behaviour) - the fix does not
  need to know which, only to shrink the window during which it matters.
- The panel driver bring-up (agfx->begin()/tft.init() plus the immediate
  fillScreen(black)) previously ran after the entire SD-card-and-
  runtime.json load - the single most expensive stage measured in 3.00/
  3.01, at ~2.5 of ~4 seconds. That placement was never load-bearing:
  every setting it reads (displayDriverChoice, lcdFreqHz, lcdBufferMode,
  lcdDriveStrength, touchDriverChoice) comes from NVS via loadSettings(),
  which already runs at the very top of setup(), not from runtime.json.
  The panel bring-up now runs immediately after lcdPowerOn()/
  initBacklightPwm(), before IR, I2C, SD or config work of any kind, so
  the panel is solid black within tens of milliseconds of power-on instead
  of ~2.5 seconds later - whatever was visible during that wait before,
  it no longer has time to be.
- This does not change the calibration or the theme, and does not make
  the real UI appear any sooner - that is still gated by the same config
  load and LVGL build this session's diagnostics are actively narrowing.
  rebuildDisplayColourLut()/applyDisplayControllerSettings() still run
  after runtime.json loads, exactly as before, and still calibrate the
  \*next\* frame LVGL draws - moving only the raw fillScreen(0x0000) earlier
  is safe regardless, since black is black under any gamma curve.
- Boot stage naming changed to match: "lcd_init" is replaced by a new,
  much earlier "panel_black" checkpoint (right after the panel goes black)
  and a new "calibrated" checkpoint (after runtime.json's theme settings
  are applied to the controller, where "lcd_init" used to be measured).
  "config", "ui_built" and "first_frame" are unchanged in meaning.

## 3.01 - 2026-08-17

- 3.00's boot log, from real hardware: config=2489 lcd_init=2659
  ui_built=3203 first_frame=3673, setup finished at 4038ms. Taking
  differences: config alone cost 2489ms - 61.6% of the entire boot - and
  dwarfs every other stage (lcd_init +170ms, ui_built +544ms, first_frame
  +470ms, Wi-Fi/NTP after that +365ms). The "config" stage was still one
  number covering TCA8418/LIS3DH probing, the SD mount handshake, and
  three SD-reading calls (recoverWebConfigIfIncomplete, loadIrdbMetadata,
  loadRuntimeConfig) - structurally unrelated costs (I2C timing vs. SPI
  mount negotiation vs. file I/O vs. JSON parsing) bundled into one figure
  that could not say which to fix.
- Cross-referencing the 3.00 log's wall-clock timestamps against the code
  already narrows it: runtime.json's own read measured 44ms (from the
  existing SD health diagnostic), yet the gap between that diagnostic
  finishing and the first "Display calibration" line printing (inside
  loadRuntimeConfig(), by way of loadRuntimeModel()) was ~1170ms - by far
  the single largest identified block in the whole boot. loadRuntimeModel
  only walks small fixed arrays (MAX_RUNTIME_DEVICES/ACTIVITIES/THEMES are
  12/12/24) with no further SD I/O visible in it, which makes ArduinoJson's
  PSRAM-allocator deserialize the leading suspect - JsonDocument(&
  psramJsonAllocator) routes every one of the many small allocations a
  69KB document's worth of parsing makes through ps_malloc(), and PSRAM
  access latency on this board is real, unlike internal SRAM.
- Added two rounds of sub-splitting so the next boot log can confirm or
  rule that out directly instead of needing a third round of inference:
  setup() now prints "Config sub-stages" (sensors / sd_mount /
  webconfig_check / irdb_load / runtime_config), and loadRuntimeConfig()
  itself now prints "Runtime config timing" (read / parse / model),
  isolating the SD read, the deserializeJson() call, and
  loadRuntimeModel()'s own work as three separate numbers.

## 3.00 - 2026-08-17

- 2.99's boot-time log gave a first real number: 4039 ms on real hardware.
  The bracketed ESP-IDF timestamp on the Wi-Fi STA log line ([3723]) showed
  Wi-Fi hadn't even started until 3.7 of those 4.0 seconds had already
  elapsed - and Wi-Fi/NTP only begin after lv_refr_now()+lcdBacklight(true)
  in this function, so the screen is already lit before that point. Wi-Fi
  is not the bottleneck; something in SD/config load, LCD/touch init, or
  LVGL page construction is, and the single end-of-setup total can't say
  which. Rather than guess further, this adds four checkpoints so the next
  boot log localizes it directly instead of needing another round of
  inference from a single number:
    config=...     NVS + SD mount + runtime.json load, ends where the
                   "SD storage: ready" line already was
    lcd_init=...   + display driver begin()/fillScreen() and touch driver
                   selection
    ui_built=...   + colour LUT, display controller settings, setupLvgl(),
                   setupUiRoot(), rebuildPages() (the config-sized part -
                   this is the stage most likely to explain the gap, since
                   it scales with device/activity/icon count and none of
                   the others do)
    first_frame=... + renderAllPageSlots(), the physical voice overlay,
                   and the actual lv_refr_now() flush - this is closest to
                   true "time to visible screen"
  All four are cumulative from bootStartMs, printed on one line, so each
  stage's own cost is the difference between consecutive numbers.

## 2.99 - 2026-08-17

- Two small changes following a comparison against OMOTE-Community's stock
  firmware (OpenRemote_2.0 in this repo, an earlier fork set aside as a
  read-only reference), which boots visibly faster on the same hardware.
  Neither of these is that gap - OMOTE's real speed comes from having no
  SD card, no runtime.json to parse and a fixed-size compiled UI instead
  of a config-driven one, which is the actual cost of this firmware's
  flexibility and isn't something to chase away. But both were free wins
  spotted along the way.
- Setup now logs "Setup finished in %lu ms." at the very end of setup(),
  matching OMOTE's own line at the same point, so the two are directly
  comparable and boot time is a measured number instead of a guess. Runs
  after applyBluetoothState() - if the resumed activity/device needs BLE,
  that call can itself block for a few hundred ms bringing up Bluedroid,
  so this is "time to fully ready", not "time to visible frame" (the LCD
  is already lit earlier, by lv_refr_now()/lcdBacklight()).
- The delay(500) immediately after Serial.begin() existed only so a
  monitor attached after the fact could still catch the boot banner - pure
  dead time on every cold boot and deep-sleep wake, no functional purpose.
  Reduced to 10ms, enough for the CDC/UART line to settle without
  meaningfully reintroducing the delay it existed to avoid.

## 2.98 - 2026-08-16

- Scrolling now stops where the row count is \*calibrated\* to sit, not
  wherever the arithmetic happens to land. 2.97 stopped the drag when the
  last row was flush with the bottom, which put five rows on a 4-row theme
  at S 44 - but five rows are calibrated to sit at debugRowPixels[4],
  which the user has set to 39. Flush and calibrated are not the same
  number and there is no reason they should be. A page scrolled to reveal
  N rows now ends up exactly where a native N-row theme would have put
  them, so a scrolled 4-row theme and a real 5-row theme line up.
- The floor is read from debugRowPixels[rows - 1], so it follows the Debug
  menu dropdowns rather than being hard-coded - change the Row 5 value and
  the scroll limit moves with it. Row counts are counted as the page is
  built (notePopulatedRemoteRow), so this is the number of rows actually
  populated, not the theme's own row count.
- It can only ever \*add\* travel, never remove it. Six rows land at S -8,
  past every calibration entry, so no padding is added and the page still
  scrolls as far as its content needs; row counts above 5 have no entry at
  all and always fall back to flush. Pages that fit remain completely
  static, as 2.96 made them.
- Worked examples on a 4-row theme (grid starts at 55): 5 rows overflow by
  49px giving flush S 44, calibrated 39, so 5px of padding is added and
  the drag ends at S 39. On a 1-row theme (grid at 208) 4 rows give flush
  S 96 against a calibrated 93, so 3px is added and it ends at 93.

## 2.97 - 2026-08-16

- Scrolling a page that does overflow went 12px too far, clipping the top
  of row 1. Same root cause as 2.96 and the same 12px bottom pad: 2.96
  stopped it creating scroll on pages that fitted, but still applied it to
  pages that did not, where it buys travel \*past\* the point the last row is
  flush with the bottom - and that surplus comes off the top. Reported on a
  4-row theme (split 93, so the grid starts at 55) carrying a fifth row of
  buttons: the last tile ends at y=307 in a 258px content area, which is
  49px of real overflow but 61px of permitted scroll. The Split Line
  overlay bottomed out at S 32 instead of S 44, and the first row was
  dragged 6px above the content top. The pad is now zero in both cases, so
  travel stops exactly when the content is fully revealed.
- The overlay reads S = 38 + gridStart - scrollOffset, which is why an
  unscrolled page shows S equal to the theme's own split value (a 5-row
  theme calibrated to 39 reads S 39). At full scroll on the case above it
  now reads S 44 - the point where the fifth row sits flush with the
  bottom. Stopping at S 39 as expected would actually be 5px further than
  flush and would leave a gap under the last row; 44 is the correct limit.
- A genuinely taller page still scrolls as far as it needs to. First-row
  headroom at full scroll is 214 - (rows - 1) \* 52: five rows keep 6px in
  hand, six rows are -46px and must clip, which is right because six rows
  cannot fit at any split setting.

## 2.96 - 2026-08-16

- A 5-row activity page could still be dragged up and down by about ten
  pixels even though every button already fitted. The tiles were never the
  problem: renderActivityPage() and renderDevicePage() set a 12px bottom
  pad on `content` for breathing room at the end of a scroll, and LVGL
  counts that pad toward the scrollable extent. The content area is 258px
  (configureContent(42, LCD_H - 62)) and a 5-row grid ends at y=257, so the
  layout fitted with one pixel to spare and the pad alone made it scroll by
  11. Every row count had this, not just 5 - 1 row scrolled by 6px, 2 by
  7px, 3 by 8px, 4 by 9px - it was simply most obvious where the fit was
  tightest. finaliseRemotePageScrolling() now measures the real overflow
  with the pad removed, applies the pad only when the page genuinely
  scrolls, and otherwise clears LV_OBJ_FLAG_SCROLLABLE so the page is
  completely static.
- Changing the Row 5 split-line calibration appeared to do nothing while
  rows 1-4 worked. The first row's Y came from
  max(5, split - 42 + 4); 42 \*is\* the canonical 5-row split, so that
  expression sits at its floor for the whole lower half of the dropdown -
  every value from 32 to 43 produced exactly 5, i.e. 12 of the 21
  offered settings were identical, including the default and every
  downward step. The floor is now 0, which is safe because `content`
  already begins below the top bar, so y=0 is the top of the usable area.
  Rows 1-4 are unaffected (their grid starts are 55-208, nowhere near the
  floor). Note that 32-38 still coincide at 0 - the grid cannot start above
  the content area - so the useful 5-row range is 38 upward.
- Extracted themeGridStartY(). The same expression was duplicated in
  makeTile() and makeNestedActivitySlider(), so a tile grid and a nested
  activity slider on the same page could have drifted apart.
- Unrelated to the Split Line \*toggle\* in Settings > Debug, which is only
  a read-only overlay showing the live first-row Y ("Show live first-row Y
  position"). The numbers being adjusted are the per-row-count dropdowns
  that write debugRowPixels[].

## 2.95 - 2026-08-16

- Battery: the idle BLE connection profile is now actually requested. The
  constants (BLE_CONN_IDLE_\* , 120-150 ms interval, slave latency 3) and
  requestBluetoothConnectionProfile() have existed for many versions, but
  nothing ever called it with idle=true - the only call site passed false
  on connect, and every other reference merely cleared the flag. So the
  HID link ran permanently at the responsive profile: 15-30 ms interval,
  latency 0, meaning the radio woke 33-66 times a second for as long as a
  Chromecast activity was selected. The idle profile makes the worst-case
  mandatory connection event (1 + latency) \* 150 ms = 600 ms, roughly a
  20x reduction in radio duty while the link stays fully up.
- Nothing disconnects, which is the point. 2.93 saved more power but was
  reverted because dropping the link pauses Chromecast playback and the
  deep-sleep wake that follows is a ~3 second cold boot. Here only the
  link's cadence changes, so there is no disconnect, no pause and no cold
  boot - and slave latency is what makes it safe for a remote: the
  peripheral may skip connection events it has nothing to send on, but a
  keypress still goes out at the very next event. Worst-case added input
  latency is therefore one connection interval (\<=150 ms), not the latency
  window.
- Every renegotiation is queued through scheduleBluetoothConnectionProfile()
  and applied later from loop() by serviceBluetoothConnectionProfile(),
  never from inside a sleep or wake transition. That is deliberate: the
  note previously sitting in leaveBleConnectedIdle() recorded that asking
  Bluedroid to renegotiate at the instant modem sleep starts can block its
  GAP task. Idle is requested 2.5 s after entering BLE connected idle,
  responsive 250 ms after leaving it, and a queued request is dropped if
  the link goes away first.
- bleIdleConnectionProfileRequested is no longer cleared blindly on leaving
  idle. It now tracks what the controller was actually asked for, so a
  redundant renegotiation is skipped rather than issued.
- Whether the Chromecast accepts these parameters is up to the host and is
  NOT yet confirmed on hardware. The existing onConnParamsUpdate() callback
  already logs the negotiated values - watch for "BLE HID: params
  interval=... latency=... timeout=..." on serial after the screen sleeps.
  If the host refuses, the interval will stay at its old value and this
  change simply has no effect; it cannot break the link by being refused.
  Supervision timeout (6 s) is comfortably above the 1.2 s minimum the
  idle interval and latency require, so the profile is a legal request.

## 2.94 - 2026-08-16

- REVERTS 2.93 at the user's request after hardware testing. Releasing the
  BLE activity session did save power, but it cost two things that matter
  more than the saving:
    1. Dropping the HID link makes the Chromecast pause the video for
       about half a second. The disconnect is not silent to the host - it
       is a real user-visible interruption every time the remote sleeps.
    2. Waking from deep sleep then takes about 3 seconds.
  DO NOT RE-ATTEMPT THIS. The 3 seconds is not a tuning problem and no
  amount of trimming fixes it: deep sleep powers down the CPU and RAM, so
  the wake path is a full cold boot - second-stage bootloader, PSRAM and
  flash init, LVGL, SD mount, runtime.json parse, theme load - and then a
  BLE re-init and reconnect that is itself 1-2 seconds of the total. Any
  approach that ends in deep sleep while a Chromecast activity is selected
  reintroduces both symptoms.
- The 2.93 diagnosis was still correct and is worth keeping on record: a
  selected BLE activity vetoes light \*and\* deep sleep, so the remote sits
  in modem-sleep with clocks running at 80 MHz (~15-20 mA), which is why a
  charge lasts 3-4 days. That is the cost of an always-live HID link on
  this build, not a defect.
- The remaining avenue that does not disconnect anything is BLE connection
  parameters - a longer connection interval plus slave latency, which cuts
  radio duty while the link stays up. Note the existing warning in
  leaveBleConnectedIdle(): renegotiating at the instant modem sleep starts
  can block Bluedroid's GAP task, so any attempt belongs at connection
  setup, not at sleep entry.
- True light sleep with BLE live would need CONFIG_PM_ENABLE and
  CONFIG_FREERTOS_USE_TICKLESS_IDLE, and neither is set in the pinned
  Arduino framework's prebuilt libraries (only ESP_SLEEP_\* and SPIRAM_\*
  appear in its sdkconfig). esp_pm_configure() is therefore unavailable,
  which is why configureApplicationPowerMode() returns false - the comment
  above it claiming the framework "already enables tickless idle" is
  wrong. Getting it means building ESP-IDF from source.

## 2.93 - 2026-08-04

- ROOT CAUSE of 3-4 day battery life: selecting a Chromecast (or any BLE)
  activity kept the remote out of \*both\* light and deep sleep for as long
  as that activity stayed selected - not while it was being used.
  bluetoothActivitySessionRequired() answers "is a BLE device selected",
  and enterDeepPowerSleep(), enterLowPowerWait() and enterDisplaySleep()
  all treated a true answer as an absolute veto. A remote left on the
  table after watching something therefore sat in modem-sleep with the
  clocks running at 80 MHz - roughly 15-20 mA on an ESP32-S3 - instead of
  the tens of microamps deep sleep costs. On a ~1500 mAh cell that is
  75-100 hours, which is exactly the reported 3-4 days.
- The BLE activity session is now \*released\* once the screen has been off
  for the user's existing Deep Sleep interval, after which the normal
  light-sleep-then-deep-sleep path runs as it always did. The link is
  dropped rather than the sleep skipped, because the alternative -
  light sleep with the BLE controller live - needs CONFIG_PM_ENABLE and
  CONFIG_FREERTOS_USE_TICKLESS_IDLE, and neither is set in the pinned
  Arduino framework's prebuilt libraries (checked: only ESP_SLEEP_\* and
  SPIRAM_\* appear in its sdkconfig). esp_pm_configure() is therefore not
  available on this build, which is also why configureApplicationPowerMode()
  has always returned false - the comment above it claiming the framework
  "already enables tickless idle" is wrong, and was the reason BLE idle
  settled for a fixed 80 MHz clock instead of real sleep.
- Deliberately tied to the Deep Sleep slider rather than a new setting.
  The cost of releasing the link is a reconnect on the first keypress
  after a long idle (the remote is bonded, so this is a reconnect, not a
  re-pair), and the user already has a control for how long the remote
  should stay responsive before sleeping. Raising Deep Sleep holds the
  Chromecast link open longer; lowering it saves more battery.
- Pairing mode and an in-flight voice capture are never interrupted, and
  wakeDisplay() clears the release before applyBluetoothState() runs, so
  any button or motion brings the link straight back.

## 2.92 - 2026-08-04

- ROOT CAUSE of "could not apply the backup", found because 2.91's
  diagnostic named it outright: "NoMemory at byte 365688 of 1446399 on the
  card, 7848012 PSRAM free, largest block 7733236". NoMemory with 7.7 MB
  contiguous free is not a memory shortage, and it disproved 2.91's
  fragmentation theory. ArduinoJson sizes two internal types from the
  pointer width, so a 32-bit target silently gets uint16_t for both:
  ARDUINOJSON_STRING_LENGTH_SIZE 2 caps a single string value at 65535
  characters, and ARDUINOJSON_SLOT_ID_SIZE 2 caps a document at 65535
  slots. StringNode::create() checks "if (length > maxLength) return
  nullptr" \*before\* it calls the allocator, and a null return is reported
  as NoMemory - which is why the free-heap figures looked irrelevant, and
  they were. A backup embeds theme wallpapers as base64: a 240x320 RGB565
  image is 153600 bytes, or 204800 base64 characters, over three times the
  ceiling. Byte 365688 is simply where the first wallpaper begins. Both
  sizes are now set to 4 in platformio.ini, and a static_assert fails the
  build if either is ever lost, because this failure mode reads as an
  out-of-memory error and would cost the same investigation twice.
- This is why the same backup copied fine and then would not apply. 2.91
  validates the upload through an empty filter, which materialises no
  values at all, so no oversized string is ever constructed and the file
  passes; restore has to build the real document and hit the limit on the
  first wallpaper. Both paths work now, but the asymmetry is deliberate -
  validation confirms the bytes parse, not that the tree fits.
- The pre-2.91 backups on file top out at 285-character strings because
  they predate asset embedding (2.50 and 2.61), which is why this never
  appeared until a backup carried a theme.

## 2.91 - 2026-08-04

- Restoring a 1.38 MB backup over USB failed at 100% with "USB payload did
  not arrive as complete JSON - the backup was not saved". The transfer was
  not the problem and the message was an assumption. Studio parses the file
  with json.loads() before it sends a byte, and serial_upload_payload()
  aborts unless every 1024-byte window comes back as "ACK n" with n equal
  to the exact number of bytes sent; finishUsbFileUpload() only runs when
  uploadReceived == uploadExpected. Reaching 100% therefore proves all
  ~1348 windows landed at their exact offsets and the bytes on the card are
  correct. What actually failed was the remote's own parse.
- ROOT CAUSE: both uploadedRuntimeConfigLooksValid() and
  restoreLcdFullBackup() called readSdFileToPsramBuffer(), which needs a
  single \*contiguous\* PSRAM block the size of the whole file. ORUSB PING
  reports total free PSRAM (~8 MB) but the largest free \*block\* is far
  smaller once LVGL's draw buffers and the theme wallpapers are placed, so
  ps_malloc(1.4 MB) fails on fragmentation nowhere near the 4 MB upload
  cap. The validator returned a bare bool, so 2.90 reported that failure as
  a truncated transfer - and the backups that were saved before 2.90 hit
  the same allocation at restore, which is the "copies but will not apply"
  case. One cause, three symptoms.
- The buffer was never needed for the parse itself. ArduinoJson 7 has no
  zero-copy mode (BoundedReader copies every string into the document
  pool), so the raw file buffer was ~1.4 MB held \*in addition\* to a tree
  that already contained all of it. Both call sites now feed the parser
  through BufferedSdJsonStream, which reads the file in 1 KB blocks and
  yields every 16 KB - keeping the large yielded reads that
  readSdFileToPsramBuffer() was introduced to guarantee, since a plain
  deserializeJson(doc, file) reads one byte at a time, never yields, and is
  what starved the idle task and rebooted the remote back then. Validation
  also parses through an empty filter, so it now materialises nothing and
  costs a few kilobytes whatever the backup's size.
- Both failures now name themselves: the DeserializationError, the byte
  offset it stopped at, the file size and the largest free PSRAM block, on
  serial and in the message Studio shows. 2.90 added this to the restore
  path but not to the upload gate that was doing the rejecting.
- The upload timeout reported usbSerialRxOverflows, which counts since
  boot, so the "2 UART receive overflow(s)" on a failed transfer included
  every earlier attempt in the same session. It is now snapshotted when the
  upload begins and reported as the count for that transfer only.

## 2.90 - 2026-08-04

- Applying a full backup failed with "This backup file could not be read",
  which is not a diagnosis: that one string covered a truncated upload, a
  corrupt file and an out-of-memory parse, and those need three different
  responses. The message now carries the actual DeserializationError, the
  byte count present on the card and free PSRAM, and logs the same to
  serial. IncompleteInput means the bytes stop early and the file should
  be re-copied; NoMemory means the file is fine and PSRAM was not;
  InvalidInput means it is not the JSON it claims to be. The cause of the
  reported failure is not yet known - this is deliberately a diagnostic
  rather than a guessed fix, after four blind attempts at the USB transfer
  fault earlier in this session established how expensive guessing is.
- Backups were the only USB upload category with no arrival check at all.
  .ir, runtime.json, WebConfig and firmware are each validated in
  finishUsbFileUpload() before the temp file is renamed into place, but a
  backup was renamed into /backups regardless of what actually landed -
  so a file that arrived truncated or corrupt was stored as if sound and
  only failed much later at restore, by which time it may have overwritten
  a good copy of the same name. A backup that does not deserialize is now
  refused at upload and the existing file is left alone. This is the same
  failure shape as the truncated WebConfig that 2.68 closed off.

## 2.89 - 2026-08-04

- The .ir file now copied over but the merge refused with "No
  configuration on this remote to merge into. Restore a full backup or
  sync from WebConfig first." That guard, added in 2.86, was wrong: it
  collapsed two situations that need opposite handling. A card with no
  runtime.json has no configuration to lose, so importing into an empty
  one is precisely what was asked for - refusing left a freshly prepared
  remote unable to accept its first device at all, and offered advice
  ("restore a full backup") that a user importing one learned device may
  have no way to follow. That case now starts from an empty runtime
  document with the standard arrays and merges into it. A runtime.json
  that exists but cannot be opened, read or parsed is the opposite case:
  it still holds the user's devices, and starting fresh there would write
  one imported device over everything they had. That case still refuses,
  leaves the card untouched, and now reports which step failed and the
  actual parse error instead of blaming a missing file - the previous
  wording made an unreadable config indistinguishable from an absent one.

## 2.88 - 2026-08-04

- Copying a learned IR device over USB failed with "USB writes are not
  allowed for this path". 2.86 taught restoreLcdFullBackup(), the LCD
  backup list and /api/backups to accept a .ir file in /backups - because
  WebConfig's per-device learned export is named "\<Device>.ir" while
  holding OpenRemote JSON - but missed usbWritableSdPath(), the allowlist
  that decides where an ORUSB WRITE may land at all. It still permitted
  only "/backups/\*.json", so the transfer was refused before a single byte
  moved and every downstream fix went unreached. A fourth gate on the same
  file; that path now accepts .ir alongside .json. Flipper signals files
  are unaffected - they still go to /devices via ORUSB IRFILE.

## 2.87 - 2026-08-04

- The USB Connected screen drew two labels on top of each other. The
  subtitle "Use OpenRemote Studio on your computer" is 38 characters in
  montserrat_12, which does not fit 240px, so it wrapped to two lines -
  and the hint below it was positioned at a hard-coded y of 246, which is
  where that second line lands. The overlap only showed up once a theme
  wallpaper was in place, which is why it looked like it happened on any
  sync that was not a fresh install. The idle hint ("Manage this remote
  from Studio while connected") is now gone entirely - it repeated what
  the subtitle already says - and the transfer warning that replaced it in
  that slot is aligned below the subtitle's real height instead of a fixed
  y, so re-wording either one cannot reintroduce the collision.

## 2.86 - 2026-08-04

- A learned IR device exported from WebConfig could not be restored by any
  route. Three separate gates each refused it. restoreLcdFullBackup() -
  which the LCD Backup/Restore menu, WebConfig's restore and ORUSB RESTORE
  all funnel through - bailed out unless category was exactly
  "full-backup", so every single-category export ("Your Devices",
  "Learned", "Activities", "Macros", "Icons", "Themes") could be copied to
  /backups and then never applied. Studio's Load .IR File demanded a
  Flipper "Filetype: IR signals file" header, but WebConfig's per-device
  export is named "\<Device>.ir" while containing OpenRemote JSON, so it
  was rejected as "not a Flipper-format .ir signals file"; the same check
  in uploadedIrFileLooksValid() would have rejected it again. And
  restoreLcdFullBackup() only accepted filenames ending in .json.
  Single-category exports now restore as a \*merge\* rather than a
  replacement: items are matched by id, so an existing device is updated
  in place, a new one is appended, re-importing the same export twice
  produces no duplicates, and the categories the file does not mention are
  left untouched. Dispatching inside restoreLcdFullBackup() rather than at
  each caller means all three restore routes gained this at once.
- Extracted rebuildRuntimeDerivedPages() from convertWebBackupToRuntime().
  devicePages, the resolved theme/icon paths and the Settings/Activities
  system pages are all derived from devices/activities/themes and have to
  be regenerated whenever those change; leaving that inline would have
  meant a category restore merging devices correctly and still leaving
  devicePages describing the previous set.
- restoreEmbeddedFiles() now also accepts an embedded asset supplied as a
  data: URL in "src", not only bare base64 in "data". WebConfig writes the
  former for custom icons, so every icon entry fell through the empty-data
  check and custom icons were silently never written back to the card -
  from a full backup as well as from an icons export.
- The backup lists behind the LCD menu and /api/backups filtered to
  full-backup only, which would have left the newly restorable category
  exports invisible. Both now list anything restorable, report its
  category, and the LCD confirmation says "Merge \<category> backup?"
  rather than "Restore full backup?" for a merge.

## 2.85 - 2026-08-04

- ROOT CAUSE of the USB SD transfer dying part-way through: the UART
  receive buffer was only 256 bytes, a quarter of one upload window.
  Arduino-ESP32's HardwareSerial defaults _rxBufferSize to 256 and
  setRxBufferSize() was never called, so the driver's ring buffer held
  256 bytes while Studio wrote a full 1024-byte window in one blocking
  burst. The CH340C link has no hardware flow control, so nothing told
  the host to wait: every byte past the 256th had to be pulled out by
  loop() within 5.5 ms at 460800 baud or it was silently discarded.
  That is why the failure was reproducible but not at a fixed point -
  it needed one loop() pass longer than 5.5 ms to coincide with a window
  in flight. The reported failure at ~31 KB is one window short of 32 KB,
  the usual FAT cluster size, where allocating a new cluster makes the SD
  write take far longer than a normal 512-byte block. With bytes lost,
  uploadReceived could never reach uploadNextAck, no ACK was ever sent,
  Studio timed out waiting for it and reported "No OpenRemote USB
  response" - which read as a sleeping or crashed remote and sent four
  previous fixes (2.74, 2.77, 2.78, 2.81) after the wrong cause. The
  remote was awake the whole time and had simply not received the data.
  Serial.setRxBufferSize(8192) is now called before Serial.begin(), which
  must happen in that order because setRxBufferSize() is a no-op once the
  UART driver is installed. Any buffer larger than one window makes the
  overflow impossible regardless of loop() latency, because Studio never
  has more than one unacknowledged window outstanding.
- Added Serial.onReceiveError() tracking so this class of fault can never
  again be diagnosed by guessing. Dropped-byte events are counted and
  reported by ORUSB PING as uartRxOverflows, and the upload timeout now
  says how many bytes of the file arrived and how many overflows were
  seen instead of the bare "USB payload timed out".

## 2.84 - 2026-08-04

- ORUSB PING now reports resetReason, uptimeSec, heapFree and psramFree.
  USB transfers to the SD card have failed repeatedly part-way through
  and four separate attempted fixes have not resolved it; the obstacle to
  diagnosing it is that Studio holds the only serial port for the whole
  transfer, so a crash on the remote cannot be observed while it happens.
  Studio now re-pings after a failure and reports these values, which
  distinguishes the two possibilities directly: a short uptime with a
  panic or watchdog reset reason means the remote rebooted mid-copy,
  while a long uptime means it stayed up and the fault lies in the serial
  link or the SD write path.

## 2.83 - 2026-08-04

- A freshly flashed remote still came up on LovyanGFX with the Split Line
  debug overlay drawn, despite 2.76 and 2.74 changing both defaults.
  Changing a preference default only affects a remote that has never
  stored that key, and flashing firmware does not erase NVS - so any
  remote that had already saved dispDrv=0 or dbgSplit=true kept them.
- Added a one-time preference migration, run once after loadSettings()
  and guarded by a prefMig1 flag: it forces Arduino_GFX and switches every
  debug overlay off, then records that it has run so a later deliberate
  change in Settings > Debug is respected. The flag is preserved across
  Factory Reset alongside the other hardware settings, so the migration
  cannot re-run and override a choice made afterwards.

## 2.82 - 2026-08-04

- Added ORUSB RESTORE \<name>, which applies a backup already present in
  /backups using the same restoreLcdFullBackup() the LCD menu and
  WebConfig use. Studio's Recovery tab can now copy a backup over USB and
  then have the remote install it, rather than only leaving the file on
  the card for the user to restore by hand afterwards.

## 2.81 - 2026-08-04

- Enabled UART as a light-sleep wake source, which is very likely the real
  cause of the long-running "No OpenRemote USB response" failures. Once
  the display slept the CPU stopped servicing UART entirely, so Studio's
  first ORUSB PING was never answered and the remote had to be woken by
  hand before any transfer would start. 2.77's sleep guards could not fix
  this: they keep the remote awake once a link exists, but no link can be
  established while it is already asleep.
- enterLowPowerWait() now calls uart_set_wakeup_threshold(UART_NUM_0, 3)
  and esp_sleep_enable_uart_wakeup(UART_NUM_0) alongside the existing GPIO
  wake sources, disables it again on the way out, and treats an
  ESP_SLEEP_WAKEUP_UART wake as Studio traffic - stamping the USB link
  active and lighting the display immediately.

## 2.80 - 2026-08-04

- usbWritableSdPath() now permits /backups/\*.json, so OpenRemote Studio's
  Recovery tab can load a saved backup onto a remote whose web UI cannot
  be reached. .ir device files already had their own ORUSB IRFILE command
  and are unaffected.

## 2.79 - 2026-08-04

- OPENREMOTE_FIRMWARE_MARKER carried its own hard-coded version string and
  was last updated at 2.57, so every build for the last twenty-odd
  releases identified itself as 2.57. OpenRemote Studio reads that marker
  out of the .bin, which is why choosing OpenRemote_2.77.bin displayed
  "Firmware 2.57" - and why there was no reliable way to confirm which
  firmware was actually installed. Both the marker and
  OPENREMOTE_VERSION_TEXT now derive from a single
  OPENREMOTE_VERSION_STRING macro, so they cannot drift again.

## 2.78 - 2026-08-04

- Fixed the fault introduced with the USB screen in 2.75 and carried into
  2.77's sleep guards: lastUsbStudioActivityMs was only stamped by
  handleUsbCommand(), but bulk file data is consumed by
  serviceUsbUpload()/serviceUsbDownload() and never passes through it.
  A long single-file transfer therefore issued no commands at all, the
  12s window expired mid-copy, and the remote decided the link was idle -
  reverting the Activities page and re-arming the sleep timers during
  exactly the operation both features exist to protect.
  serviceUsbSerialImport() now stamps activity whenever a transfer is in
  flight or bytes are arriving on an established link.

## 2.77 - 2026-08-04

- The remote could fall asleep partway through a USB setup and abort it
  with "No OpenRemote USB response". Every sleep guard tested
  usbSdTransferActive(), which is only true while a file is actually
  being transferred - so the gaps between files, and especially the long
  run of STAT checks that skips files already present, looked completely
  idle and the ordinary display sleep timer fired. Light sleep then took
  the serial link down with it.
- All seven sleep decision points (display sleep, light sleep, deep
  sleep, BLE idle) now also test usbStudioLinkActive(), so the remote
  stays fully awake for as long as OpenRemote Studio is talking to it and
  for 12s after the last command. Normal timers resume once the link goes
  quiet; the QR page keeps its own 30 minute timeout.

## 2.76 - 2026-08-04

- Arduino_GFX is now the default LCD driver (dispDrv default 0 -> 1), in
  loadSettings() and in the Factory Reset preserve read. LovyanGFX's DMA
  path is faster, but this panel shows touch problems with it, so the
  synchronous driver is the correct out-of-the-box behaviour and only a
  deliberate Settings > Debug change should move off it.
- Note this only affects a remote with no stored preference - a fresh
  flash, or one whose preferences were cleared by Format SD Card. A remote
  that has already saved dispDrv=0 keeps LovyanGFX until it is changed in
  Settings > Debug or its preferences are wiped.

## 2.75 - 2026-08-04

- The Activities page now shows a "USB Connected" screen while OpenRemote
  Studio is talking to the remote: a glowing brand-blue emblem with the
  USB symbol, built the same way as makeOpenRemoteLogoEmblem() so the two
  screens read as one family, plus a line pointing the user at OpenRemote
  Studio and a hint that changes to "Transferring files" during an actual
  transfer. A card preparation can run for minutes, and until now the
  remote looked completely idle throughout.
- Detection is based on real ORUSB traffic (lastUsbStudioActivityMs, 12s
  idle window), not on the cable being plugged in - the CH340C bridge is
  powered from USB, so a connected lead proves nothing on its own.
  handleUsbCommand() repaints on the appearing edge and loop() watches for
  the link lapsing, since that has no event of its own.

## 2.74 - 2026-08-04

- Split Line debug defaulted to true, so a freshly flashed remote came up
  with the diagnostic overlay already drawn over every page. It now
  defaults off, matching the other debug toggles (touch, CPU/RAM,
  accelerometer, FPS), in both loadSettings() and the Factory Reset
  preserve list.
- Opening the Wi-Fi QR page during a USB transfer aborted the transfer.
  Entering that page stops the BLE radio, starts the setup access point
  and brings up the HTTP server, which is enough to break Studio's SD
  card preparation part-way through - reported as the remote jumping to
  the QR screen around 25% of an index.html copy. openSettingsView() now
  refuses to enter the QR page while usbSdTransferActive() is true.

## 2.73 - 2026-08-04

- usbWritableSdPath() now permits /themes/Default/\*.rgb565, .png and
  .json. /icons/Default was already allowed but the matching theme folder
  was not, so preparing a blank SD card over USB installed the folders,
  WebConfig and every Default icon and was then refused on the first
  theme file with "USB writes are not allowed for this path" - which read
  as a card formatting problem rather than a missing permission. Existing
  cards never hit it because those files were already present and got
  skipped.

## 2.72 - 2026-08-04

- ORUSB PREPARESD now reports foldersCreated and foldersTotal alongside
  the existing card details, so Studio's "Prepare over USB" can tell the
  user what actually changed on the card instead of finishing silently.

## 2.71 - 2026-08-04

- Added ORUSB STAT \<path>, returning whether a file exists on the SD card
  and its size. OpenRemote Studio uses it to prepare a blank SD card over
  USB while skipping anything already present - without it every setup
  re-sent several megabytes over a 460800 baud link regardless of what
  the card already held.

## 2.70 - 2026-08-04

- Added the ORUSB FACTORYRESET command so a remote can be reset over USB
  when its web UI is unreachable, which is the situation recovery is
  needed in. handleFactoryReset()'s body was extracted into a shared
  performFactoryReset() and both paths now call it, so a USB reset erases
  exactly what WebConfig's Restore Factory Settings does rather than
  being a second, subtly different implementation. Uses the same
  hardRestartPending reboot as the HTTP path (see 2.59).
- Companion change in OpenRemote Studio 2.46: a new Recovery tab with its
  own USB port picker, WebConfig install (progress bar with KB/MB) and
  Restore Factory Settings.

## 2.69 - 2026-08-04

- Recovery for a WebConfig that was installed incomplete, which locked the
  user out of the web UI entirely with no way back in except pulling the
  SD card. Every install already moves the outgoing copy to
  /backups/index.previous.html, but nothing ever looked at it.
- Added htmlFileLooksComplete(): a whole HTML document ends with \</html>,
  so checking the tail distinguishes a complete file from a truncated one.
  Checking only the header (as uploadedWebConfigLooksValid() did) cannot -
  every opening tag lives in the first few hundred bytes, which is exactly
  why a 90%-transferred file passed validation and was installed.
- uploadedWebConfigLooksValid() now requires the closing tag as well, so a
  truncated WebConfig cannot be installed in the first place (alongside
  2.68's CRC check), and recoverWebConfigIfIncomplete() runs at boot: if
  the installed copy is incomplete and the previous one is intact, the bad
  copy is set aside as /backups/index.corrupt.html and the previous
  working version is put back automatically.
- Note on USB mass storage, which was requested: it is not possible on
  this hardware. The USB-C connector is wired to a CH340C USB-to-UART
  bridge (hence the port enumerating as usbserial rather than usbmodem),
  so the host never sees the ESP32-S3 itself. The S3's native USB
  peripheral is fixed to GPIO19/GPIO20 and cannot be routed elsewhere,
  and both pins are used here as the shared I2C bus (touch, keypad,
  accelerometer, fuel gauge). Presenting the SD card as a USB drive would
  need a hardware change, so this build makes the remote repair itself
  instead.

## 2.68 - 2026-08-04

- Found why an uploaded WebConfig could install visibly corrupted (part of
  the remote mock-up image decoding, then noise): nothing anywhere
  verified that an upload arrived complete. uploadedWebConfigLooksValid()
  only inspects the first 768 bytes, so an HTML truncated at 90% still
  contains \<html and the version meta, passes validation and is installed
  - and a browser renders exactly that far into the embedded image before
  hitting garbage. Every upload path had the same hole; a short transfer
  was silently accepted rather than reported.
- The chunked upload now carries an end-to-end integrity check. The client
  sends the exact byte count and a CRC-32 of the payload; the remote
  accumulates the same CRC as chunks are written (no extra pass over the
  SD card) and refuses to commit on any size or checksum mismatch, naming
  which one failed. Both parameters are optional, so an older client still
  works against this firmware.
- WebConfig 2.36.html computes the CRC before sending and, on an integrity
  failure specifically, restarts the whole transfer rather than resuming -
  resuming would only preserve the bad bytes. Verified both CRC
  implementations against the standard CRC-32 test vector, including the
  firmware's chained-across-chunks form.

## 2.67 - 2026-08-03

- Restoring an SD-card backup from WebConfig no longer uploads anything.
  It used to download the whole backup, rebuild the entire model in the
  browser, and then push every byte back to the remote - re-rendering and
  re-uploading each theme's ~150 KB .rgb565, every custom icon and the
  full runtime.json - to restore data that had never left the SD card.
  That is why it was slow, why it stressed exactly the upload path that
  has been unreliable, and why one theme the browser could not re-render
  ("Sync failed: Could not prepare the selected LCD theme") sank the whole
  restore even though the remote's own Backup/Restore menu handled the
  same file perfectly.
- Added POST /api/backups/restore, which runs the same
  restoreLcdFullBackup() the LCD menu uses. WebConfig now calls that and
  simply re-reads the remote's new configuration afterwards, so an SD
  restore costs no upload at all and behaves identically from either
  side. restoreLcdFullBackup() gained a reloadNow flag: the HTTP worker
  runs on core 0, so it restores the files and lets the main loop rebuild
  the runtime model, as the runtime-config upload path already did.
- stepLcdBackupAnim() now returns immediately unless it is running on
  core 1. Its callers (copySdTree(), restoreEmbeddedFiles()) are reached
  by the new HTTP-triggered restore as well, and LVGL belongs exclusively
  to the Arduino loop - previously this was only saved by the animation
  bar happening to be hidden.
- Companion changes in WebConfig 2.35.html: SD restore reports through
  the normal transfer pill while the remote's configuration is
  downloaded back; a theme that genuinely cannot be prepared is now
  skipped (and named in the pill) instead of failing an entire sync; and
  a theme whose bitmap cannot be loaded falls back to re-rendering from
  its saved gradient recipe rather than erroring.

## 2.66 - 2026-08-03

- Added a resumable chunked upload path, replacing the single
  multi-megabyte POST used for syncing configuration and for installing
  WebConfig and firmware. One long POST over the SoftAP is inherently
  fragile: a drop anywhere loses the whole transfer, which is why a full
  sync or an install could still fail intermittently even after 2.64/2.65
  made each individual transfer more robust.
    POST /api/upload/begin?target=T    start (or restart) a session
    GET  /api/upload/status?target=T   bytes the remote actually holds
    POST /api/upload/chunk?target=T&offset=N   append one chunk
    POST /api/upload/finish?target=T   validate and commit
  Targets are config, webconfig and firmware; each commits through the
  same code the existing single-shot endpoint used, so behaviour after
  the bytes land is unchanged. Chunks append to one temp file and the
  payload is only validated and installed by the finish step, so a
  half-delivered upload can never be committed. A mismatched offset is
  refused rather than written, and the client re-reads /status and
  resumes from wherever the remote really got to.
- The old single-shot endpoints are all still registered, so this build
  stays compatible with older WebConfig versions.
- WebConfig 2.34.html uses 192 KB chunks, retries an individual chunk up
  to six times, resynchronises against /status after any failure, and
  falls back to the original single POST when it detects firmware without
  these routes - so a remote on older firmware can still be updated to
  this one.

## 2.65 - 2026-08-03

- Sync still failed after 2.64, and large WebConfig uploads still needed
  several attempts, so this makes the failure diagnosable instead of
  guessing again - the reason was never actually visible to anyone.
  WebConfig collapsed every sync error into "Sync failed - tap to retry"
  and put the remote's real explanation in the browser console only, so
  messages like "Runtime config is larger than N MB" or "Invalid runtime
  JSON: NoMemory" never reached the user. WebConfig 2.33.html now shows
  the remote's own message, and this build logs the upload's size,
  duration, free heap and free PSRAM to serial at start, validation and
  commit.
- Fixed a real defect found while adding that: runtimeConfigFileLooksValid()
  deserialized the whole uploaded document into a JsonDocument purely to
  confirm three top-level arrays existed. ArduinoJson's in-memory form of
  a multi-megabyte config is several times its text size, so a large but
  perfectly valid runtime.json could exhaust the 8 MB PSRAM and be
  rejected as NoMemory - the more devices and IR data configured, the
  more likely the sync failed, which matches a sync that fails
  consistently once a configuration is fully populated. It also ran a
  long, allocation-heavy, non-yielding parse on the same core as the
  Wi-Fi stack immediately before the HTTP response had to be sent.
  Validation now uses a filtered parse (identical syntax checking,
  materialises nothing) and confirms the required sections against the
  raw text, so its cost no longer scales with configuration size.

## 2.64 - 2026-08-03

- Investigated "sync failed - tap to retry", reported as always failing
  at 2.44 MB and as firmware/WebConfig uploads needing three or four
  attempts. Three independent causes, all fixed:
- handleRuntimeConfigUploadData() rejected anything over a hard-coded
  2 MB ("Runtime config is larger than 2 MB"). runtime.json carries
  embedded icon/theme image data and a fully populated remote now
  exceeds that, so the sync was doomed part-way through every time and
  only surfaced as a generic failure at the end. Raised to 6 MB;
  validation still fails cleanly (PSRAM alloc / ArduinoJson NoMemory)
  rather than crashing if a file really is too large.
- None of the eight upload handlers (firmware, firmware stage,
  WebConfig, IRDB, theme, custom icon, backup, device file) yielded
  while writing to SD - only handleRuntimeConfigUploadData() did. A
  multi-megabyte upload therefore ran back-to-back SD writes on core 0,
  the same core the Wi-Fi stack runs on, with no cooperative break for
  the whole transfer. That starves the network stack exactly when the
  transfer is longest, which is why big uploads tended to die near the
  end and succeed on a later attempt. Every write branch now calls
  serviceUiDuringLongHttpTransfer() like the runtime path already did.
- Companion fixes in WebConfig 2.31.html: the sync upload used a flat
  45-second XMLHttpRequest timeout regardless of payload size, and at
  the SoftAP's ~50-60 KB/s that expires at almost exactly 2.4 MB every
  run - the reported "always fails at 2.44 MB" was a time limit showing
  up at a consistent byte offset. It is now budgeted from the actual
  payload size (12 KB/s floor, 60s minimum, 15 minute ceiling). Firmware
  and WebConfig uploads additionally retry twice on a dropped or
  timed-out connection, rather than asking the user to retry by hand;
  genuine rejections from the remote still surface immediately.

## 2.63 - 2026-08-03

- Added static serving for /devices/, matching the existing /icons/ and
  /themes/ entries. WebConfig's "Backup All Categories" builds its JSON
  entirely in the browser and can only embed what it can fetch, so with
  /devices unreachable a WebConfig-created backup could never contain
  file-backed (Studio/IRDB) device files at all - only a backup created
  on the LCD could, since that reads the SD card directly. Served
  no-store rather than cached, since a re-imported device can reuse a
  filename.
- Companion fixes in WebConfig 2.30.html, both found from a real
  wipe-and-restore where themes came back but custom icons and .ir
  devices did not:
  \* normaliseRestoredCustomIcon() overwrote each restored icon's src -
    which holds the embedded base64 image data in a WebConfig-created
    backup - with a live remoteApiUrl(path) pointing at a
    /icons/Custom file that no longer existed on the wiped card. The
    embedded bytes were discarded, so syncIconAssets() had nothing to
    upload and the icons vanished on the next sync. It now only points
    src at the remote when there is no embedded data to keep.
    normaliseRestoredTheme() had the same latent bug and got the same
    guard (themes happened to survive because their rgb565 is
    regenerated at sync time).
  \* WebConfig's own backup now fetches and embeds /devices/\*.ir bytes
    into the same deviceFiles array the firmware writes, so a
    browser-made backup can restore file-backed devices too.

## 2.62 - 2026-08-03

- Fixed the status bar still showing "--:--" on a remote that has never
  had Wi-Fi set up. 2.58 gave \*backup timestamps\* a manual-time/1pm-
  2026-01-01 fallback but never touched the actual system clock, which
  was the real complaint: applyClockMode() bailed out at
  "if (clockUseInternetTime) return;" before setting anything, and
  internet time is the default, so with no Wi-Fi profile the clock was
  simply never seeded and time(nullptr) stayed invalid forever.
  applyClockMode() now keeps an already-valid clock, otherwise seeds it
  from the last manually-set time, otherwise from the fixed 1pm on
  1 January 2026 default - in every clock mode, not just manual. A real
  NTP sync still overwrites the seed the moment one succeeds.
- Extracted that fallback as defaultClockSeedEpoch() and pointed
  backupTimestampNow() at it too, so the backup label and the device
  clock can no longer disagree about the default.

## 2.61 - 2026-08-03

- Found the rest of why a WebConfig restore never brought back every
  device. 2.60 put file-backed devices' \*metadata\* into the backup so a
  restore could at least list all six, but listing was as far as it could
  ever get: an OpenRemote Studio / IRDB device exists only as a
  /devices/\*.ir file, buildRuntimePayload() deliberately omits fileBacked
  devices from runtime.json, and POST /api/config never writes /devices -
  so the three file-backed devices reappeared in the browser and then
  vanished again on the next sync/refresh, exactly as reported. The
  backup also never carried the .ir bytes themselves, and there was no
  HTTP route that could write one back: /api/devices/file was
  DELETE-only.
- createLcdFullBackup() now embeds /devices as base64 (new deviceFiles
  array) alongside the existing icon/theme embedding.
- convertWebBackupToRuntime() restores those files, so the LCD's own
  portable restore path (different remote, or a fresh SD card) recovers
  file-backed devices too rather than only the ones in runtime.json.
- Added POST /api/devices/file, mirroring the existing upload handlers:
  sanitised .ir filename, staged through /tmp, validated with the same
  uploadedIrFileLooksValid() header check the USB import path uses, then
  renamed into /devices and registered via rememberSavedIrDeviceFile()
  so /devices/index.txt stays correct. Serial-logged at every failure
  point.
- Companion change in WebConfig 2.29.html: a restored full backup's
  deviceFiles are held and POSTed to that new route during the next
  sync, before the runtime payload, so the files exist by the time the
  remote re-reads its configuration.
- WebConfig 2.29.html also replaces the small "No activities yet" card in
  the screen designer with the full-screen loading-screen artwork
  (identical background, glow, OpenRemote logo lockup and core), with the
  orbiting arc completed into a solid ring since nothing is loading, and
  "Loading..." reading "No Activities" instead.

## 2.60 - 2026-08-03

- Fixed a WebConfig JSON restore (SD card or a file saved to a computer)
  only ever recovering some devices, even though the LCD's own restore
  of the identical file recovered all of them. buildRuntimePayload()
  (WebConfig) deliberately excludes fileBacked devices - OpenRemote
  Studio/IRDB imports living purely as /devices/\*.ir files - from
  runtime.json's devices array, since GET /api/config merges those back
  in for live display instead. createLcdFullBackup() copied
  runtime["devices"] straight into the backup, so its JSON never had
  them either; the LCD's restore didn't notice because it also restores
  the whole /devices folder as real files, but WebConfig's browser-side
  restore only ever reads the backup's JSON, which is now the only place
  a fileBacked device could come from at all. createLcdFullBackup() now
  calls the same appendIrDeviceFileSummaries() GET /api/config already
  uses, so every device is actually represented in the backup JSON
  itself, not just those synced into runtime.json.

## 2.59 - 2026-08-03

- Fixed an edited custom theme's image never updating on the LCD after
  saving a crop/zoom change, even though WebConfig's own screen-designer
  preview updated correctly. applyRuntimeTheme() has a fast path that
  reuses a page slot's already-decoded PSRAM wallpaper whenever the
  requested path matches what that slot last loaded, on the reasonable
  assumption the same SD path still holds the same pixels - editing a
  theme's image re-uploads the .rgb565 to that same path (the theme's id
  doesn't change), so nothing ever invalidated the cached pixels. Added
  invalidateWallpaperCacheForPath(), called from handleThemeUploadData()
  right after a .rgb565 upload completes, so every page slot currently
  showing that path is forced to re-read fresh bytes next render.
- Fixed touch staying dead until a physical reset button press after
  "Restore Factory Settings": handleFactoryReset() used a plain
  ESP.restart() (restartPending), the same class of soft app-level
  restart that displayDriverDropdownEvent()/touchDriverDropdownEvent()
  etc. already deliberately avoid via hardRestartPending
  (esp_rom_software_reset_system()) for any change needing a genuine
  peripheral reinit. Switched Factory Reset to the same hard-restart
  path.
- WebConfig's "Backup All Categories as One File" saved to the remote SD
  card silently failing was invisible: downloadBackupFile()'s SD branch
  already set a precise status (success or the real upload error) via
  setBackupStatus(), but backupAllCategories()'s own trailing .then()
  unconditionally overwrote it with a generic "Saving..." message that
  read as success either way. Fixed to only show the generic message for
  a browser download, not an SD save. Also added Serial diagnostics to
  handleBackupUploadData() (start/write/rename failures), matching the
  sibling WebConfig/IRDB upload handlers, which never logged anything -
  if the SD save still fails, serial output should now show why.
- Replaced the "Slide to unlock after sleep" lock-screen toggle (Display
  settings) with a "Wake" dropdown: Motion (default) is today's
  behaviour - motion lights the LCD directly. Button leaves the LCD dark
  on a motion-only wake: the MCU still comes fully out of light sleep
  (network/keypad polling resume normally, so a physical button press
  gets its usual instant response and fires its command exactly as
  before), but only that button press ever turns the backlight on.
  Implemented as a bounded (8s) awaitingButtonWake window in
  enterLowPowerWait()/loop() after a motion-only light-sleep wake, so a
  missed window just falls back to a normal light-sleep re-arm rather
  than leaving the MCU spinning awake indefinitely. The existing
  BLE-connected-idle motion wake is gated the same way. Deep-sleep wake
  is unchanged for now - motion still lights the LCD there regardless of
  this setting, since distinguishing which pin woke EXT1 and holding the
  LCD dark through a full setup() reboot is a materially bigger, riskier
  change than the light-sleep case and deep sleep's much longer idle
  threshold makes it the less common case this setting matters for.
  Removed the entire lock-screen mechanism (renderUnlockPage(),
  lockActive, the slide-to-unlock overlay) since it's fully superseded.
  Companion change in WebConfig 2.27.html: same toggle replaced with a
  "Wake method" Motion/Button dropdown, synced via the existing
  settings JSON (slideToUnlock field renamed to wakeMode, now numeric
  0/1 instead of boolean).
- WebConfig 2.27.html also fixes: the Motion sensitivity slider showing
  a raw 1-100 percentage instead of the same pickup-angle-in-degrees
  label the remote's own LCD slider already shows for the identical
  value (mirrored motionWakeAngleDegrees()'s conversion); "This is not a
  valid Custom Icons/Themes backup file" rejecting every backup that
  actually mattered, since a remote-created full backup's data.icons/
  data.themes/themeAssets are firmware's {path,data} shape (no name/src/
  image fields at all), not WebConfig's own {name,src} export shape -
  restore now accepts and decodes both; missing icons/theme wallpapers
  (blank "?" boxes) after restoring a full backup saved to a computer,
  for the same {path,data} vs {name,src} reason, now decoded directly
  from the embedded base64 instead of assuming a live path on whichever
  remote happens to be connected; and the "ugly" blank Activities
  screen-designer canvas when no activities exist yet, replaced with a
  branded empty state (matching the loading screen's visual language)
  that explains new activities/devices are added from the menu on the
  left.

## 2.58 - 2026-08-03

- Backups created on the LCD (createLcdFullBackup()) showed "Date
  Unavailable" whenever Wi-Fi had never been set up: clockUseInternetTime
  defaults true, and with no Wi-Fi profile configured time(nullptr) never
  becomes valid, while applyClockMode() only ever applies the saved
  manual clock while in manual mode - so backupDateStrings() fell back to
  an "Uptime N seconds" stamp that formatBackupDisplayDate() can't parse.
  Added backupTimestampNow(), used only for backup timestamps: real time
  if valid, else the last manually-set clock, else a fixed default of
  1pm on 2026-01-01.
- The Wi-Fi QR settings page inherited the user's normal (often short)
  screen timeout plus a 15-minute grace period. It now ignores the
  normal timeout entirely while open and only sleeps after a flat 30
  minutes of inactivity, so it stays lit for as long as someone is
  actually scanning it.
- Added a thin animated blue bar under the LCD backup/restore status
  text ("Creating full backup...", "Restoring full backup...") that
  bounces left/right while the operation is running, stepped once per
  file from inside copySdTree()/embedSdFilesAsBase64()/
  restoreEmbeddedFiles() since the operation itself runs synchronously
  on the UI core with no timer available to drive a real lv_anim.

## 2.57 - 2026-08-03

- Found the real cause of the setup AP never starting, via 2.56's added
  logging: startSetupAccessPoint() was reaching requestWebServerStopAndWait(),
  which timed out every single time. requestWebServerStop() sets
  webServerStopRequested = true unconditionally, but that flag is only
  ever cleared by the HTTP worker task's own loop - and that task is
  only created lazily, by requestWebServerListen(). The very first time
  WebConfig is opened with no saved Wi-Fi network (a fresh boot, or
  right after Factory Reset), the worker doesn't exist yet, so nothing
  could ever clear the flag: it got stuck true permanently, and every
  later requestWebServerStopAndWait() call (from startSetupAccessPoint(),
  recoverWifiRadio(), etc., for the rest of that boot) timed out
  immediately for the same reason. requestWebServerStop() now checks
  whether the worker task actually exists first and just marks the
  server already-stopped directly if not, instead of setting a flag
  nothing will ever pick up.

## 2.56 - 2026-08-03

- Diagnostic build only: 2.55's servicePageStripChange() fix did not
  resolve the setup AP/QR page never appearing - live serial over 90s
  of reproduction attempts showed zero AP-related output at all, not
  even "Setup AP: failed to start", meaning startSetupAccessPoint() is
  likely never even being reached. Added Serial logging at the actual
  decision points (openSettingsView()'s enteringQrPage branch,
  jumpToWebConfigQr(), and startSetupAccessPoint()'s own entry/early-
  return points) to find out for certain rather than guessing further.

## 2.55 - 2026-08-03

- Found and fixed the real cause of the setup AP/QR code never appearing
  (including via the new "Open WebConfig" button): settingsView is a
  global that isn't tied to which top-level page is showing, and
  swiping away from Settings to another page (Activities, a device
  page) skipped all the "leaving" cleanup backToSettings() normally
  does - so it stayed pointing at whatever sub-view was last open (e.g.
  SETTINGS_WIFI_QR). openSettingsView() only starts the setup AP /
  connects to a saved network on a genuine settingsView transition, so
  coming straight back to that same sub-view later (a new swipe, or the
  Activities page's own shortcut button) silently skipped that entirely
  and just sat on a stale "Connecting..." state forever, with no AP and
  no QR code. servicePageStripChange() now runs the same
  backToSettings() cleanup whenever a swipe leaves the Settings page.
- Added the Wi-Fi password page's show/hide eye toggle to the plain
  OpenRemote menu style too - it only ever existed on the Omote variant.
  Narrowed the password field from 224 to 184px to make room for it.

## 2.54 - 2026-08-03

- Redesigned the empty Activities page (shown whenever WebConfig hasn't
  synced any real activities yet) from plain "No activities / Sync real
  activities in WebConfig" text into a proper empty state: a recreated
  OpenRemote brand mark (WebConfig's .logo emblem - glow, ring and dot in
  brand blue 0x2F8CFF - rebuilt from plain LVGL circles, since there's no
  bitmap logo asset bundled into this firmware), a friendlier heading/
  subtitle, and a small "Open WebConfig" button.
- That button (jumpToWebConfigQr()) jumps straight to Settings > Wi-Fi
  Config from any page - Settings is always pages[0], so it points
  currentPage/pageUi at it directly (no slide animation, since this is
  meant to load instantly) and lets openSettingsView()'s own
  pendingUiRefresh render the QR page once currentPage is correct.

## 2.53 - 2026-08-03

- Fixed Restore Factory Settings wiping hardware/diagnostic preferences
  (LCD/touch driver choice, Debug menu toggles, Menu Style) via a blanket
  preferences.clear() - confirmed live: after a reset, Split Line came
  back enabled (its no-preference-found default) and the LCD driver
  reverted to LovyanGFX. Those are meant to survive a Factory Reset; only
  Format SD Card should wipe them. preferences.clear() has no selective
  mode, so handleFactoryReset() now reads those specific keys out first
  and restores them after clearing everything else. handleSdRebuild()
  (Format) previously never touched Preferences at all - it now clears
  them too (no restore), since Format is meant to be the thorough reset.

## 2.52 - 2026-08-03

- Fixed "Forget this network" on an open Wi-Fi network's manage page
  falling through to the password-entry keyboard instead of exiting -
  forgetSavedWifiEvent() always re-rendered the same page afterward,
  which only makes sense for a real password (re-enter a new one); an
  open network has nothing to type, so it now exits straight back to the
  Wi-Fi list instead.
- Increased the Clock page's date/time roller "rubber band" settle
  animation from the default theme's 200ms to 320ms for a slower, more
  pronounced pull-back after a drag/flick. A roller drives its own
  drag/release logic rather than LVGL's generic elastic-scroll system,
  so anim_time is the only publicly exposed lever here - the settle
  path itself (ease-out) is hard-coded inside LVGL's roller widget and
  would need patching the vendored library to change further.

## 2.51 - 2026-08-03

- Fixed no LCD path existing to forget an open (password-free) Wi-Fi
  network. chooseWifiNetwork() saved and reconnected to an open network
  immediately without ever visiting SETTINGS_WIFI_PASSWORD - the only
  page with a Forget button - so once saved, an unwanted open network
  (e.g. a neighbour's) could only be forgotten via WebConfig. Tapping an
  already-saved open network now opens that same manage page instead of
  silently reconnecting; a brand new open network still connects in one
  tap as before. Also corrected that page's "A password is saved"/"Use
  saved password" copy for open networks (saved with an empty password),
  which read as if a real password existed.
- Verified handleSdRebuild() (Format) and handleFactoryReset() (Restore
  factory settings) against expectations: Factory Reset already leaves
  /backups untouched and only recreates the folders it just erased
  (createSdFolderIfMissing() is a no-op for everything else, so looping
  it over the full sdFolders[] list has no observable effect beyond
  that); Format already excludes /backups, /www and /firmware from its
  erase list. No code change needed - both already matched.

## 2.50 - 2026-08-03

- Fixed a full backup being useless for restoring onto a different
  remote, or this remote with a fresh SD card. createLcdFullBackup()
  only ever recorded nativeAssets, a \*path\* to a sibling "_assets" folder
  it copies custom icons/theme wallpapers into on the same SD card -
  data["icons"] was always written as an empty array, and restore
  trusted nativeAssets blindly, failing outright ("Native backup assets
  are incomplete") instead of falling back whenever that exact folder
  didn't already exist locally.
- createLcdFullBackup() now embeds every custom icon (/icons/Custom) and
  theme wallpaper (/themes/Default, /themes/Custom) as base64 directly
  in the backup JSON (data.icons, new themeAssets field), in addition to
  the existing on-device folder copy.
- restoreLcdFullBackup() now checks whether the referenced _assets
  folder actually exists on this SD card before trusting it, instead of
  assuming any non-empty nativeAssets path will resolve here.
- convertWebBackupToRuntime() (the portable fallback path) now decodes
  and writes back the embedded icon/theme files before rebuilding
  runtime.json, instead of only ever reconstructing path references to
  files it assumed already existed.
- Companion fix in WebConfig 2.25.html: its own "Backup All" button
  builds a full-backup JSON entirely client-side from data already in
  the browser and never went through createLcdFullBackup() at all, so
  it had the identical gap independently - customIcons/customThemes
  only ever held a path back to this device. Now fetches and embeds the
  actual file bytes as base64 before download, for both the full backup
  and the standalone Custom Icons/Themes exports.

## 2.49 - 2026-08-03

- Menu Style "Omote" now matches OpenRemote_2.0's real settings screen
  instead of an invented dark-card look: flat 0x303030 boxes (radius 8px,
  no divider-and-chevron card styling), 40x22 switches, 0x2196F3 accent
  (LVGL's own default-theme blue, which is what that project actually
  renders since it never overrides it), and muted secondary text via
  LV_OPA_60 rather than a fixed grey - all read directly from
  OpenRemote_2.0's gui_settings.cpp/guiBase.cpp and the LVGL default
  theme it inherits from, not guessed. Applied across every settings
  page (Home, Display, Wi-Fi, Wi-Fi Password, Wi-Fi QR, Bluetooth, Clock,
  Clock City, Buttons, Debug, Battery, Backup/Restore, About) - previously
  only Home and Display had an Omote variant at all.
- Added an iOS-style push/pop transition between settings pages under
  Omote style: snapshots the outgoing page via lv_snapshot_take() (PSRAM-
  backed, freed right after), lets the new page render at rest, then
  slides the new page in over the old (forward) or the old page off to
  reveal the previous one (back). OpenRemote_2.0 has no such navigation
  of its own to match - this recreates the iPhone Settings app's feel on
  top of this project's existing per-view sub-pages.
- Redesigned the Wi-Fi password keyboard to match a reference layout:
  title, password field with a show/hide eye toggle, Cancel/Join pills
  above the grid, a symbols/backspace header row, and a shift + dismiss-
  to-Enter key flanking the space bar - reskinned in this project's own
  flat palette rather than that reference's colours.
- Fixed a real, pre-existing bug surfaced while testing this: several of
  the manual clock-set roller option buffers (month, hour, minute) were
  sized to the exact byte needed, and buildNumberOptions()'s own overflow
  check can't tell "fits exactly" from "doesn't fit" - it silently
  dropped the last entry every time. That's why December, hour 23 and
  minute 59 were all missing from their rollers, on both menu styles.
  All option buffers now carry real headroom. Also switched the hour
  roller to 1-12 with a separate AM/PM roller instead of 0-23, and
  extended the year roller from 2024-2035 to 2024-2099.
- Fixed the Internet Time switch being impossible to turn on despite a
  saved Wi-Fi network existing: it was gated on hasSelectedWifiProfile(),
  which only checks the currently-\*selected\* SSID, not whether any
  network is saved at all. requestInternetTimeSync() had the identical
  gate, which also silently broke the advertised "boot and daily 3am
  sync" for anyone whose Wi-Fi toggle wasn't already on. Both now accept
  any saved profile and auto-select one if none is active.
- Several smaller Omote-page fixes found via on-device testing: dropdown
  list popups had no text colour of their own and fell back to the
  default theme's dark-on-dark text; six pages placed their first card at
  the same spot as the shared back button, hiding it entirely, while
  others still used the old blue OpenRemote-style button colour; the
  WebConfig QR page wrapped the QR code in a card and let its bottom text
  run past the (non-scrollable) content bounds; the Buttons page's
  "No button pressed" label was positioned to only look centred by
  coincidence; and three Debug page dropdown row labels ("Backlight PWM",
  "Touch Driver", "Drive Strength") didn't fit next to their own
  dropdown at this style's row width.

## 2.48 - 2026-08-02

- Raised the LCD_EN rail's touch-controller settle time from 120ms to
  300ms in lcdPowerOn() (boot/deep-sleep-wake) and from 240ms to 300ms in
  recoverTouchControllerPower() (I2C-recovery rail cycle), via a shared
  TOUCH_POWER_ON_SETTLE_MS constant.
- Prompted by an overnight investigation on the separate OpenRemote_2.0
  tree (PHANTOM_TOUCH_FINDINGS.md, 2 August 2026), which measured the
  FT6x06 touch family needing roughly 300ms from power-up to a stable
  capacitive baseline. Calibrating sooner while LCD DMA traffic starts
  moments later can leave the baseline hypersensitive, producing ghost
  touches until it re-tracks. This firmware already waited longer than
  that project's original 5ms, but still short of the measured figure.
  The panel bus was already quiet across this window (the touch probe
  runs before tft.init()/DMA starts in setup()), so only the delay
  values changed, not the ordering.
- Not yet validated against a reproducible ghost-touch case on this Rev 5
  unit - the existing touchQuarantineActive double-read mechanism (2.43)
  already covers the "reject a lone post-DMA sample" case this filter
  would otherwise add.

## 2.47 - 2026-08-02

- Fixed a boot-window crash surfaced by loading WebConfig right after
  flashing: a task_wdt abort inside ArduinoJson's JsonDeserializer::
  skipQuotedString, confirmed twice live via serial with an identical
  backtrace. First fix attempt targeted the wrong function
  (handleRuntimeConfigDownload) and the crash reproduced again on retest
  with the exact same signature - decoding the second backtrace pointed
  at ensureBluetoothRuntimeDevice() instead, called once from
  serviceBluetooth() on the first loop() tick after boot whenever the
  remote is BLE-bonded. It only looked WebConfig-related because both
  happen in the same few seconds after a fresh boot; the timing was
  coincidental, not causal.
- Root cause, confirmed for real this time: ArduinoJson reads a File one
  byte at a time while scanning quoted string values (icon/theme base64
  data in runtime.json can be large), and never yields during the whole
  parse. With enough embedded image data this alone can run long enough
  to starve the idle task and trigger a hard reboot.
- Added readSdFileToPsramBuffer(): reads the whole file into a PSRAM
  buffer with a handful of large, yielded reads, then deserializeJson()
  parses from that RAM buffer instead of streaming byte-by-byte off the
  SD card. Applied to every deserializeJson(doc, file) call site reading
  runtime.json or a backup file: handleRuntimeConfigDownload,
  loadRuntimeConfig, uploadedRuntimeConfigLooksValid,
  runtimeConfigFileLooksValid, ensureBluetoothRuntimeDevice (the one that
  actually crashed), persistSettingsToRuntimeConfig, restoreLcdFullBackup
  and the boot-time IRDB manifest read - every such call site in the
  file, not just the ones caught crashing.

## 2.46 - 2026-08-02

- Adds Debug > Backlight PWM: 640 Hz / 1 kHz / 5 kHz / 25 kHz. Applies
  instantly via ledcChangeFrequency() (no reboot), so frequencies can be
  A/B tested against the touch debug overlay in one sitting.
- New phantom-touch lead, from directly comparing this firmware against
  the user's own working copy of the official OMOTE firmware: OMOTE runs
  its LCD backlight PWM at 640 Hz (tft_hal_esp32.cpp, ledc_timer.freq_hz)
  and calls ledc_stop() outright at full brightness. This project has run
  25 kHz since 1.05, when it was raised from 5 kHz to silence audible
  backlight whine. The backlight LEDs sit behind the touch sensor on the
  shared LCD rail, and 25 kHz puts its 5th/7th harmonics (125/175 kHz)
  inside the FT5x06's ~100-200 kHz sensing band, where 640 Hz cannot
  reach with any meaningful amplitude.
- Consistent with every observation so far: phantom touches vanish
  entirely on the rare boot where the backlight fails to come on (PWM
  not switching at all), vanish on Arduino_GFX (removes the second,
  LCD-bus noise contribution), ease off at 16 MHz, and never appear on
  OMOTE despite identical LovyanGFX 40 MHz DMA. It also explains why
  2.43's back-to-back double-read validation did not help: these are
  genuine FT5x06 detections, not corrupted I2C reads, so the chip
  reports the same phantom point twice and passes validation.
- Note that at exactly 100% brightness the duty is 0, which holds the pin
  at a static level and stops switching regardless of this setting - so
  100% brightness is itself a zero-flash test of the same theory.

## 2.45 - 2026-08-01

- Fixed: on the OMOTE-style Display page, dragging a slider knob
  vertically scrolled the slider's own card out of view instead of
  scrolling the page. scrollSafeSliderEvent's vertical-drag handler was
  calling lv_obj_scroll_by() on the slider's direct parent, which used to
  always be the page's scrollable "content" object - but OMOTE-style
  sliders live inside an intermediate (non-scrollable) card container, so
  that scrolled the card instead. Added findScrollableAncestor() to walk
  up to the actual scrollable ancestor regardless of nesting.
- Fixed: OMOTE-style Display page dividers sliced through the bottom of
  the slider knob directly above them whenever a slider followed another
  slider in the same card. The divider line was positioned at a fixed
  row-boundary offset that fell inside the knob's padded (24px, due to
  styleModernSlider's 6px knob padding) hit area. Repositioned dividers
  to sit a few pixels below each knob's actual bottom edge instead.

## 2.44 - 2026-08-01

- Adds a "Menu Style" option to Debug > Menu style: "OpenRemote" (this
  project's existing bordered-row list) or "OMOTE" (dark rounded cards
  grouped by section, thin dividers between rows, chevron-style
  navigation rows) - matching the two OMOTE reference photos the user
  supplied. Purely a rendering choice, read live by each render\*Page()
  function, so it applies immediately with no reboot.
- This is a SAMPLE rollout covering only Settings home and the Display
  page, to confirm the look on hardware before extending OMOTE styling
  to the rest of the Settings pages (Wi-Fi, Bluetooth, Buttons, Debug,
  Backup, About, etc.).
- Added reusable OMOTE-style helpers: makeOmoteCard() (dark rounded
  card), makeOmoteDivider() (thin row separator), makeOmoteRow() (name +
  sub-value row with either a switch or a chevron). makeDisplaySlider()
  gained optional parent/x/width parameters so its existing slider logic
  can be reused unmodified inside OMOTE-style cards.

## 2.43 - 2026-08-01

- Confirmed via the user's own official OMOTE-Community reference
  firmware build (identical Rev 5 hardware, LovyanGFX, 40MHz DMA) that
  it has zero ghost touches. Its Touch_FT5x06 driver does two things
  ours never did: it bypasses the Arduino Wire library entirely (direct
  I2C register access), and validates every read by taking a second
  immediate back-to-back read and only accepting the sample if the two
  match byte-for-byte, retrying up to 5 times.
- Adds Debug > Display driver > Touch Driver: "Adafruit" (this
  project's own Wire-based reads, now with the same back-to-back
  double-read validation added directly to readTouchSample) or
  "FT5x06" (LovyanGFX's own Touch_FT5x06 driver, attached via
  tft.attachLgfxTouch() before tft.init() - only takes effect with the
  LovyanGFX LCD driver). Defaults to "Adafruit" (unchanged prior
  behaviour, now hardened); requires a reboot to change.
- The double-read validation is done as two reads within the same
  function call, not across separate ~30ms LVGL polls - a real finger
  can't move in that gap so drags still match easily, unlike an
  earlier attempt (documented in CODEX_HANDOFF.md, firmware 2.23) that
  compared against the previous poll's stale sample and had to be
  reverted for freezing touch mid-drag.

## 2.42 - 2026-08-01

- Ghost-touch diagnostics: user testing confirmed LovyanGFX's DMA
  parallel bus causes phantom touches (worse at 40MHz, reduced but not
  gone at 16MHz) while Arduino_GFX (no DMA) has none. Investigation
  found any DMA-capable parallel driver on the ESP32-S3 has to go
  through the same LCD_CAM peripheral LovyanGFX already uses - there is
  no second one to swap to, so a from-scratch replacement driver was
  very unlikely to help. Adds a lower-risk, more targeted experiment
  instead: a Debug > Display driver "Drive Strength" option
  (Weakest/Weak/Default/Strongest) that sets GPIO pad drive capability
  on the parallel bus WR strobe and 8 data lines. Lower drive strength
  slows edge rates on those pins, which can reduce high-frequency noise
  coupling into the neighbouring I2C touch bus without changing the bus
  clock or giving up DMA. Defaults to "Default" (unchanged prior
  behaviour); LovyanGFX only.

## 2.41 - 2026-08-01

- Battery life: runs the LIS3DH accelerometer in low-power mode (8-bit,
  LPen=1) instead of normal mode for every idle/wake-detect
  configuration (BLE-connected idle, light-sleep motion wake, deep-sleep
  motion wake) - cuts its standby current for the states that can run
  unattended the longest, without changing the interrupt-based wake
  logic itself.
- Battery life: sets an explicit 100-200ms BLE advertising interval
  while disconnected (pairing/reconnect only - never touches the
  active-connection interval, so Chromecast HID stays fully responsive
  and connected).
- Wake latency: defers BLEDevice::init() until after the first LVGL
  frame is drawn and the backlight is on. It previously ran before the
  LCD panel was even initialized, so waking back into a Bluetooth-bound
  activity or device (the common case after deep sleep) paid a few
  hundred ms of blocking Bluedroid stack bring-up before anything was
  visible. Pure reordering - applyBluetoothState() already no-ops when
  Bluetooth isn't actually needed yet.

## 2.40 - 2026-08-01

- Reverts 2.39: dropping the ghost-touch debounce's 12px proximity check
  to fix hesitant swipes let ghost touches back in almost immediately.
  Restores the exact 2.38 debounce behaviour. The swipe hesitation is
  the lesser problem until the actual noise source is pinned down (see
  2.38's LCD driver/clock/buffer diagnostics).

## 2.39 - 2026-08-01 - REJECTED / DO NOT USE

- Dropped the ghost-touch debounce's 12px position check to fix hesitant
  swipes into Settings, but ghost touches returned almost immediately on
  hardware. Reverted by 2.40.

## 2.38 - 2026-08-01

- Fixes the Wi-Fi password keyboard's backspace key overlapping the "m"
  key by ~30%. Recomputes the last letter row and its neighbors to tile
  the available width with no overlap, and adds a pressed-state colour
  change to every key so a tap now gives visible feedback.
- Adds a swipe-right-to-go-back gesture anywhere in a nested Settings
  view, doing exactly what the existing back button does.
- Redesigns every switch and slider (Settings and lock/brightness
  panels) with a shared dark track, blue accent fill and plain white
  knob, replacing LVGL's unstyled default theme.
- Button Test mode already suppressed real IR/BLE transmission, but its
  pulse reused the same red flash as a genuine send, making the two
  indistinguishable. It now flashes the status pill green instead.
- Fixes swipe-back never firing on Settings pages with a scrollable
  content (e.g. Display): LVGL claims any scrollable ancestor as a
  touch's scroll target as soon as one exists, regardless of drag
  direction, which starves gesture detection. Detects the swipe from
  the raw touch-down/up points in lvTouchRead instead.
- Fixes dragging a Settings slider (Brightness, etc.) refusing to
  scroll the page: the existing scroll-safe-slider logic stopped the
  slider's value from drifting during a vertical drag but never
  actually scrolled the list itself. It now drives the scroll directly
  once vertical intent is detected.
- Ghost-touch experiment: stops the touch-quarantine timeout from
  power-cycling the LCD/touch rail and rewriting the FT5x06's
  power-mode/scan-timeout registers. Firmware 1.98 never touched those
  registers at any point (boot, sleep, or wake) and had no phantom-
  touch problem; every version since that configures them has had some
  degree of it.
- Adds a runtime-selectable LCD driver (Debug > Display driver): the
  current LovyanGFX 40MHz parallel-DMA path, or the exact synchronous
  Arduino_GFX path firmware used before 2.07, to test whether the DMA
  transfers are an electrical contributor to phantom touches. Also adds
  an LCD write-clock choice (40/27/20/16/10MHz) and a single/double
  draw-buffer choice, both LovyanGFX-only. All three require a reboot
  to take effect.

## 2.37 - 2026-08-01

- Fixes persistent tile selection before the first LVGL layout pass. The
  visible tile is now positioned, selected and laid out before its controls
  are built, followed by one complete screen invalidation after mutation.
- Restores firmware 2.09's passive touch-controller startup exactly: the
  FT5x06 is detected but no operating-mode or threshold registers are
  rewritten during boot.
- Actually fixes the blank-center display: lv_obj_remove_style_all() on
  each page-strip tile was wiping the x-position lv_tileview_add_tile()
  had just assigned, leaving every tile stacked at (0,0) so the strip
  never really scrolled regardless of which page was "active." Tile
  position is now restored immediately after the style reset.
- Fixes touch going permanently dead after light/deep sleep: the
  touch-quarantine latch had no timeout and could wait forever for a
  clean release that a noisy post-wake I2C bus might never deliver. It
  now force-clears after 2s and runs the existing (previously unused)
  touch-rail recovery routine.
- Fixes activity sliders being hijacked into a page swipe after 2-3px of
  drag: their card containers are now scrollable (chaining disabled) so
  LVGL picks the card, not the page strip, as the drag target, letting
  the thumb's own drag handler keep the whole gesture.
- Reduces random phantom touches, especially right after sleep/wake: a
  new touch-down now requires two consecutive matching samples instead
  of accepting a single sample, filtering out single-frame electrical/
  capacitive noise from the shared LCD/touch rail settling.

## 2.36 - 2026-08-01

- Restores the colour-corrected LCD staging band to internal DMA-capable
  memory. The accidental PSRAM staging introduced with the persistent page
  strip could transfer only the first and final invalidated bands reliably.
- Keeps the FT5x06-compatible touch controller in active polling mode.
  Firmware 2.35 incorrectly selected monitor mode during initialisation,
  causing delayed, stale and phantom coordinates on this Rev 5 panel.

## 2.35 - 2026-08-01

- Keeps the persistent native LVGL page strip, but makes the destination
  tile visible before rendering its controls so LVGL does not discard the
  off-screen invalidation and leave only the slot wallpaper shell visible.
- Restores firmware 2.09's proven single-frame FT5x06 sampling while keeping
  the clean-release quarantine used after UI rebuilds and display wake.

## 2.34 - 2026-08-01

- Keeps the persistent native LVGL page strip and its finger-following
  navigation introduced in 2.32.
- Serialises each calibrated 32-row DMA transfer before reusing the shared
  colour-correction buffer, preventing all but the first LCD band from
  being overwritten while the parallel display bus is still transmitting.

## 2.33 - 2026-08-01

- Keeps the new persistent, finger-following LVGL tile strip from 2.32.
- Replaces the unsupported single 153600-byte LCD DMA transfer with the
  proven pair of 32-row LVGL DMA buffers; rendering remains double-buffered
  and native LVGL, with no screenshot or pixel-push navigation fallback.
- Keeps the FT5x06 awake during ordinary display/light sleep because its
  deep-hibernate register cannot reliably be released over I2C on Rev 5.
  LVGL gesture state is reset and touch is quarantined until a clean release.

## 2.32 - 2026-08-01

- Replaced PSRAM screenshots and delete/rebuild swipe transitions with a
  persistent native LVGL tile strip modelled on OMOTE's stable navigation.
- Parks Wi-Fi safely during Chromecast BLE idle, then pauses BLE and fully
  recovers the Wi-Fi controller with retries whenever WebConfig is opened.
- Hardened FT5x06 input with matching-frame validation, invalid-coordinate
  rejection, controller sleep/wake commands and a clean-release quarantine.
- Moved LVGL object allocation to PSRAM and added OMOTE-style full-frame
  double buffering, with a safe partial-buffer fallback if PSRAM is absent.
- Resets and quarantines LVGL input whenever a page tree is replaced so a
  stale swipe or release can never be delivered to newly-created controls.
- Restored the proven 2.15 BLE/Wi-Fi handoff: Wi-Fi is fully stopped during
  BLE idle and cold-recovered before station scans or WebConfig startup.

## 2.31 - 2026-08-01

- Ported the focused device-page stability fix from firmware 2.10 onto the
  2.30 branch without changing its 2.09 BLE, Wi-Fi, touch or display core.
- Defers device opening until the LVGL picker callback has returned, avoids
  unsafe snapshot rebuilding for large transient device pages, and reliably
  returns to the exact Home or activity page that opened the device.

## 2.30 - 2026-08-01

- Rebuilt from the proven 2.09 firmware base so its responsive DMA display,
  direct touch path and known-good Chromecast BLE/Wi-Fi coexistence remain
  unchanged.
- Added the complete persistent Debug menu: split-line calibration, touch
  reticle/trail, CPU/RAM, accelerometer and FPS diagnostics, microphone
  source selection, and confirmed soft/full-system reboot controls.
- Added live I2S microphone capture for Chromecast Voice Search while
  retaining the embedded Test Only phrase and blue hold-to-talk overlay.
- Added the one-minute deep-sleep choice and current WebConfig theme-asset
  status/configuration fields. Retained 2.09's charger-aware battery history,
  two-decimal statistics and time-to-full/time-to-empty calculations.

## 2.29 - 2026-08-01 - REJECTED / DO NOT USE

- BLE reconnection and Wi-Fi availability could fail after starting a BLE
  activity. Firmware 2.30 replaces it with the 2.09 radio foundation.

## 2.09 - 2026-07-30

- Replaced release-triggered horizontal page changes with a direct-manipulation
  page strip that follows the user's finger throughout the swipe.
- Added PSRAM-backed previous/current/next page previews with natural snap-back
  and snap-forward behavior, including reversing direction before release.
- Cancels the underlying tile or button press as soon as page dragging begins,
  preventing accidental commands while changing pages.

## 2.08 - 2026-07-30

- Fixed forgotten Wi-Fi networks remaining selected as automatic connection
  targets and delaying the WebConfig setup AP with an empty password.
- QR setup now attempts station mode only for a real saved profile and
  immediately starts the open OpenRemote setup AP when none is available.
- Forgetting the active network now disables station auto-reconnect and
  cleanly changes the live QR/WebConfig transport back to setup AP mode.

## 2.07 - 2026-07-30

- Replaced the synchronous Arduino_GFX LCD transfer path with the official
  OMOTE Rev 5 LovyanGFX 40 MHz parallel DMA driver and double buffering.
- Restored anti-aliased LVGL Montserrat text for substantially cleaner
  labels while retaining all existing sizes, layouts and symbols.
- Moved awake LVGL input/render servicing to the start of every loop and
  restored OMOTE's standard scroll threshold and momentum for smoother,
  more immediate page movement.
- Preserved RGB565/RGB666 output, gamma/saturation calibration, inversion,
  display sleep, deep sleep and the existing OpenRemote feature set.

## 2.06 - 2026-07-29

- Fixed the deep-sleep deadline timer being treated as movement whenever a
  Rev 5 wake input briefly deferred entry into deep sleep.
- Restored the LIS3DH high-pass reference sequence for deep sleep so the
  stationary gravity vector cannot continuously assert its wake interrupt.
- Keeps the display, LCD controller and backlights off while retrying deep
  sleep, so only real accelerometer or keypad input can wake the screen.
- Added explicit serial diagnostics for every condition that can postpone
  deep sleep, making power-state failures visible without waking the LCD.

## 2.05 - 2026-07-28

- Added authenticated WebConfig Clock controls that mirror the LCD Clock
  page: status-bar visibility, Internet time, city/UTC offset and manual
  date/time now read from and write directly to the remote.
- Added WebConfig Wi-Fi discovery, saved-password reconnect, forget and
  password-based connection APIs without exposing stored passwords.
- Preserved the open setup AP while WebConfig scans for or joins a home
  network, so a new remote can be configured from a phone or computer.
- Made the captive splash link directly to 192.168.4.1 and added explicit
  fallback text for Apple captive windows that cannot open the full browser.
- Increased the USB SD-file idle allowance so large WebConfig transfers do
  not fail while the remote services its display and serial diagnostics.
- Matched the USB parser budget to Studio's 1 KB transfer window so every
  chunk is acknowledged before display or sleep work can interrupt it.
- Suspended light/deep sleep while a Studio USB SD-file transfer is active,
  then restored the user's normal sleep behavior after completion.

## 2.04 - 2026-07-28

- Fixed the BLE-connected Chromecast idle loop that immediately woke the
  display after every fade by replacing stale raw-delta checks with a
  settled, sustained orientation-angle measurement.
- Recalibrated Motion sensitivity from a 60-degree pickup threshold at the
  least-sensitive end to the previous 3-degree threshold at the most-
  sensitive end, and applied the same range to normal sleep wake interrupts.
- Removed BLE-idle wake-source cleanup for GPIO sleep sources that were not
  armed, eliminating the repeated ESP-IDF "Incorrect wakeup source" error.

## 2.03 - 2026-07-28

- Added OpenRemote Studio USB provisioning for an SD card installed inside
  the remote, including card remount/folder bootstrap and protected writes
  for WebConfig, recovery firmware, version metadata and Default icons.
- Increased the cooperative USB transfer window and file-size limit so
  multi-megabyte WebConfig and firmware files install at practical speed.
- Added an embedded firmware-version marker so Studio can identify selected
  PlatformIO application binaries without relying on their filenames.

## 2.02 - 2026-07-28

- Made charger state select Estimated until full or Estimated until empty,
  with completed-charge retention because Rev 5 exposes CRG_STAT but no
  separate VBUS-present signal to the ESP32-S3.
- Reset the Last Hour measurement whenever the charger is connected or
  removed, while preserving the independent Last 24 Hours history.
- Based the runtime estimate directly on the measured one-hour percentage
  change and rounded estimates over 24 hours to whole day/hour text.

## 2.01 - 2026-07-28

- Increased the LCD About-page precision to two decimal places for Battery
  Level, Rate, Last Hour and Last 24 Hours, including live refreshes.

## 2.00 - 2026-07-28

- Matched the official OMOTE Rev 5 deep-sleep pin isolation sequence:
  powers off LCD/touch and SD, parks their buses, and closes the shared
  I2C bus only after the accelerometer and keypad wake sources are armed.
- Holds every power-gate, wake and active-low output at its safe sleep
  level to prevent peripheral back-feeding during long standby periods.
- Keeps the proven activity-aware behavior: IR-only activities may enter
  light/deep sleep, while Chromecast activities retain BLE HID at 80 MHz.
- Consolidated PlatformIO on one pinned, stable Rev 5 build target with
  timestamped serial output and automatic ESP32 crash decoding.

## 1.99 - 2026-07-27

- Added a pinned PlatformIO build whose ESP32-S3 framework provides
  tickless scheduling and Bluetooth controller modem sleep.
- BLE-connected idle now keeps HID, IR and instant motion/button wake
  available while dropping idle CPU speed to a UART-safe 80 MHz.
- USB serial remains available during BLE idle for Studio and diagnostics.
- Stops both backlight PWM channels after the fade. Live Rev 5 testing
  keeps the LCD/touch rail powered until deep sleep so its shared I2C bus
  cannot interfere with accelerometer wake; the SD card remains mounted.

## 1.98 - 2026-07-24

- Changed the physical Voice Search overlay from red to OpenRemote blue.
- Pre-creates the overlay at boot and defers its first redraw beyond the
  time-critical Chromecast MIC_OPEN window, restoring in-app voice search.

## 1.97 - 2026-07-24

- Added a large animated microphone overlay while Voice Search is held from
  a physical button; release removes it without disturbing the active page.
- Paired with WebConfig 2.04, which removes every reference to a deleted
  device from activities, macros, LCD tiles, delays and physical bindings.

## 1.96 - 2026-07-24

- Replaced placeholder silent Voice Search data with a real 8 kHz mono
  IMA-ADPCM test phrase generated from the supplied "Hello this is a test"
  recording, using the negotiated 20-byte ATVV audio frame size.
- Added standards-compliant AUDIO_SYNC decoder state before the first frame
  and before continuing with silence after the phrase finishes.

## 1.95 - 2026-07-24

- Fixed an unsigned timestamp underflow that could send ATVV AUDIO_STOP in
  the same millisecond a physical key started Hold-to-Talk.
- Refreshes time before ATVV service and keeps a genuinely held voice key
  live until release, retaining a two-minute lost-release safety ceiling.

## 1.94 - 2026-07-23

- Moved ATVV audio-frame notifications to a dedicated core 0 worker so the
  core 1 keypad loop can observe physical Voice Search release immediately.
- Polls the TCA8418 event FIFO throughout a physical voice hold even if its
  interrupt line is not asserted, with serialized audio/control BLE writes.

## 1.93 - 2026-07-23

- Made physical Voice Search release follow the raw TCA8418 matrix key that
  started the hold instead of re-resolving a possibly changed page binding.
- Added physical voice key-edge diagnostics and guaranteed cleanup on BLE
  disconnect, preventing valid key-up events from falling into the timeout.

## 1.92 - 2026-07-23

- Implemented complete ATVV control packets: AUDIO_START now includes the
  trigger, codec and stream ID; AUDIO_STOP now includes its stop reason.
- Added GET_CAPS/CAPS_RESP negotiation and real Hold-to-Talk behavior when
  supported, with valid silent ADPCM frames until the I2S mic is installed.

## 1.91 - 2026-07-23

- Fixed a late-MIC_OPEN race shown by live Chromecast logs: every valid
  microphone-open request is now acknowledged even if button-up arrived first.
- Preserves host events across session cleanup and guarantees a deferred
  release sends AUDIO_START followed by AUDIO_STOP instead of latching the mic.

## 1.90 - 2026-07-23

- Corrected Chromecast Voice Search timing so physical/LCD press sends a
  complete Assistant HID click immediately, allowing MIC_OPEN while held.
- Added an ordered ATVV session: acknowledge MIC_OPEN with AUDIO_START,
  defer release until the microphone is open, then send AUDIO_STOP without
  leaving Android TV's microphone indicator latched on.

## 1.89 - 2026-07-23

- Restricted smart-power memory updates to activity-controlled transitions:
  activity startup records devices on and Activity All Off records them off.
- Manual LCD, physical-button, WebConfig-test and standalone macro power
  commands still transmit normally without changing remembered power state.

## 1.88 - 2026-07-22

- Changed Voice Search from a repeatable one-shot command into a real held
  ATVV microphone button for both physical assignments and LCD tiles.
- Sends one START_SEARCH plus Assistant HID key-down on press, suppresses
  all hold repeats, then sends HID key-up and AUDIO_STOP on release so the
  Chromecast leaves listening mode and begins processing.

## 1.87 - 2026-07-22

- Moved the synchronous WebConfig HTTP server onto a low-priority task on
  ESP32-S3 core 0 so phone page loads and sync uploads cannot starve the
  core 1 LVGL, touchscreen, keypad and sleep loop.
- Gave the HTTP worker sole ownership of server begin, stop, client and
  request handling, including clean cancellation when leaving WebConfig.
- Made runtime sync uploads cooperative and deferred model reload until the
  response has completed, keeping the remote responsive during SD writes.

## 1.86 - 2026-07-22

- Kept station Wi-Fi alive while the Wi-Fi and WebConfig pages are open so
  both pages report the same live connection instead of contradictory state.
- Added up to eight saved Wi-Fi profiles with Use saved password and
  Forget & enter password actions on the LCD.
- Made Wi-Fi scans preserve an existing connection, remove hidden/blank and
  duplicate mesh entries, and reconnect automatically when required.
- Disabled station modem sleep during an active WebConfig session and added
  automatic reconnect/AP fallback if the station connection drops.

## 1.85 - 2026-07-22

- Added the Android TV Voice-over-GATT (ATVV) service beside the existing
  Chromecast HID service, with TX/RX/CTL characteristics and diagnostics.
- Added an assignable Voice Search command using ATVV START_SEARCH followed
  by the Android TV Assistant consumer usage 0x0221.
- Reserved a Rev 5 microphone wiring plan that powers the I2S microphone
  from GPIO45 and reuses the deselected SD bus only during future capture.

## 1.84 - 2026-07-21

- Fixed the BLE-connected idle wake regression that could leave the remote
  paired to Chromecast with a permanently dark, unresponsive display.
- Keeps the LCD/touch and SD rails powered in BLE idle, while retaining the
  dark backlights, stopped IR rail, disabled Wi-Fi and relaxed HID interval.
- Restores the responsive BLE profile and full CPU speed before waking the
  display so movement and physical keys remain dependable.

## 1.83 - 2026-07-21

- Power-gated the complete LCD/touch and SD-card rails while a BLE activity
  is idle, instead of leaving those peripherals powered behind a dark
  backlight while the Chromecast HID connection remains active.
- Restores CPU speed, remounts SD and fully initialises the LCD behind an
  off backlight before showing the first frame, preserving movement wake,
  physical-button wake and mixed BLE/IR activity control.
- Requests a relaxed BLE connection interval and slave latency only while
  idle, then restores the responsive HID connection profile on wake.

## 1.82 - 2026-07-21

- Added a BLE-connected activity idle mode that keeps Chromecast HID
  continuously connected after the normal LCD timeout without entering
  ESP32 light sleep or deep sleep.
- Turns off unused Wi-Fi, keeps the existing dark LCD/backlight state and
  reduces CPU speed only while idle, then restores full speed before the
  screen, touch, IR and physical-button path resumes on movement or input.
- Mixed BLE and IR activities retain normal IR control; IR-only activities
  continue to use the full light-sleep and deep-sleep power-saving path.

## 1.81 - 2026-07-21

- Kept the bonded BLE HID link active for the full lifetime of any activity
  or device page that uses Bluetooth, including while the LCD is asleep.
- Deferred light sleep and deep sleep until the BLE activity is changed or
  powered off, preventing Chromecast playback glitches from disconnects.

## 1.80 - 2026-07-21

- Made QR-page Back cancel any in-flight WebConfig response before shutting
  down Wi-Fi, preventing a disconnected browser from trapping the LCD UI.
- Kept LVGL touch, keypad and power-hold handling alive during runtime JSON
  transfers as well as the main WebConfig HTML transfer.

## 1.79 - 2026-07-21

- Fixed activity-page swipes being blocked by a stale Settings subpage and
  made navigation back to Settings always open the Settings home menu.
- Changed QR-page sleep to a 15-minute awake grace period followed by the
  saved screen timeout, then starts deep-sleep timing after screen-off.

## 1.78 - 2026-07-21

- Unified main Activities-page sliders with nested activity-page sliders so
  both use the same icon scale, card height, text position and row spacing.

## 1.77 - 2026-07-21

- Added Settings > Buttons beneath Display with a global physical-key Repeat
  switch, adjustable first-repeat delay and 1-20 repeats-per-second speed.
- Added a non-transmitting Test Button mode that pulses the pressed key name
  and status pill bright red using the configured delay and repeat timing.
- Moved SD-card mount capacity to About and protected settings sliders from
  accidental value changes while vertically scrolling their pages.

## 1.76 - 2026-07-21

- Fixed temporary device pages becoming trapped when a stale Settings view
  or activity-slider drag flag suppressed their raw horizontal exit swipe.
- Device pages now always accept either horizontal exit direction while
  retaining the brightness, modal, lock and vertical-scroll safeguards.

## 1.75 - 2026-07-21

- Added real standard-keyboard 0-9 BLE commands for Android Button Mapper,
  available to LCD tiles and physical-button assignments in WebConfig.
- Kept the stable single BLE Report characteristic by combining its existing
  Consumer Control field with a six-key keyboard field in one HID report.

## 1.74 - 2026-07-21

- Fixed the root Chromecast command panic in ESP32 BLE 3.3.10: its HID
  helper cannot safely register two same-UUID Report characteristics and
  left the Consumer Control report pointing at an uninitialised service.
- Uses the single Consumer Control report required by the complete Android
  TV profile and translates any saved legacy navigation key usages to it.

## 1.73 - 2026-07-21

- Fixed the confirmed BLE HID crash by retaining one valid server and HID
  characteristic graph for the whole boot instead of deleting it whenever
  Bluetooth becomes temporarily unnecessary, during sleep or for setup Wi-Fi.
- Added a post-pair connection grace period and clean suspend/resume path so
  Chromecast cannot be disconnected in the loop immediately after pairing.

## 1.72 - 2026-07-21

- Fixed the post-pair Chromecast crash by removing the unsafe live teardown
  and rebuild of every runtime object while BLE and LVGL still referenced it.
- Applies Android TV HID navigation mappings during normal runtime loading
  and patches connected command objects in place after saving any migration.

## 1.71 - 2026-07-21

- Changed Chromecast/Google TV direction, OK, Home and Back commands from
  ordinary keyboard keys to 16-bit Consumer Control menu-navigation usages
  so physical controls also work inside Android TV on-screen keyboards.
- Migrates already-saved Chromecast BLE commands in runtime.json and sends
  every Consumer Control press for 20 ms followed by a zero-value release.

## 1.70 - 2026-07-21

- Changed battery time-to-full and time-to-empty estimates of 24 hours or
  longer to friendly day/hour text, for example "14 days 12 hours".

## 1.69 - 2026-07-20

- Ported OMOTE Community's proven Rev 5 deep-sleep shutdown sequence:
  neutralise the complete LCD parallel bus before removing panel power,
  leave the LCD power controls high-impedance, and fully isolate SD/IR.
- Changed deep-sleep motion wake to the Rev 5 active-low latched LIS3DH
  configuration and one EXT1 mask shared by motion and keypad interrupts.
- Kept the responsive existing light-sleep lift detector before the selected
  deep-sleep timeout, then uses OMOTE's conservative wake threshold to stop
  tiny idle vibrations repeatedly rebooting the remote overnight.

## 1.68 - 2026-07-20

- Added a persistent LCD Deep Sleep slider in five-minute steps from 5 to
  30 minutes, directly beneath the normal display sleep timer.
- Kept both backlights dark during boot and deep-sleep restoration until
  LVGL has drawn the first complete frame, removing the white wake flash.
- Refreshed visible About/Battery statistics in place every second without
  changing scroll position, with a five-sample smoothed runtime estimate.

## 1.67 - 2026-07-20

- Used the MAX17048 live CRATE register for immediate charging/discharging
  estimates, with dynamic time-to-full/time-to-empty labels and h/min text.
- Renamed the LCD battery percentage row from Charge to Battery Level.

## 1.66 - 2026-07-20

- Adopted ST's documented high-pass wake recipe, enabling only X/Y/Z high
  threshold events so negative comparator flags cannot hold INT1 active.

## 1.65 - 2026-07-20

- Re-armed light sleep internally after the LIS3DH's identifiable all-axis
  startup event, keeping the display off until real movement or a keypress.

## 1.64 - 2026-07-20

- Let the LIS3DH collect fresh stationary samples before establishing its
  high-pass reference, eliminating the all-axis startup wake transient.

## 1.63 - 2026-07-20

- Captured LIS3DH and TCA8418 interrupt sources immediately after GPIO
  wake so motion and keypad wake events can be distinguished reliably.

## 1.62 - 2026-07-20

- Kept both light-sleep wake inputs on the ESP32-S3 per-pin GPIO wake
  controller, avoiding false motion wakes caused by RTC-muxing ACC_INT.

## 1.61 - 2026-07-20

- Changed LIS3DH lift wake to a direct non-latched interrupt so a transient
  before CPU sleep cannot be preserved and cause an immediate false wake.

## 1.60 - 2026-07-20

- Kept the LIS3DH wake high-pass filter in stable normal mode instead of
  auto-reset mode, preventing the filter from retriggering after sleep.

## 1.59 - 2026-07-20

- Added a short sustained-motion requirement and a calmer LIS3DH threshold
  curve so an ordinary lift wakes promptly without idle false-wake loops.

## 1.58 - 2026-07-20

- Split opposite-polarity light-sleep wake inputs across the ESP32-S3 RTC
  EXT1 controller for LIS3DH motion and GPIO wake for the TCA8418 keypad.

## 1.57 - 2026-07-20

- Added the TCA8418-required GPIO interrupt-status reads before clearing
  INT_STAT, allowing the dedicated power-button GPI event to release INT.

## 1.56 - 2026-07-20

- Cleared every TCA8418 interrupt-status flag after draining its key FIFO,
  preventing a stale active-low keypad interrupt from blocking real sleep.

## 1.55 - 2026-07-20

- Replaced the conflicting generic GPIO light-sleep wake source with the
  ESP32-S3 RTC EXT1 controller, independently waking high from LIS3DH INT1
  or low from the TCA8418 keypad interrupt.

## 1.54 - 2026-07-20

- Moved live voltage, charge rate, hourly/daily change and runtime estimate
  into a Battery section on the LCD About page.
- Retuned the LIS3DH sleep interrupt for gentle, slow lifting using its
  low-cutoff high-pass filter, a lower threshold and immediate detection.

## 1.53 - 2026-07-20

- Added real staged power saving: LCD/controller sleep followed by ESP32-S3
  light sleep with instant LIS3DH motion or keypad wake, then motion-wake
  deep sleep after ten minutes without movement.
- Changed Wi-Fi and BLE to on-demand radios. WebConfig is served only while
  its QR page is open, NTP syncs at boot and once daily, Homebridge wakes
  Wi-Fi only for commands, and BLE runs only for pairing or BLE activities.
- Added persistent battery history, voltage, hourly/daily usage and runtime
  estimates to the LCD Battery page and WebConfig status API.
- Added the configured remote name and installed firmware version to the
  live WebConfig status area.
- Preserved active pages and smart-power memory through deep sleep, and
  made the scheduled 3am clock refresh return directly to deep sleep.

## 1.52 - 2026-07-19

- Made macro tiles on activity pages execute their saved command and delay
  sequence instead of behaving as unbound command buttons.
- Added non-blocking runtime support for nested macros so touch, Wi-Fi and
  display updates remain responsive while a macro runs.

## 1.51 - 2026-07-19

- Preserved nested activity items in the LCD runtime model instead of
  flattening them into unbound command buttons.
- Rendered activity-page activity items as full-width slide controls using
  their selected icons, boundary settings and real activation sequences.

## 1.50 - 2026-07-19

- Replaced the RAM-heavy WebConfig JSON sync path with a streamed SD upload,
  PSRAM validation and atomic runtime-config swap with automatic rollback.
- Delayed runtime reload until the sync response has cleared and reset stale
  activity/device page indexes before rebuilding the live LCD model.

## 1.49 - 2026-07-19

- Clamped MAX17048 fuel-gauge percentages to 100% so charger or gauge
  overshoot can never display or report battery levels above full.

## 1.48 - 2026-07-19

- Removed ESP32 light sleep and all display-timeout radio, IR-rail and LCD
  controller power transitions to eliminate sleep and WebConfig crashes.
- Kept the user display timeout, backlight fade and instant motion/key wake;
  screen-off now leaves the processor and every peripheral fully running.

## 1.47 - 2026-07-19

- Streamed the SD-card WebConfig HTML cooperatively so loading WebConfig no
  longer starves touch, keypad, sleep timers or the watchdog.
- Let the WebConfig QR page use the saved display sleep timeout when the
  remote is already on home Wi-Fi, while keeping setup-AP sessions alive.

## 1.46 - 2026-07-19

- Stabilised the LIS3DH high-pass filter and required both wake interrupt
  lines to be idle before entering light sleep, preventing instant wake.
- Persisted LCD setting changes to runtime.json as well as Preferences so a
  restart cannot restore older WebConfig brightness or timeout values.
- Added activity delays that run only when a selected smart-power device
  was actually turned on by the current activity sequence.

## 1.45 - 2026-07-19

- Added LIS3DH INT1 and keypad GPIO wake sources for true ESP32-S3 light
  sleep, while retaining instant movement and physical-button wake.
- Put the ILI9341 into controller sleep and suspended Wi-Fi and BLE during
  normal display sleep, restoring them after the LCD is visibly awake.
- Cached current-page PNG icons in PSRAM and removed full-page opacity
  animation to improve Smooth Blue performance with several activities.
- Reduced redundant clock, battery and status-pill redraw and I2C work.

## 1.44 - 2026-07-19

- Streamed WebConfig runtime downloads from a PSRAM buffer instead of making
  a second large internal-heap String copy before each HTTP response.
- Added an explicit response length and bounded network writes so browsers
  reliably receive the complete device, activity and Screen Designer model.

## 1.43 - 2026-07-19

- Added firmware-side smart power memory for toggle-only and discrete-power
  devices so shared equipment is not toggled again when changing activities.
- Preserved remembered power state across WebConfig runtime reloads and made
  direct LCD, physical-key and WebConfig command tests update that state.
- Changed hardware All Off to transmit only for devices remembered as on,
  then clear their state so repeated All Off presses remain harmless.

## 1.42 - 2026-07-19

- Replaced the simulated Homebridge picker with authenticated local discovery
  through Homebridge Config UI X and real writable-characteristic commands.
- Added persistent NVS-backed Homebridge connection details, automatic token
  renewal and direct execution from LCD tiles, activities, macros, physical
  buttons and WebConfig command-test pills.
- Added a filtered discovery proxy so browsers do not need cross-origin
  access to Homebridge and passwords are never written to runtime.json.
- Added real parsed NEC payloads to Apple TV Learn Remote profiles so every
  generated navigation command can be taught to an Apple TV.

## 1.41 - 2026-07-19

- Added alias-aware smart physical-button defaults for every device type,
  including Studio IRDB, learned IR, Bluetooth and WebConfig devices.
- Mapped common navigation, transport, volume, channel, menu/info, record
  and colour commands only where the matching hardware key is unassigned.
- Preserved user overrides with a per-device initialization marker so a
  deliberately cleared or changed WebConfig binding is never recreated.
- Treated every legacy device page as already initialized, preserving old
  blank assignments while new Studio devices without a page still map once.

## 1.40 - 2026-07-19

- Automatically adds a persistent Chromecast / Google TV BLE HID device,
  complete command page and useful physical-button defaults after pairing.
- Preserved a known paired host across restarts and advertised for automatic
  BLE HID reconnection even when the ESP32 bond query is temporarily empty.
- Removed the completed Buttons keypad diagnostic from the LCD device picker
  and runtime page model.

## 1.39 - 2026-07-19

- Disabled the hardware power button's short-press All Off action when no
  activity or device is active, preventing duplicate power commands after
  All Off has already returned the remote to the Activities home page.
- Kept the seven-second hardware power hold available globally for reboot.

## 1.38 - 2026-07-19

- Added a simple LCD Backup / Restore menu that creates native full backups
  and lists compatible full backups by their creation date and time only.
- Preserved runtime configuration, file-backed devices, activities, macros,
  custom/default themes and custom icons in remote-created SD backups.
- Added direct restore support for both native remote backups and WebConfig
  full-backup JSON files, followed by an immediate runtime reload.
- Removed the Invert display row from the LCD Display settings page while
  retaining compatibility with already-saved display state and API data.

## 1.37 - 2026-07-19

- Added persistent LCD gamma, saturation, RGB565/RGB666 transfer and display
  inversion controls to the scrollable Display settings page.
- Applied gamma and saturation calibration to every LVGL display flush and
  added a real 18-bit ILI9341 panel-transfer path for RGB666 mode.
- Replaced unfiltered SD backup listings with full-backup summaries and a
  protected delete endpoint for WebConfig's SD Card backups manager.

## 1.36 - 2026-07-19

- Corrected all Rev 5 keypad bindings from the photographed 23-key raw
  diagnostic map, including the swapped D-pad Up and OK assignments.
- Limited the activity boundary option to the thin outer slider outline;
  activity icons no longer receive a coloured thumb box.

## 1.35 - 2026-07-19

- Replaced the placeholder BLE service with a bonded keyboard and consumer
  control HID remote compatible with Chromecast, Google TV and Android TV.
- Added real Bluetooth pairing, reconnect and forget controls to the LCD
  Settings menu and authenticated WebConfig API.
- Routed saved Bluetooth device commands through real HID key reports so
  LCD tiles, activities, hardware bindings and WebConfig tests all work.

## 1.34 - 2026-07-19

- Executed real command and delay steps when an activity slider completes.
- Made device pages temporary, removable with either horizontal exit swipe.
- Added a firmware-only Buttons diagnostic page for raw Rev 5 key mapping.
- Added a global seven-second hardware power hold to reboot the ESP32.
- Redrew sleeping LCDs immediately after a successful WebConfig sync.
- Added SD backup-file APIs and a non-destructive user factory reset.

## 1.33 - 2026-07-19

- Honoured global and per-item boundary settings on activity sliders,
  command buttons and macros, including the activity icon thumb.
- Removed the TV device chip and made the top-left page title open Devices.
- Improved long-page scrolling and added a short directional page animation.
- Applied the complete WebConfig icon and text sizing ranges on the LCD.

## 1.32 - 2026-07-18

- Added authenticated WebConfig command testing, reboot and SD-backed
  device removal, plus live runtime device/activity counts.
- Preserved learned-device provenance and file-backed device aliases in
  the synced runtime model.
- Flashed the LCD clock/battery pill red for every real command transmit,
  including each held-button IR repeat.

## 1.31 - 2026-07-18

- Fixed SD PNG white boxes and corrupted wallpaper strips by returning the
  LVGL image cache to one entry and invalidating wallpaper buffers safely.
- Enabled the Rev 5 S17/TCA8418 ROW5 power switch as a global All Off key
  that powers down the current activity's devices and closes the activity.
- Made every assigned hardware IR button repeat while physically held;
  LCD command tiles remain single-send.

## 1.30 - 2026-07-18

- Reworked LCD IR hold handling around LVGL long-press events and preserved
  repeat choices in the synced screen-designer model.
- Replaced the unlock page rebuild with an overlay that disappears
  immediately at the end of the slide without a white redraw.
- Applied synced theme split positions, glass colour/transparency and
  boundary visibility, and enabled SD-backed PNG activity/button icons.
- Separated theme assets into /themes/Default and /themes/Custom.

## 1.29 - 2026-07-18

- Synced designer spacer slots to the LCD, retained vertical page scrolling,
  fixed held IR repeat across LVGL scroll handoff and cached active themes
  for an immediate, flash-free slide unlock.
- Simplified About to firmware/WebConfig versions and read the WebConfig
  version directly from /www/index.html metadata.
- Added validated SD staging and explicit installation for firmware updates,
  while preserving progress-capable WebConfig replacement as index.html.

## 1.28 - 2026-07-18

- Moved the large runtime device, activity, tile and physical-binding tables
  into PSRAM, restoring the internal heap required by the ESP32 Wi-Fi driver
  and fixing the white-screen reboot loop introduced in 1.27.

## 1.27 - 2026-07-18

- Fixed real IR learning timing, added the Rev 5 TCA8418 physical-key
  scanner and shared held-repeat handling for LCD and hardware buttons.
- Preserved WebConfig designer pages and synced page themes, icons,
  boundary boxes, LVGL-matched font sizes and physical assignments.
- Served WebConfig on an existing Wi-Fi connection without replacing it
  with the setup AP, and added the connected SSID/IP beneath the QR code.
- Added the live battery percentage to the brightness control.

## 1.26 - 2026-07-18

- Kept the setup AP alive through WebConfig sync and deferred runtime reload
  until after the HTTP response, preventing 0.0.0.0 and lost-sync errors.
- Added real GPIO4 IR learning through the Rev 5 IRM-V838M3 receiver,
  powered by GPIO6, with nonblocking WebConfig capture endpoints.
- Raised imported device capacity to 50 commands and rendered every command
  on each vertically scrollable LCD device page.
- Changed QR-page sleep to ten minutes, added a lightweight captive splash,
  SD-backed default/custom icon APIs and live battery status support.

## 1.25 - 2026-07-18

- Loaded Studio-imported /devices/\*.ir files directly into the LCD runtime
  and merged file-backed device summaries into GET /api/config so WebConfig
  displays them without storing them in /config/runtime.json.

## 1.24 - 2026-07-18

- Changed Studio USB uploads to a 192-byte acknowledged flow-control
  protocol so 460800-baud IR-device transfers cannot overrun UART or SD.
- Redirected direct station-IP WebConfig visits to the authenticated token
  URL so Studio can return to fast IP-based Remote Config connections.

## 1.23 - 2026-07-18

- Raised the OpenRemote Studio runtime USB/UART protocol from 115200 to
  460800 baud to match the proven Arduino upload connection and reduce
  WebConfig and IR-device transfer time.

## 1.22 - 2026-07-18

- Added USB status and runtime-config read/write commands so WebConfig
  loaded by Studio can display live remote state and synchronise real
  settings, devices, activities and macros back to /config/runtime.json.

## 1.21 - 2026-07-18

- Replaced blocking Studio USB payload reads and SD-file streaming with
  incremental transfers so touch, display sleep, Wi-Fi and LVGL continue
  running while Studio sends a device or loads WebConfig.
- Added framed WebConfig download chunks and interrupted-transfer cleanup
  so debug output and disconnected USB clients cannot corrupt or wedge a
  transfer.

## 1.20 - 2026-07-18

- Added /devices/index.txt maintenance for Studio USB .ir imports so the
  remote reports saved IR device-file counts reliably even when SD directory
  iteration does not expose a newly written file immediately.

## 1.19 - 2026-07-18

- Listened for OpenRemote Studio USB commands on both native USB CDC and
  UART0 when USB CDC On Boot is enabled, so /dev/cu.usbserial bridge ports
  and /dev/cu.usbmodem native CDC ports both work.

## 1.18 - 2026-07-18

- Changed OpenRemote Studio USB imports to save selected IRDB devices as
  real .ir files in /devices on the SD card instead of editing
  /config/runtime.json.
- Added USB SD-file streaming so Studio can load /www/index.html from the
  remote over USB.

## 1.17 - 2026-07-18

- Normalised OpenRemote Studio USB-imported IRDB devices before saving them
  so WebConfig and the runtime both see the same device schema.
- Added the saved runtime device count to USB import replies for clearer
  Studio verification after sending a device.

## 1.16 - 2026-07-18

- Added USB serial device import for OpenRemote Studio. Studio can now send
  one selected IRDB device over USB CDC and the remote merges it into
  /config/runtime.json without using captive Wi-Fi for IRDB search.

## 1.15 - 2026-07-18

- Closed chunked /api/irdb/search responses with the required terminating
  chunk so WebConfig stops waiting at "Searching..." and renders results.

## 1.14 - 2026-07-18

- Added lightweight /api/irdb/search and /api/irdb/detail endpoints backed
  by an SD-card JSONL search index and per-device detail files so WebConfig
  sends only the search term and fetches full IR payloads only for the
  selected device.
- Kept the legacy /api/irdb file endpoint for backups and database updates.

## 1.13 - 2026-07-18

- Streamed /api/irdb in small yielded chunks with a Content-Length header
  so WebConfig can show download progress without starving the ESP32 loop.
- Refreshed the QR page setup AP client count once per second while visible.

## 1.12 - 2026-07-18

- Simplified setup Wi-Fi AP startup to the stock Arduino ESP32 open SoftAP
  path so iPhone/Mac clients can associate before captive portal handling.
- Temporarily pauses BLE advertising while the setup AP is visible to reduce
  2.4 GHz coexistence during phone provisioning.

## 1.11 - 2026-07-18

- Refreshed the Clock settings page immediately when Internet time is
  switched on or off so city/manual controls appear without leaving page.
- Renamed Raise to wake to Motion sensitivity and clamped it to 1-100%.
- Made setup AP startup more conservative with explicit open-network,
  DHCP and captive-portal configuration plus a fallback open AP start.

## 1.10 - 2026-07-18

- Made WebConfig setup use exclusive AP-only radio mode on fixed channel 1
  so phones can reliably join the open network and trigger captive portal.
- Made Wi-Fi discovery use an exclusive STA-only synchronous scan with
  station reconnect paused, then restore the saved connection on exit.
- Recalibrated the Rev 5 MOSFET backlight curve with a lower visible floor
  and much wider adjustment through the middle and upper slider range.

## 1.09 - 2026-07-18

- Made the OpenRemote setup access point password-free and active only
  while the WebConfig QR page is open.
- Disabled display sleep on the QR page and restarted the user's saved
  sleep countdown when leaving it.
- Recalibrated LCD brightness so zero remains visibly lit and the useful
  adjustment range is spread across the full slider without PWM whine.
- Isolated Wi-Fi scanning from setup-AP mode and added radio settling,
  timeout and automatic retry handling for real network discovery.

## 1.08 - 2026-07-18

- Restored the Rev 5 LCD backlight to active-low drive after hardware
  testing showed v1.07 left the panel dark.
- Kept explicit LEDC channels but relaxed PWM to 25 kHz / 10-bit for
  better ESP32-S3 timer margin while staying above audible range.
- Made the backlight fallback fail visibly on instead of dark if PWM attach
  fails.

## 1.07 - 2026-07-18

- Tried active-high LCD backlight PWM after the first brightness report;
  hardware testing showed this was wrong and v1.08 reverts it.
- Re-linked the blue button LEDs to LCD wake/sleep state.
- Updated Clock settings so Internet time is Wi-Fi gated and manual wheels
  are shown only when Internet time is off.
- Added an Internet-time city entry page placeholder gated behind Wi-Fi.
- Added SD card card-detect diagnostics on the settings screen and Serial.

## 1.06 - 2026-07-18

- Replaced the LVGL stock Wi-Fi password keyboard with a compact
  full-alphabet keypad that fits above the lower bezel on the real LCD.
- Added captive-portal routes for iPhone setup-network joins and clearer
  WebConfig QR instructions.
- Added a Clock settings page with status-bar switch, Internet time mode
  and manual date/time rollers.
- Added IRDB build date and device-count metadata to About and /api/status.
- Added lower-speed SD mount retries for cards formatted on macOS.

## 1.05 - 2026-07-18

- Raised the LCD and button backlight PWM frequency from 5 kHz to 30 kHz
  to eliminate audible switching noise at brightness levels below 100%.

## 1.04 - 2026-07-18

- Reset retained page scrolling before each view change so the Wi-Fi
  password keyboard cannot inherit the network list's scroll offset.
- Moved the password keyboard upward and added a bottom touch margin so
  every letter row remains visible and reachable on the physical LCD.

## 1.03 - 2026-07-18

- Added real IR transmission for SD-synchronised Flipper raw and supported
  parsed commands using the Rev 5 active-low IR output.
- Added native /irdb/OpenRemote.irdb download and upload APIs so WebConfig
  can search the real OpenRemote Studio database stored on the SD card.
- Bound device and activity tiles to command IDs instead of visual-only
  labels.

## 1.02 - 2026-07-17

- Added persistent hardware-backed Settings, Display, About and lock screens.
- Added real Wi-Fi scanning/connection, on-screen password keyboard, setup AP,
  captive WebConfig server and a scannable LCD QR code.
- Added real ESP32-S3 BLE advertising controlled by the Bluetooth switch.
- Added SD-served WebConfig, configuration sync, firmware OTA and WebConfig
  upload endpoints.
- Replaced the fixed one-minute sleep and wake threshold with saved controls.
- Added a Clock switch which resizes the status pill around the battery only.

## 1.01 - 2026-07-17

- Added Rev 5 microSD mounting and automatic OpenRemote folder bootstrap.

## 1.00 - Initial LVGL cinematic runtime prototype.
