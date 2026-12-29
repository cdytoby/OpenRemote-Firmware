#include "model/page_loader.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "input/physical_buttons.h"
#include "model/activity_lookup.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "model/physical_binding.h"
#include "model/runtime_storage.h"
#include "model/runtime_theme.h"
#include "ui/activities_page.h"
#include "util/display_text.h"
#include "weather/weather_service.h"
#include "widgets/widget_settings.h"

void loadActivitiesPage(JsonArrayConst configuredPages) {
  for (JsonObjectConst page : configuredPages) {
    if (strcmp(page["pageType"] | "", "activities") == 0) {
      strlcpy(activitiesThemePath, page["themePath"] | "", sizeof(activitiesThemePath));
      uint8_t activitiesSlotCursor = 0;
      for (JsonObjectConst item : page["items"].as<JsonArrayConst>()) {
        if (strcmp(item["type"] | "", "widget") == 0) {
          uint8_t widgetSlot = alignSlotToRow(
            constrain((int)(item["slot"] | activitiesSlotCursor), 0, 254));
          uint8_t widgetKind = WIDGET_MEDIA;
          uint8_t widgetCustom = WIDGET_NO_CUSTOM;
          bool widgetSlim = false;
          parseWidgetItem(item, widgetKind, widgetCustom, widgetSlim);
          activitiesSlotCursor = (uint8_t)constrain((int)widgetSlot + (widgetSlim ? 3 : 6), 0, 254);
          if (activitiesWidgetCount >= MAX_ACTIVITIES_WIDGETS) continue;
          if (widgetKind == WIDGET_CUSTOM && widgetCustom == WIDGET_NO_CUSTOM) continue;
          ActivitiesWidget &placement = activitiesWidgets[activitiesWidgetCount++];
          placement.kind = widgetKind;
          placement.custom = widgetCustom;
          placement.slim = widgetSlim;
          placement.autoHide = item["autoHide"] | false;
          placement.row = (uint8_t)(widgetSlot / 3);
          if (widgetShowsElement(widgetKind, widgetCustom, WIDGET_WEATHER)) weatherWidgetPlaced = true;
          continue;
        }
        if (strcmp(item["type"] | "", "activity") == 0 && activitiesSlotCursor < 252) {
          activitiesSlotCursor += 3;
        }
        if (strcmp(item["type"] | "", "activity") != 0) continue;
        const char *activityId = item["refId"] | "";
        if (!activityId[0]) continue;
        for (uint8_t i = 0; i < ACTIVITY_COUNT; i++) {
          if (strcmp(activities[i].id, activityId) != 0) continue;
          const char *boxMode = item["boxMode"] | "global";
          activities[i].boxMode = strcmp(boxMode, "on") == 0 ? 1 :
            (strcmp(boxMode, "off") == 0 ? 2 : 0);
          break;
        }
      }
      break;
    }
  }
}

static const char LEAVE_COMMAND_ID[] = "leave:activity";

static bool leavesActivity(JsonObjectConst item) {
  return strcmp(item["action"] | "", "allOff") == 0;
}

static void loadPowerTracking(Device *device, JsonObjectConst page) {
  JsonObjectConst powerTracking = page["powerTracking"].as<JsonObjectConst>();
  if (!powerTracking.isNull()) {
    device->powerTrackingConfigured = true;
    device->powerTrackingEnabled = powerTracking["enabled"] | false;
  }
  if (device->powerTrackingEnabled) {
    DeviceCommand *powerOn = findRuntimeCommand(device, powerTracking["onCommandId"] | "");
    DeviceCommand *powerOff = findRuntimeCommand(device, powerTracking["offCommandId"] | "");
    if (powerOn) device->powerOnCommandIndex = (int16_t)(powerOn - device->commands);
    if (powerOff) device->powerOffCommandIndex = (int16_t)(powerOff - device->commands);
    device->powerTrackingEnabled = powerOn || powerOff;
  }
}

static void addExtraCommand(Device *device, const char *id, const char *label,
                            DeviceCommand::Kind kind) {
  if (findRuntimeCommand(device, id)) return;
  DeviceCommand &command = device->commands[device->commandCount++];
  strlcpy(command.id, id, sizeof(command.id));
  strlcpy(command.label, label, sizeof(command.label));
  command.kind = kind;
  command.slot = DEVICE_COMMAND_NOT_ON_PAGE;
  command.showText = true;
}

// Runs before anything that can refer to a command is loaded. WebConfig uses
// the same ids.
void loadExtraDeviceCommands(JsonArrayConst configuredPages) {
  for (JsonObjectConst page : configuredPages) {
    Device *device = findRuntimeDevice(page["deviceId"] | "");
    if (!device) continue;
    loadPowerTracking(device, page);
    if (device->powerTrackingEnabled) {
      if (device->powerOnCommandIndex >= 0) {
        addExtraCommand(device, "power:on", "Power On", DeviceCommand::POWER_ON);
      }
      if (device->powerOffCommandIndex >= 0) {
        addExtraCommand(device, "power:off", "Power Off", DeviceCommand::POWER_OFF);
      }
    }
    for (JsonObjectConst item : page["items"].as<JsonArrayConst>()) {
      if (!leavesActivity(item)) continue;
      addExtraCommand(device, LEAVE_COMMAND_ID, "Leave activity", DeviceCommand::LEAVE_ACTIVITY);
      break;
    }
  }
}

static void loadDevicePageItems(Device *device, JsonObjectConst page) {
  /*
    A designed page shows exactly what is on it. Commands start at their
    list position, and only the ones the layout places were moved - so a
    button deleted in the screen designer kept its old slot and was still
    drawn, under whatever was placed there (6.12; reported on 5.96).
    WebConfig's own rule (makeDevicePage) is that an empty layout means
    "every command", so only a non-empty one hides the rest.
  */
  JsonArrayConst pageItems = page["items"].as<JsonArrayConst>();
  if (pageItems.size()) {
    for (uint8_t i = 0; i < device->commandCount; i++) {
      device->commands[i].slot = DEVICE_COMMAND_NOT_ON_PAGE;
    }
  }
  uint8_t slotCursor = 0;
  for (JsonObjectConst item : pageItems) {
    if (strcmp(item["type"] | "", "spacer") == 0) {
      if (slotCursor < 254) slotCursor++;
      continue;
    }
    /*
      A device page keeps its layout in the DeviceCommand records themselves
      rather than in a Tile array, so a widget on one has no command to hang
      off and needs its own small list.
    */
    if (strcmp(item["type"] | "", "widget") == 0) {
      uint8_t widgetSlot = alignSlotToRow(constrain((int)(item["slot"] | slotCursor), 0, 254));
      uint8_t widgetKind = WIDGET_MEDIA;
      uint8_t widgetCustom = WIDGET_NO_CUSTOM;
      bool widgetSlim = false;
      parseWidgetItem(item, widgetKind, widgetCustom, widgetSlim);
      slotCursor = (uint8_t)constrain((int)widgetSlot + (widgetSlim ? 3 : 6), 0, 254);
      if (device->widgetCount >= MAX_DEVICE_WIDGETS) continue;
      if (widgetKind == WIDGET_CUSTOM && widgetCustom == WIDGET_NO_CUSTOM) continue;
      DeviceWidget &placement = device->widgets[device->widgetCount++];
      placement.kind = widgetKind;
      placement.custom = widgetCustom;
      placement.slim = widgetSlim;
      placement.autoHide = item["autoHide"] | false;
      placement.slot = widgetSlot;
      if (widgetShowsElement(widgetKind, widgetCustom, WIDGET_WEATHER)) weatherWidgetPlaced = true;
      continue;
    }
    DeviceCommand *command = findRuntimeCommand(device, leavesActivity(item)
      ? LEAVE_COMMAND_ID : (item["commandId"] | ""));
    uint8_t itemSlot = constrain((int)(item["slot"] | slotCursor), 0, 254);
    if (slotCursor < 254) slotCursor++;
    if (!command) continue;
    command->slot = itemSlot;
    const char *iconSource = item["iconSrc"] | "";
    if (command->iconPath) free(command->iconPath);
    command->iconPath = duplicateRuntimeString(iconSource[0] == '/'
      ? String("S:") + iconSource : String(iconSource));
    command->showText = item["showText"] | true;
    const char *boxMode = item["boxMode"] | "global";
    command->boxMode = strcmp(boxMode, "on") == 0 ? 1 : (strcmp(boxMode, "off") == 0 ? 2 : 0);
    if (item.containsKey("repeat")) command->repeatDefault = item["repeat"];
  }
}

static void loadDeviceBindings(Device *device, JsonObjectConst page) {
  JsonObjectConst bindings = page["physicalBindings"].as<JsonObjectConst>();
  for (JsonPairConst pair : bindings) {
    int8_t buttonIndex = physicalButtonIndex(pair.key().c_str());
    if (buttonIndex < 0) continue;
    JsonObjectConst binding = pair.value().as<JsonObjectConst>();
    if (strcmp(binding["type"] | "", "allOff") == 0) {
      device->physicalBindings[buttonIndex].leavesActivity = true;
      continue;
    }
    if (strcmp(binding["type"] | "", "macro") == 0) {
      int8_t macroIndex = findRuntimeMacroIndex(binding["macroId"] | "");
      if (macroIndex >= 0) device->physicalBindings[buttonIndex].macroIndex = (uint8_t)macroIndex;
      continue;
    }
    if (strcmp(binding["type"] | "", "command") != 0) continue;
    Device *bindingDevice = findRuntimeDevice(binding["deviceId"] | "");
    DeviceCommand *command = findRuntimeCommand(bindingDevice, binding["commandId"] | "");
    if (!bindingDevice || !command) continue;
    PhysicalBinding &runtimeBinding = device->physicalBindings[buttonIndex];
    runtimeBinding.deviceIndex = (uint8_t)(bindingDevice - devices);
    runtimeBinding.commandIndex = (uint8_t)(command - bindingDevice->commands);
    runtimeBinding.repeat = binding["repeat"] | command->repeatDefault;
  }
}

void loadDevicePages(JsonArrayConst configuredPages, bool *smartBindingsApplied) {
  for (JsonObjectConst page : configuredPages) {
    Device *device = findRuntimeDevice(page["deviceId"] | "");
    if (!device) continue;
    uint8_t deviceIndex = (uint8_t)(device - devices);
    smartBindingsApplied[deviceIndex] =
      !page.containsKey("smartBindingsApplied") || (page["smartBindingsApplied"] | false);
    const char *displayName = page["name"] | "";
    // Folded, not copied raw: this runs after the devices[] loop and overrides
    // the name it already folded, so a raw copy here puts non-ASCII back into
    // the field the LCD draws from. That is exactly what it did - Homebridge
    // names hold U+00A0 and showed as boxes on every boot until this line
    // folded too.
    if (displayName[0]) copyDisplayTextAscii(displayName, device->name, sizeof(device->name));
    strlcpy(device->themePath, page["themePath"] | "", sizeof(device->themePath));
    loadDevicePageItems(device, page);
    loadDeviceBindings(device, page);
  }
}
