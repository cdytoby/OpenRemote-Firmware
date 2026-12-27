#include "util/display_text.h"

#include <Arduino.h>

/*
  Folds text into the ASCII range the LCD fonts actually contain.

  The Montserrat faces built into this firmware carry the compact ASCII range
  and nothing else, so every code point above 0x7F renders as the font's
  missing-glyph square. Homebridge and Home Assistant accessory names are full
  of them: a non-breaking space between words, a curly apostrophe in "Jane's
  Lamp", a full-width comma. Imported straight through, "Office Ceiling Fan"
  arrives on screen as "Office[]Ceiling[]Fan".

  Device, activity, macro and command names come in from WebConfig through
  runtime.json. Applied here, at the point names enter the runtime model, so it
  covers everything already configured without anyone re-importing.

  An unsupported code point becomes "?" rather than being dropped: a visible
  question mark says "a character did not survive" and keeps word spacing,
  where silently deleting it produces a name that looks deliberate and wrong.
*/
void copyDisplayTextAscii(const char *source, char *destination, size_t size) {
  if (!destination || !size) return;
  destination[0] = '\0';
  if (!source) return;
  size_t out = 0;
  auto append = [&](const char *text) {
    while (*text && out + 1 < size) destination[out++] = *text++;
  };
  const uint8_t *p = (const uint8_t *)source;
  while (*p && out + 1 < size) {
    if (*p < 0x80) {
      destination[out++] = (*p >= 0x20 || *p == '\t') ? (char)*p : ' ';
      p++;
      continue;
    }
    if (p[0] == 0xC2 && p[1] == 0xA0) { append(" "); p += 2; continue; }   // NBSP
    if (p[0] == 0xC2 && p[1] == 0xB7) { append(" - "); p += 2; continue; } // middle dot
    if (p[0] == 0xE2 && p[1] == 0x80) {
      if (p[2] >= 0x98 && p[2] <= 0x9B) append("'");
      else if (p[2] == 0x9C || p[2] == 0x9D) append("\"");
      else if (p[2] >= 0x90 && p[2] <= 0x95) append("-");
      else if (p[2] == 0xA2) append(" - ");
      else if (p[2] == 0xA6) append("...");
      else append(" ");
      p += 3;
      continue;
    }
    if (p[0] == 0xE2 && p[1] == 0x81 && p[2] == 0xA0) { p += 3; continue; } // word joiner
    if (p[0] == 0xEF && p[1] == 0xBC && p[2] == 0x8C) { append(","); p += 3; continue; }
    if (p[0] == 0xEF && p[1] == 0xBC && p[2] == 0x87) { append("'"); p += 3; continue; }
    if (p[0] == 0xEF && p[1] == 0xBB && p[2] == 0xBF) { p += 3; continue; } // BOM
    append("?");
    if ((*p & 0xE0) == 0xC0) p += 2;
    else if ((*p & 0xF0) == 0xE0) p += 3;
    else if ((*p & 0xF8) == 0xF0) p += 4;
    else p++;
  }
  destination[out] = '\0';
}
