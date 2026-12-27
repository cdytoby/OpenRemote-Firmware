#pragma once

// One source of truth. OPENREMOTE_FIRMWARE_MARKER used to carry its own
// hard-coded copy of the version and was last updated at 2.57, so every
// build since then reported itself to OpenRemote Studio as 2.57 - Studio
// reads this marker out of the .bin, which is why a freshly built
// OpenRemote_2.77.bin still displayed "Firmware 2.57". Deriving both from one
// macro makes that drift impossible.
// PlatformIO sets it from version.ini.
#ifndef OPENREMOTE_VERSION_STRING
#error "OPENREMOTE_VERSION_STRING is not set. Build with PlatformIO, which reads it from version.ini."
#endif
static constexpr char OPENREMOTE_VERSION_TEXT[] = OPENREMOTE_VERSION_STRING;
static constexpr char OPENREMOTE_FIRMWARE_MARKER[] =
  "OPENREMOTE_FIRMWARE_VERSION=" OPENREMOTE_VERSION_STRING;
