#include "web/factory_reset.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "bluetooth/bluetooth_records.h"
#include "display/backlight.h"
#include "power/restart_request.h"
#include "settings/settings_cache.h"
#include "settings/settings_scheduler.h"
#include "settings/user_settings.h"
#include "storage/sd_card.h"
#include "storage/sd_tree.h"
#include "web/web_request.h"
#include "web/web_server.h"

// Shared by the HTTP handler and the USB ORUSB FACTORYRESET command, so a
// recovery reset performed over USB erases exactly what WebConfig's own
// Restore Factory Settings does - no second, subtly different implementation.
bool performFactoryReset() {
  const char *userFolders[] = {
    "/config", "/devices", "/activities", "/macros",
    "/icons/Custom", "/themes/Custom", "/widgets/Wallpapers", "/logs", "/tmp"
  };
  // Nothing in memory may be written back before the restart.
  settingsSaveBlocked = true;
  for (const char *folder : userFolders) deleteSdTree(folder);
  writeBluetoothRecords(JsonObjectConst());
  bool ok = true;
  for (uint8_t i = 0; i < SD_FOLDER_COUNT; i++) ok = createSdFolderIfMissing(sdFolders[i]) && ok;

  // Hardware/diagnostic preferences (LCD/touch driver choice, Debug menu
  // toggles, Menu Style) are meant to survive a Factory Reset.
  // preferences.clear() has no selective mode, so read them out first and
  // restore them after; everything else (Wi-Fi credentials, Homebridge, clock
  // settings, etc.) is cleared.
  preferences.begin(PREFERENCES_NAMESPACE, false);
  uint8_t savedDisplayDriverChoice = preferences.getUChar("dispDrv", 1);
  uint8_t savedDisplayModuleChoice = preferences.getUChar("dispMod", 0);
  uint32_t savedLcdFreqHz = preferences.getULong("lcdFreqHz", 20000000UL);
  uint8_t savedLcdBufferMode = preferences.getUChar("lcdBufMode", 1);
  uint8_t savedLcdDriveStrength = preferences.getUChar("lcdDriveStr", 2);
  uint32_t savedBacklightPwmHz = preferences.getULong("blPwmHz", BACKLIGHT_PWM_HZ);
  uint8_t savedMenuStyle = preferences.getUChar("menuStyle", 0);
  uint8_t savedSwipeStyle = preferences.getUChar("swipeStyle", PAGE_SWIPE_GLIDE);
  uint16_t savedSwipeMs = preferences.getUShort("swipeMs", PAGE_SWIPE_MS_DEFAULT);
  bool savedDbgSplit = preferences.getBool("dbgSplit", false);
  bool savedBleSleep = preferences.getBool("bleSleep", false);
  bool savedDbgTouch = preferences.getBool("dbgTouch", false);
  bool savedDbgCpu = preferences.getBool("dbgCpu", false);
  bool savedDbgAccel = preferences.getBool("dbgAccel", false);
  bool savedDbgFps = preferences.getBool("dbgFps", false);
  bool savedPrefMig1 = preferences.getBool("prefMig1", false);
  preferences.clear();
  preferences.putUChar("dispDrv", savedDisplayDriverChoice);
  preferences.putUChar("dispMod", savedDisplayModuleChoice);
  preferences.putULong("lcdFreqHz", savedLcdFreqHz);
  preferences.putUChar("lcdBufMode", savedLcdBufferMode);
  preferences.putUChar("lcdDriveStr", savedLcdDriveStrength);
  preferences.putULong("blPwmHz", savedBacklightPwmHz);
  preferences.putUChar("menuStyle", savedMenuStyle);
  preferences.putUChar("swipeStyle", savedSwipeStyle);
  preferences.putUShort("swipeMs", savedSwipeMs);
  preferences.putBool("dbgSplit", savedDbgSplit);
  preferences.putBool("bleSleep", savedBleSleep);
  preferences.putBool("dbgTouch", savedDbgTouch);
  preferences.putBool("dbgCpu", savedDbgCpu);
  preferences.putBool("dbgAccel", savedDbgAccel);
  preferences.putBool("dbgFps", savedDbgFps);
  preferences.putBool("prefMig1", savedPrefMig1);
  preferences.end();
  if (!ok) settingsSaveBlocked = false;
  return ok;
}

void handleFactoryReset() {
  if (!requestAuthorized()) {
    sendJson(403, "{\"ok\":false,\"error\":\"Not authorized\"}");
    return;
  }
  JsonDocument request;
  deserializeJson(request, webServer.arg("plain"));
  if (String((const char *)(request["confirmation"] | "")) != "RESET") {
    sendJson(400, "{\"ok\":false,\"error\":\"Confirmation required\"}");
    return;
  }
  if (!performFactoryReset()) {
    sendJson(500, "{\"ok\":false,\"error\":\"Factory reset could not rebuild user folders\"}");
    return;
  }
  sendJson(200, "{\"ok\":true,\"restarting\":true,\"sdFormatted\":false}");
  // A plain ESP.restart() (restartPending) leaves touch dead until a real
  // physical reset - the exact same reason displayDriverDropdownEvent() and
  // the other Display Driver row handlers already request hardRestartPending
  // (esp_rom_software_reset_system()) instead for any change that needs a
  // genuine peripheral reinit, not just an app-level restart. Factory Reset
  // rewrites Preferences and rebuilds SD folders the running firmware has
  // already cached in memory, so it needs the same guarantee.
  hardRestartPending = true;
}
