#include "model/activity_loader.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "input/physical_buttons.h"
#include "model/activity.h"
#include "model/activity_lookup.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "model/physical_binding.h"
#include "model/runtime_storage.h"
#include "model/runtime_theme.h"
#include "model/sequence_loader.h"
#include "model/tile.h"
#include "util/display_text.h"
#include "weather/weather_service.h"
#include "widgets/widget_settings.h"

static void loadActivityTile(Activity &activity, Tile &tile, JsonObjectConst item, uint8_t &slotCursor) {
  const char *itemType = item["type"] | "button";
  tile.kind = strcmp(itemType, "macro") == 0 ? Tile::MACRO :
    (strcmp(itemType, "widget") == 0 ? Tile::WIDGET :
     (strcmp(itemType, "device") == 0 ? Tile::DEVICE :
      (strcmp(item["action"] | "", "allOff") == 0 ? Tile::LEAVE : Tile::COMMAND)));
  tile.widgetKind = WIDGET_MEDIA;
  tile.widgetCustom = WIDGET_NO_CUSTOM;
  tile.widgetSlim = false;
  tile.widgetAutoHide = false;
  if (tile.kind == Tile::WIDGET) {
    parseWidgetItem(item, tile.widgetKind, tile.widgetCustom, tile.widgetSlim);
    tile.widgetAutoHide = item["autoHide"] | false;
  }
  tile.slot = constrain((int)(item["slot"] | slotCursor), 0, 254);
  if (tile.kind == Tile::WIDGET) tile.slot = alignSlotToRow(tile.slot);
  int nextSlot = (int)tile.slot +
    (tile.kind == Tile::WIDGET ? (tile.widgetSlim ? 3 : 6) : 1);
  slotCursor = (uint8_t)constrain(max((int)slotCursor, nextSlot), 0, 254);
  const char *label = item["name"] | "";
  if (!label[0]) label = item["label"] |
    (tile.kind == Tile::MACRO ? "Macro" :
     (tile.kind == Tile::WIDGET ? "Widget" :
      (tile.kind == Tile::DEVICE ? "Device" :
       (tile.kind == Tile::LEAVE ? "Leave activity" : "Button"))));
  copyDisplayTextAscii(label, tile.label, sizeof(tile.label));
  if (tile.kind == Tile::WIDGET) {
    if (widgetShowsElement(tile.widgetKind, tile.widgetCustom, WIDGET_WEATHER)) {
      weatherWidgetPlaced = true;
    }
    // Nothing else on a widget is configurable - it draws its own face.
    tile.iconPath = nullptr;
    tile.showText = false;
    tile.boxMode = 0;
    tile.repeat = false;
    tile.deviceIndex = 0xFF;
    tile.commandIndex = 0xFF;
    return;
  }
  if (tile.kind == Tile::MACRO) {
    strlcpy(tile.targetMacroId, item["refId"] | "",
            sizeof(tile.targetMacroId));
  }
  const char *iconSource = item["iconSrc"] | "";
  tile.iconPath = duplicateRuntimeString(iconSource[0] == '/'
    ? String("S:") + iconSource : String(iconSource));
  tile.showText = item["showText"] | true;
  const char *boxMode = item["boxMode"] | "global";
  tile.boxMode = strcmp(boxMode, "on") == 0 ? 1 : (strcmp(boxMode, "off") == 0 ? 2 : 0);
  tile.repeat = item["repeat"] | false;
  if (tile.kind == Tile::MACRO || tile.kind == Tile::LEAVE) {
    tile.deviceIndex = 0xFF;
    tile.commandIndex = 0xFF;
    return;
  }
  Device *device = findRuntimeDevice(item["deviceId"] | "");
  if (tile.kind == Tile::DEVICE) {
    tile.deviceIndex = device ? (uint8_t)(device - devices) : 0xFF;
    tile.commandIndex = 0xFF;
    if (device) activity.deviceMask |= (1UL << tile.deviceIndex);
    return;
  }
  DeviceCommand *command = findRuntimeCommand(device, item["commandId"] | "");
  if (device && command) {
    tile.deviceIndex = (uint8_t)(device - devices);
    tile.commandIndex = (uint8_t)(command - device->commands);
    activity.deviceMask |= (1UL << tile.deviceIndex);
    if (!item.containsKey("repeat")) tile.repeat = command->repeatDefault;
  } else {
    tile.deviceIndex = 0xFF;
    tile.commandIndex = 0xFF;
  }
}

static void loadActivityTiles(Activity &activity, uint8_t activityIndex, JsonObjectConst source) {
  JsonArrayConst items = source["pageItems"].as<JsonArrayConst>();
  if (items.isNull()) items = source["items"].as<JsonArrayConst>();
  uint8_t slotCursor = 0;
  for (JsonObjectConst item : items) {
    if (strcmp(item["type"] | "", "spacer") == 0) {
      if (slotCursor < 254) slotCursor++;
      continue;
    }
    // Older configurations can have links to other activities.
    if (strcmp(item["type"] | "", "activity") == 0) continue;
    if (activityTileCounts[activityIndex] >= MAX_ACTIVITY_TILES) break;
    Tile &tile = activityTiles[activityIndex][activityTileCounts[activityIndex]++];
    loadActivityTile(activity, tile, item, slotCursor);
  }
}

static void loadActivityBindings(Activity &activity, JsonObjectConst source) {
  JsonObjectConst bindings = source["physicalBindings"].as<JsonObjectConst>();
  for (JsonPairConst pair : bindings) {
    int8_t buttonIndex = physicalButtonIndex(pair.key().c_str());
    if (buttonIndex < 0) continue;
    JsonObjectConst binding = pair.value().as<JsonObjectConst>();
    if (strcmp(binding["type"] | "", "allOff") == 0) {
      activity.physicalBindings[buttonIndex].leavesActivity = true;
      continue;
    }
    if (strcmp(binding["type"] | "", "macro") == 0) {
      int8_t macroIndex = findRuntimeMacroIndex(binding["macroId"] | "");
      if (macroIndex >= 0) activity.physicalBindings[buttonIndex].macroIndex = (uint8_t)macroIndex;
      continue;
    }
    if (strcmp(binding["type"] | "", "command") != 0) continue;
    Device *device = findRuntimeDevice(binding["deviceId"] | "");
    DeviceCommand *command = findRuntimeCommand(device, binding["commandId"] | "");
    if (!device || !command) continue;
    PhysicalBinding &runtimeBinding = activity.physicalBindings[buttonIndex];
    runtimeBinding.deviceIndex = (uint8_t)(device - devices);
    runtimeBinding.commandIndex = (uint8_t)(command - device->commands);
    runtimeBinding.repeat = binding["repeat"] | command->repeatDefault;
    activity.deviceMask |= (1UL << runtimeBinding.deviceIndex);
  }
}

void loadActivities(JsonDocument &doc) {
  uint16_t accents[] = {0xFD20, 0x07FF, 0x07E0, 0xF81F, 0xAFE5, 0xFFE0};
  for (JsonObjectConst source : doc["activities"].as<JsonArrayConst>()) {
    if (ACTIVITY_COUNT >= MAX_RUNTIME_ACTIVITIES) break;
    uint8_t activityIndex = ACTIVITY_COUNT++;
    Activity &activity = activities[activityIndex];
    strlcpy(activity.id, source["id"] | "", sizeof(activity.id));
    copyDisplayTextAscii(source["name"] | "Unnamed activity", activity.name, sizeof(activity.name));
    const char *activityIconSource = source["iconSrc"] | "";
    activity.iconPath = duplicateRuntimeString(activityIconSource[0] == '/'
      ? String("S:") + activityIconSource : String(activityIconSource));
    strlcpy(activity.themePath, source["pageThemePath"] | "", sizeof(activity.themePath));
    activity.accent = accents[activityIndex % (sizeof(accents) / sizeof(accents[0]))];
    const char *activityBoxMode = source["boxMode"] | "global";
    activity.boxMode = strcmp(activityBoxMode, "on") == 0 ? 1 :
      (strcmp(activityBoxMode, "off") == 0 ? 2 : 0);
    activity.autoStart = source["autoStart"] | false;
    loadActivityTiles(activity, activityIndex, source);
    loadActivityBindings(activity, source);
    for (JsonObjectConst step : source["steps"].as<JsonArrayConst>()) {
      appendRuntimeSequenceStep(activity.steps, activity.stepCount,
                                &activity.deviceMask, step, doc);
      if (activity.stepCount >= MAX_ACTIVITY_STEPS) break;
    }
    // Not in deviceMask: these devices are not necessarily part of the activity.
    for (JsonObjectConst step : source["leaveSteps"].as<JsonArrayConst>()) {
      appendRuntimeSequenceStep(activity.leaveSteps, activity.leaveStepCount, nullptr, step, doc);
    }
  }
}
