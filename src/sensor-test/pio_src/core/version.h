#pragma once

#ifndef SENSOR_TEST_VERSION
#error "SENSOR_TEST_VERSION is not set. Build with PlatformIO, which reads it from version.ini."
#endif

// Printed at startup. The build scripts look for this text in the finished image.
static const char SENSOR_TEST_VERSION_MARKER[] =
  "OPENREMOTE_SENSOR_TEST_VERSION=" SENSOR_TEST_VERSION;
