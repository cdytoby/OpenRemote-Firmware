#include "model/runtime_loader.h"

#include <Arduino.h>
#include <ArduinoJson.h>

#include "bluetooth/bluetooth_demand.h"
#include "bluetooth/chromecast.h"
#include "control/activity_sequence.h"
#include "display/lcd_panel.h"
#include "infrared/ir_device_files.h"
#include "infrared/ir_signal_parser.h"
#include "input/physical_buttons.h"
#include "input/smart_bindings.h"
#include "model/activity.h"
#include "model/activity_lookup.h"
#include "model/device.h"
#include "model/device_lookup.h"
#include "model/macro.h"
#include "model/physical_binding.h"
#include "model/runtime_pages.h"
#include "model/runtime_storage.h"
#include "model/runtime_theme.h"
#include "model/tile.h"
#include "settings/settings_json.h"
#include "settings/user_settings.h"
#include "ui/activities_page.h"
#include "ui/navigation.h"
#include "ui/page_strip.h"
#include "ui/pages.h"
#include "util/display_text.h"
#include "weather/weather_service.h"
#include "widgets/widget_settings.h"

static void appendRuntimeSequenceStep(ActivityStep *steps, uint8_t &stepCount,
                                      uint32_t *deviceMask, JsonObjectConst step,
                                      JsonDocument &doc, uint8_t depth = 0) {
  if (stepCount >= MAX_ACTIVITY_STEPS || depth > 3) return;
  const char *type = step["type"] | "";
  if (strcmp(type, "command") == 0) {
    Device *device = findRuntimeDevice(step["deviceId"] | "");
    DeviceCommand *command = findRuntimeCommand(device, step["commandId"] | "");
    if (!device || !command) return;
    ActivityStep &runtimeStep = steps[stepCount++];
    runtimeStep.kind = ActivityStep::COMMAND;
    runtimeStep.deviceIndex = (uint8_t)(device - devices);
    runtimeStep.commandIndex = (uint8_t)(command - device->commands);
    runtimeStep.delayMs = 0;
    runtimeStep.delayWhenDevicePoweredOn = false;
    if (deviceMask) {
      *deviceMask |= (1UL << runtimeStep.deviceIndex);
    }
    return;
  }
  if (strcmp(type, "delay") == 0) {
    ActivityStep &runtimeStep = steps[stepCount++];
    runtimeStep.kind = ActivityStep::DELAY;
    const char *condition = step["condition"] | "always";
    Device *conditionDevice = strcmp(condition, "device-powered-on") == 0
      ? findRuntimeDevice(step["conditionDeviceId"] | "") : nullptr;
    runtimeStep.deviceIndex = conditionDevice
      ? (uint8_t)(conditionDevice - devices) : 0xFF;
    runtimeStep.commandIndex = 0xFF;
    runtimeStep.delayMs = constrain((int)(step["ms"] | 250), 0, 120000);
    runtimeStep.delayWhenDevicePoweredOn = conditionDevice != nullptr;
    return;
  }
  if (strcmp(type, "macro") != 0) return;

  const char *macroId = step["macroId"] | "";
  for (JsonObjectConst macro : doc["macros"].as<JsonArrayConst>()) {
    if (strcmp(macro["id"] | "", macroId) != 0) continue;
    for (JsonObjectConst macroStep : macro["steps"].as<JsonArrayConst>()) {
      appendRuntimeSequenceStep(steps, stepCount, deviceMask, macroStep, doc,
                                depth + 1);
      if (stepCount >= MAX_ACTIVITY_STEPS) break;
    }
    break;
  }
}

void loadRuntimeModel(JsonDocument &doc, JsonVariantConst settings) {
  activitySequenceActive = false;
  activitySequenceMacro = -1;
  // Runtime indexes point into arrays that are about to be rebuilt. Returning
  // transient activity/device pages to the Activities page prevents stale
  // indexes from being rendered after a WebConfig sync removes or reorders data.
  activeActivity = -1;
  activeDevice = -1;
  activeDeviceButton = -1;
  pendingDeviceOpen = -1;
  deviceReturnPage = 1;
  if (currentPage > 1) currentPage = 1;
  bool smartBindingsApplied[MAX_RUNTIME_DEVICES] = {};
  clearRuntimeCommands();
  DEVICE_COUNT = 0;
  devicesNotLoaded = 0;
  weatherWidgetPlaced = false;
  activitiesWidgetCount = 0;
  // Before the pages, which name custom widgets by id.
  applyCustomWidgetsJson(doc["customWidgets"].as<JsonArrayConst>(),
                         doc["widgetWallpapers"].as<JsonArrayConst>());
  ACTIVITY_COUNT = 0;
  MACRO_COUNT = 0;
  memset(devices, 0, sizeof(Device) * MAX_RUNTIME_DEVICES);
  memset(activities, 0, sizeof(Activity) * MAX_RUNTIME_ACTIVITIES);
  memset(macros, 0, sizeof(Macro) * MAX_RUNTIME_MACROS);
  memset(activityTiles, 0, sizeof(Tile) * MAX_RUNTIME_ACTIVITIES * MAX_ACTIVITY_TILES);
  memset(activityTileCounts, 0, MAX_RUNTIME_ACTIVITIES);
  memset(runtimeThemes, 0, sizeof(runtimeThemes));
  runtimeThemeCount = 0;
  activeRuntimeThemeStyle = nullptr;
  activitiesThemePath[0] = '\0';
  for (uint8_t deviceIndex = 0; deviceIndex < MAX_RUNTIME_DEVICES; deviceIndex++) {
    devices[deviceIndex].powerOnCommandIndex = -1;
    devices[deviceIndex].powerOffCommandIndex = -1;
    devices[deviceIndex].powerTrackingConfigured = false;
    devices[deviceIndex].powerTrackingEnabled = false;
    for (uint8_t buttonIndex = 0; buttonIndex < PHYSICAL_BUTTON_COUNT; buttonIndex++) {
      devices[deviceIndex].physicalBindings[buttonIndex].deviceIndex = 0xFF;
      devices[deviceIndex].physicalBindings[buttonIndex].commandIndex = 0xFF;
      devices[deviceIndex].physicalBindings[buttonIndex].macroIndex = 0xFF;
      devices[deviceIndex].physicalBindings[buttonIndex].allOff = false;
    }
  }
  for (uint8_t activityIndex = 0; activityIndex < MAX_RUNTIME_ACTIVITIES; activityIndex++) {
    for (uint8_t buttonIndex = 0; buttonIndex < PHYSICAL_BUTTON_COUNT; buttonIndex++) {
      activities[activityIndex].physicalBindings[buttonIndex].deviceIndex = 0xFF;
      activities[activityIndex].physicalBindings[buttonIndex].commandIndex = 0xFF;
      activities[activityIndex].physicalBindings[buttonIndex].macroIndex = 0xFF;
      activities[activityIndex].physicalBindings[buttonIndex].allOff = false;
    }
  }

  for (JsonObjectConst source : doc["themes"].as<JsonArrayConst>()) {
    if (runtimeThemeCount >= MAX_RUNTIME_THEMES) break;
    const char *path = source["runtimePath"] | "";
    if (!path[0]) continue;
    RuntimeThemeStyle &theme = runtimeThemes[runtimeThemeCount++];
    strlcpy(theme.path, path, sizeof(theme.path));
    int configuredSplit = constrain((int)(source["split"] | 144), 0, LCD_H - 1);
    theme.rowCount = themeRowCountForSplit(configuredSplit);
    theme.split = debugRowPixels[theme.rowCount - 1];
    theme.glassEnabled = source["glassEnabled"] | true;
    theme.glassColour = parseThemeColour(source["glassColour"] | "#24384d", 0x24384D);
    int opacityPercent = constrain((int)(source["glassTransparency"] | 25), 0, 100);
    theme.glassOpacity = (uint8_t)((opacityPercent * 255L) / 100L);
  }

  // Reads and line-parses every .ir file in /devices via String-based
  // readStringUntil() calls - real, per-file SD I/O buried inside what looks
  // from the outside like pure in-memory struct population. Timed separately
  // because it is a plausible second large cost inside the "model" figure in
  // the "Runtime config timing" line, alongside applySettingsJson()'s
  // rebuildDisplayColourLut() call further down - but unlike that one, this
  // does correctness-critical parsing of the user's actual devices, so it is
  // measured here rather than rewritten blind.
  // Before the files, because loadIrDeviceFileIntoRuntime() consults it as it
  // names each device. applySettingsJson() runs later in this same function,
  // so the map is read straight from the document rather than waiting for it.
  loadIrDeviceNameOverrides(settings["irDeviceNames"].as<JsonObjectConst>());
  uint32_t irFilesStartMs = millis();
  loadIrDeviceFilesIntoRuntime(irFileDeviceLimit(doc["devices"].as<JsonArrayConst>()));
  uint32_t irFilesMs = millis() - irFilesStartMs;

  for (JsonObjectConst source : doc["devices"].as<JsonArrayConst>()) {
    const char *sourceId = source["id"] | "";
    if (sourceId[0] && findRuntimeDevice(sourceId)) continue;
    if (DEVICE_COUNT >= MAX_RUNTIME_DEVICES) {
      devicesNotLoaded++;
      continue;
    }
    String bluetoothProfile = source["bluetoothProfile"] | "";
    String sourceName = source["name"] | "";
    bluetoothProfile.toLowerCase();
    sourceName.toLowerCase();
    bool androidTvProfile = strcmp(sourceId, "ble_chromecast") == 0 ||
      bluetoothProfile.indexOf("google-tv") >= 0 ||
      bluetoothProfile.indexOf("android-tv") >= 0 ||
      bluetoothProfile.indexOf("chromecast") >= 0 ||
      sourceName.indexOf("chromecast") >= 0 || sourceName.indexOf("google tv") >= 0;
    Device &device = devices[DEVICE_COUNT++];
    strlcpy(device.id, sourceId, sizeof(device.id));
    // Also written back folded by buildRuntimePayload's next save, so a name
    // imported before 5.11 stops carrying its non-breaking spaces around.
    copyDisplayTextAscii(source["name"] | "Unnamed device", device.name, sizeof(device.name));
    const char *transport = source["protocol"] | "";
    if (!transport[0]) transport = source["transport"] | "IR";
    strlcpy(device.transport, transport, sizeof(device.transport));
    for (JsonObjectConst command : source["commands"].as<JsonArrayConst>()) {
      if (device.commandCount >= MAX_DEVICE_COMMANDS) break;
      DeviceCommand &runtimeCommand = device.commands[device.commandCount];
      const char *label = command["name"] | "";
      if (!label[0]) label = command["label"] | "Command";
      copyDisplayTextAscii(label, runtimeCommand.label, sizeof(runtimeCommand.label));
      strlcpy(runtimeCommand.id, command["id"] | "", sizeof(runtimeCommand.id));
      runtimeCommand.showText = true;
      runtimeCommand.repeatDefault = command["repeat"] | false;
      runtimeCommand.slot = device.commandCount;

      JsonObjectConst ir = command["ir"].as<JsonObjectConst>();
      const char *type = ir["type"] | "";
      if (strcmp(type, "raw") == 0) {
        uint32_t frequency = ir["frequency"] | 38000;
        runtimeCommand.frequencyKhz = constrain((int)(frequency / 1000U), 20, 60);
        if (loadRawTimings(runtimeCommand, ir["data"] | "")) {
          runtimeCommand.kind = DeviceCommand::RAW;
        }
      } else if (strcmp(type, "parsed") == 0) {
        strlcpy(runtimeCommand.protocol, ir["protocol"] | "",
                sizeof(runtimeCommand.protocol));
        const char *addressText = ir["address"] | "";
        const char *commandText = ir["command"] | "";
        runtimeCommand.address = addressText[0]
          ? parseFlipperHex(addressText)
          : (uint32_t)(ir["addressValue"] | 0U);
        runtimeCommand.command = commandText[0]
          ? parseFlipperHex(commandText)
          : (uint32_t)(ir["commandValue"] | 0U);
        runtimeCommand.sonyBits = ir["bits"] | 0;
        runtimeCommand.kind = DeviceCommand::PARSED;
      } else if (strcmp(type, "pronto") == 0) {
        // WebConfig writes the pasted Pronto Hex text through unchanged as
        // ir.data - the decode (carrier frequency + burst-pair timings) all
        // happens in loadProntoTimings() below, not in WebConfig's JS. This
        // is the one place every entry point converges - the same function
        // is also called from loadIrDeviceFileIntoRuntime() for a Pronto
        // line inside a .ir file copied over by Studio - so neither WebConfig
        // nor Studio needs its own copy of this decode logic.
        if (loadProntoTimings(runtimeCommand, ir["data"] | "")) {
          runtimeCommand.kind = DeviceCommand::RAW;
        }
      }
      // An RF433 code was sent by a dock, which this firmware no longer
      // supports. Its timings must not leave the infrared LED instead.
      if (strcmp(command["espNow"]["transport"] | "", "rf433") == 0) {
        runtimeCommand.kind = DeviceCommand::NONE;
      }
      JsonObjectConst hid = command["hid"].as<JsonObjectConst>();
      if (!hid.isNull()) {
        configureBluetoothCommand(runtimeCommand, label, hid["report"] | "consumer",
                                  (uint16_t)(hid["usage"] | 0));
      }
      JsonObjectConst homebridge = command["homebridge"].as<JsonObjectConst>();
      if (!homebridge.isNull()) {
        strlcpy(runtimeCommand.homebridgeAccessoryId,
                homebridge["accessoryId"] | "",
                sizeof(runtimeCommand.homebridgeAccessoryId));
        strlcpy(runtimeCommand.homebridgeCharacteristic,
                homebridge["characteristicType"] | "",
                sizeof(runtimeCommand.homebridgeCharacteristic));
        const char *operation = homebridge["operation"] | "set";
        runtimeCommand.homebridgeOperation = strcmp(operation, "toggle") == 0 ? 1 :
          (strcmp(operation, "relative") == 0 ? 2 : 0);
        runtimeCommand.homebridgeStep = homebridge["step"] | 0.0f;
        runtimeCommand.homebridgeMin = homebridge["min"] | 0.0f;
        runtimeCommand.homebridgeMax = homebridge["max"] | 100.0f;
        JsonVariantConst value = homebridge["value"];
        if (value.is<bool>()) {
          runtimeCommand.homebridgeValueType = 1;
          runtimeCommand.homebridgeValue = value.as<bool>() ? 1.0f : 0.0f;
        } else if (value.is<const char *>()) {
          runtimeCommand.homebridgeValueType = 3;
          strlcpy(runtimeCommand.homebridgeStringValue, value.as<const char *>(),
                  sizeof(runtimeCommand.homebridgeStringValue));
        } else {
          runtimeCommand.homebridgeValueType = 2;
          runtimeCommand.homebridgeValue = value | 0.0f;
        }
        if (runtimeCommand.homebridgeAccessoryId[0] &&
            runtimeCommand.homebridgeCharacteristic[0]) {
          runtimeCommand.kind = DeviceCommand::HOMEBRIDGE;
        }
      }

      /*
        An MQTT command is a topic and a payload, which is all OMOTE's ever
        was. stateTopic is this build's addition: name a topic to subscribe
        to and the tile reports what the broker says rather than assuming
        the last publish worked.
      */
      JsonObjectConst mqtt = command["mqtt"].as<JsonObjectConst>();
      if (!mqtt.isNull()) {
        runtimeCommand.mqttTopic = duplicateRuntimeString(String(mqtt["topic"] | ""));
        runtimeCommand.mqttPayload = duplicateRuntimeString(String(mqtt["payload"] | ""));
        runtimeCommand.mqttStateTopic = duplicateRuntimeString(String(mqtt["stateTopic"] | ""));
        runtimeCommand.mqttStateOnValue = duplicateRuntimeString(String(mqtt["onValue"] | ""));
        runtimeCommand.mqttQos = (uint8_t)constrain((int)(mqtt["qos"] | 0), 0, 1);
        runtimeCommand.mqttRetain = mqtt["retain"] | false;
        // A command with only a state topic is a read-only indicator, which
        // is a legitimate thing to put on a page, so either one qualifies.
        if (runtimeCommand.mqttTopic || runtimeCommand.mqttStateTopic) {
          runtimeCommand.kind = DeviceCommand::MQTT;
        }
      }

      /* Home Assistant: an entity and the service to call on it. */
      JsonObjectConst assistant = command["homeAssistant"].as<JsonObjectConst>();
      if (!assistant.isNull()) {
        runtimeCommand.haEntityId = duplicateRuntimeString(String(assistant["entityId"] | ""));
        runtimeCommand.haService = duplicateRuntimeString(String(assistant["service"] | ""));
        runtimeCommand.haDataKey = duplicateRuntimeString(String(assistant["dataKey"] | ""));
        runtimeCommand.haStateOnValue = duplicateRuntimeString(String(assistant["onState"] | "on"));
        runtimeCommand.haShowState = assistant["showState"] | true;
        runtimeCommand.haHasData = assistant["value"].is<float>();
        runtimeCommand.haDataValue = assistant["value"] | 0.0f;
        if (runtimeCommand.haEntityId && runtimeCommand.haService) {
          runtimeCommand.kind = DeviceCommand::HOMEASSISTANT;
        }
      }

      if (mqtt.isNull() && homebridge.isNull() && assistant.isNull() &&
          runtimeCommand.kind == DeviceCommand::NONE) {
        String deviceTransport = device.transport;
        deviceTransport.toLowerCase();
        if (deviceTransport.indexOf("ble") >= 0 ||
            deviceTransport.indexOf("bluetooth") >= 0) {
          configureBluetoothCommand(runtimeCommand, label);
        }
      }
      if (androidTvProfile) {
        const BluetoothPresetCommand *preset =
          findChromecastPresetCommand(runtimeCommand.id, label);
        if (preset) {
          configureBluetoothCommand(runtimeCommand, preset->name,
                                    preset->report, preset->usage);
        }
      }
      device.commandCount++;
    }
  }
  Serial.printf("Devices: %u loaded, %u left out (limit %u)\n", (unsigned)DEVICE_COUNT,
                (unsigned)devicesNotLoaded, (unsigned)MAX_RUNTIME_DEVICES);

  for (JsonObjectConst source : doc["macros"].as<JsonArrayConst>()) {
    if (MACRO_COUNT >= MAX_RUNTIME_MACROS) break;
    Macro &macro = macros[MACRO_COUNT++];
    strlcpy(macro.id, source["id"] | "", sizeof(macro.id));
    copyDisplayTextAscii(source["name"] | "Unnamed macro", macro.name, sizeof(macro.name));
    for (JsonObjectConst step : source["steps"].as<JsonArrayConst>()) {
      appendRuntimeSequenceStep(macro.steps, macro.stepCount, nullptr, step, doc);
      if (macro.stepCount >= MAX_ACTIVITY_STEPS) break;
    }
  }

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
    JsonArrayConst items = source["pageItems"].as<JsonArrayConst>();
    if (items.isNull()) items = source["items"].as<JsonArrayConst>();
    uint8_t slotCursor = 0;
    for (JsonObjectConst item : items) {
      if (strcmp(item["type"] | "", "spacer") == 0) {
        if (slotCursor < 254) slotCursor++;
        continue;
      }
      if (activityTileCounts[activityIndex] >= MAX_ACTIVITY_TILES) break;
      Tile &tile = activityTiles[activityIndex][activityTileCounts[activityIndex]++];
      const char *itemType = item["type"] | "button";
      tile.kind = strcmp(itemType, "activity") == 0 ? Tile::ACTIVITY :
        (strcmp(itemType, "macro") == 0 ? Tile::MACRO :
         (strcmp(itemType, "widget") == 0 ? Tile::WIDGET :
          (strcmp(itemType, "device") == 0 ? Tile::DEVICE : Tile::COMMAND)));
      tile.widgetKind = WIDGET_MEDIA;
      tile.widgetCustom = WIDGET_NO_CUSTOM;
      tile.widgetSlim = false;
      tile.widgetAutoHide = false;
      if (tile.kind == Tile::WIDGET) {
        parseWidgetItem(item, tile.widgetKind, tile.widgetCustom, tile.widgetSlim);
        tile.widgetAutoHide = item["autoHide"] | false;
      }
      tile.slot = constrain((int)(item["slot"] | slotCursor), 0, 254);
      if (tile.kind == Tile::WIDGET || tile.kind == Tile::ACTIVITY) {
        tile.slot = alignSlotToRow(tile.slot);
      }
      int nextSlot = (int)tile.slot +
        (tile.kind == Tile::WIDGET ? (tile.widgetSlim ? 3 : 6)
                                   : (tile.kind == Tile::ACTIVITY ? 3 : 1));
      slotCursor = (uint8_t)constrain(max((int)slotCursor, nextSlot), 0, 254);
      const char *label = item["name"] | "";
      if (!label[0]) label = item["label"] |
        (tile.kind == Tile::ACTIVITY ? "Activity" :
         (tile.kind == Tile::MACRO ? "Macro" :
          (tile.kind == Tile::WIDGET ? "Widget" :
           (tile.kind == Tile::DEVICE ? "Device" : "Button"))));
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
        continue;
      }
      if (tile.kind == Tile::ACTIVITY) {
        strlcpy(tile.targetActivityId, item["refId"] | "",
                sizeof(tile.targetActivityId));
      } else if (tile.kind == Tile::MACRO) {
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
      if (tile.kind == Tile::ACTIVITY || tile.kind == Tile::MACRO) {
        tile.deviceIndex = 0xFF;
        tile.commandIndex = 0xFF;
        continue;
      }
      Device *device = findRuntimeDevice(item["deviceId"] | "");
      if (tile.kind == Tile::DEVICE) {
        tile.deviceIndex = device ? (uint8_t)(device - devices) : 0xFF;
        tile.commandIndex = 0xFF;
        if (device) activity.deviceMask |= (1UL << tile.deviceIndex);
        continue;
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

    JsonObjectConst bindings = source["physicalBindings"].as<JsonObjectConst>();
    for (JsonPairConst pair : bindings) {
      int8_t buttonIndex = physicalButtonIndex(pair.key().c_str());
      if (buttonIndex < 0) continue;
      JsonObjectConst binding = pair.value().as<JsonObjectConst>();
      if (strcmp(binding["type"] | "", "allOff") == 0) {
        activity.physicalBindings[buttonIndex].allOff = true;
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

    for (JsonObjectConst step : source["steps"].as<JsonArrayConst>()) {
      appendRuntimeSequenceStep(activity.steps, activity.stepCount,
                                &activity.deviceMask, step, doc);
      if (activity.stepCount >= MAX_ACTIVITY_STEPS) break;
    }
  }

  for (JsonObjectConst page : doc["pages"].as<JsonArrayConst>()) {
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

  for (JsonObjectConst page : doc["devicePages"].as<JsonArrayConst>()) {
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
    JsonObjectConst powerTracking = page["powerTracking"].as<JsonObjectConst>();
    if (!powerTracking.isNull()) {
      device->powerTrackingConfigured = true;
      device->powerTrackingEnabled = powerTracking["enabled"] | false;
    }
    if (device->powerTrackingEnabled) {
      DeviceCommand *powerOn = findRuntimeCommand(device, powerTracking["onCommandId"] | "");
      DeviceCommand *powerOff = findRuntimeCommand(device, powerTracking["offCommandId"] | "");
      if (powerOn) device->powerOnCommandIndex = (int8_t)(powerOn - device->commands);
      if (powerOff) device->powerOffCommandIndex = (int8_t)(powerOff - device->commands);
      device->powerTrackingEnabled = powerOn || powerOff;
    }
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
      DeviceCommand *command = findRuntimeCommand(device, item["commandId"] | "");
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

    JsonObjectConst bindings = page["physicalBindings"].as<JsonObjectConst>();
    for (JsonPairConst pair : bindings) {
      int8_t buttonIndex = physicalButtonIndex(pair.key().c_str());
      if (buttonIndex < 0) continue;
      JsonObjectConst binding = pair.value().as<JsonObjectConst>();
      if (strcmp(binding["type"] | "", "allOff") == 0) {
        device->physicalBindings[buttonIndex].allOff = true;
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

  for (uint8_t deviceIndex = 0; deviceIndex < DEVICE_COUNT; deviceIndex++) {
    if (!smartBindingsApplied[deviceIndex]) applySmartRuntimeBindings(devices[deviceIndex]);
    if (!devices[deviceIndex].powerTrackingConfigured) {
      devices[deviceIndex].powerOnCommandIndex = inferPowerOnCommandIndex(devices[deviceIndex]);
      devices[deviceIndex].powerOffCommandIndex = inferPowerOffCommandIndex(devices[deviceIndex]);
      devices[deviceIndex].powerTrackingEnabled =
        devices[deviceIndex].powerOnCommandIndex >= 0 ||
        devices[deviceIndex].powerOffCommandIndex >= 0;
    }
  }

  findActivitiesUsingBluetooth();
  applySettingsJson(settings);
  applyWidgetSettingsJson(doc["widgets"], doc["widgetWallpapers"].as<JsonArrayConst>());
  applyRuntimeThemeRowCalibration();
  rebuildPages();
  requestPageStripRebuild();
  /*
    Names the model actually holds, and whether any byte in them is non-ASCII.

    The LCD fonts carry ASCII only, so a byte above 0x7F is a missing-glyph box
    on screen. copyDisplayTextAscii() is supposed to make that impossible, and
    tested in isolation against the exact bytes from this remote's Homebridge
    names it does - yet boxes persisted through 5.10 and 5.11. Rather than guess
    at a third explanation, this reports what is in the struct the renderer
    draws from, so the next screenshot can be checked against it instead of
    inferred from.
  */
  for (uint8_t i = 0; i < DEVICE_COUNT; i++) {
    bool nonAscii = false;
    for (const char *c = devices[i].name; *c; c++) {
      if ((uint8_t)*c > 0x7F) { nonAscii = true; break; }
    }
    if (!nonAscii) continue;
    Serial.printf("Runtime model: device %u name is NOT ascii: \"%s\" [", i, devices[i].name);
    for (const char *c = devices[i].name; *c; c++) Serial.printf("%02X ", (uint8_t)*c);
    Serial.println("]");
  }
  Serial.printf("Runtime model: %u devices, %u activities (.ir file load: %lums)\n",
                DEVICE_COUNT, ACTIVITY_COUNT, (unsigned long)irFilesMs);
}
