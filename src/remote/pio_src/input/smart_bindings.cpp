#include "input/smart_bindings.h"

#include <Arduino.h>

#include "input/physical_buttons.h"
#include "model/device.h"
#include "model/physical_binding.h"
#include "model/runtime_storage.h"

struct SmartBindingAlias {
  uint8_t buttonIndex;
  const char *alias;
  uint8_t score;
};

static const SmartBindingAlias SMART_BINDING_ALIASES[] = {
  {0, "stop", 100}, {0, "mediastop", 90},
  {1, "rewind", 100}, {1, "fastback", 95}, {1, "fastbackward", 94},
  {1, "fastreverse", 93}, {1, "reverse", 88}, {1, "skipback", 84},
  {1, "skipprevious", 83}, {1, "previous", 75}, {1, "prevtrack", 74},
  {2, "playpause", 100}, {2, "mediaplaypause", 98}, {2, "play", 92},
  {2, "pause", 88},
  {3, "fastforward", 100}, {3, "fastfo", 96}, {3, "forward", 90},
  {3, "skipforward", 86}, {3, "skipnext", 85}, {3, "next", 75},
  {3, "nexttrack", 74},
  {4, "menu", 100}, {4, "home", 92}, {4, "homemenu", 90},
  {4, "options", 85}, {4, "option", 84}, {4, "settings", 80},
  {5, "info", 100}, {5, "display", 90}, {5, "details", 85},
  {6, "up", 100}, {6, "dpadup", 98}, {6, "arrowup", 96},
  {6, "cursorup", 94}, {6, "navigationup", 92}, {6, "navup", 90},
  {7, "down", 100}, {7, "dpaddown", 98}, {7, "arrowdown", 96},
  {7, "cursordown", 94}, {7, "navigationdown", 92}, {7, "navdown", 90},
  {8, "left", 100}, {8, "dpadleft", 98}, {8, "arrowleft", 96},
  {8, "cursorleft", 94}, {8, "navigationleft", 92}, {8, "navleft", 90},
  {9, "right", 100}, {9, "dpadright", 98}, {9, "arrowright", 96},
  {9, "cursorright", 94}, {9, "navigationright", 92}, {9, "navright", 90},
  {10, "ok", 100}, {10, "okay", 99}, {10, "select", 96},
  {10, "enter", 92}, {10, "confirm", 90},
  {11, "back", 100}, {11, "menuback", 95}, {11, "goback", 92},
  {12, "return", 100}, {12, "exit", 92},
  {13, "volumeup", 100}, {13, "volup", 98}, {13, "volumeplus", 96},
  {13, "volplus", 94}, {13, "audioup", 85},
  {14, "volumedown", 100}, {14, "voldown", 98}, {14, "volumedn", 97},
  {14, "voldn", 96}, {14, "volumeminus", 94}, {14, "volminus", 92},
  {14, "audiodown", 85},
  {15, "mute", 100}, {15, "audiomute", 95}, {15, "volumemute", 94},
  {16, "channelup", 100}, {16, "chup", 98}, {16, "channelnext", 96},
  {16, "chnext", 95}, {16, "channelplus", 92}, {16, "chanup", 90},
  {17, "channeldown", 100}, {17, "chdown", 98}, {17, "channelprev", 96},
  {17, "chprev", 95}, {17, "channelminus", 92}, {17, "chandown", 90},
  {18, "record", 100}, {18, "rec", 92},
  {19, "red", 100}, {19, "redbutton", 95},
  {20, "green", 100}, {20, "greenbutton", 95},
  {21, "yellow", 100}, {21, "yellowbutton", 95},
  {22, "blue", 100}, {22, "bluebutton", 95},
  {23, "power", 100}, {23, "powertoggle", 98}, {23, "poweronoff", 96},
  {23, "onoff", 90}
};

static String normaliseSmartCommandName(const char *label) {
  String source = label ? String(label) : String();
  source.toLowerCase();
  String output;
  output.reserve(source.length() + 8);
  for (size_t i = 0; i < source.length(); i++) {
    char c = source[i];
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) output += c;
    else if (c == '+') output += "plus";
    else if (c == '-') output += "minus";
  }
  return output;
}

static bool smartBindingRepeats(uint8_t buttonIndex) {
  return buttonIndex == 1 || buttonIndex == 3 ||
         (buttonIndex >= 6 && buttonIndex <= 9) ||
         (buttonIndex >= 13 && buttonIndex <= 14) ||
         (buttonIndex >= 16 && buttonIndex <= 17);
}

void applySmartRuntimeBindings(Device &device) {
  for (uint8_t buttonIndex = 0; buttonIndex < PHYSICAL_BUTTON_COUNT; buttonIndex++) {
    PhysicalBinding &binding = device.physicalBindings[buttonIndex];
    if (binding.commandIndex != 0xFF || binding.macroIndex != 0xFF || binding.allOff) continue;
    int16_t bestScore = -1;
    int8_t bestCommand = -1;
    for (uint8_t commandIndex = 0; commandIndex < device.commandCount; commandIndex++) {
      String commandName = normaliseSmartCommandName(device.commands[commandIndex].label);
      for (const SmartBindingAlias &candidate : SMART_BINDING_ALIASES) {
        if (candidate.buttonIndex != buttonIndex || commandName != candidate.alias) continue;
        if (candidate.score > bestScore) {
          bestScore = candidate.score;
          bestCommand = commandIndex;
        }
      }
    }
    if (bestCommand < 0) continue;
    binding.deviceIndex = (uint8_t)(&device - devices);
    binding.commandIndex = (uint8_t)bestCommand;
    binding.repeat = smartBindingRepeats(buttonIndex);
  }
}
