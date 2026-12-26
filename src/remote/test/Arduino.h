// The little of Arduino that the settings code and ArduinoJson use.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

class String {
 public:
  std::string text;
  String() {}
  String(const char *value) : text(value ? value : "") {}
  const char *c_str() const { return text.c_str(); }
  size_t length() const { return text.size(); }
  void reserve(size_t size) { text.reserve(size); }
  bool concat(const char *value) { text += value; return true; }
  bool concat(const char *value, size_t size) { text.append(value, size); return true; }
  void replace(const char *from, const char *to) {
    size_t at = text.find(from);
    if (at != std::string::npos) text.replace(at, strlen(from), to);
  }
  String &operator=(const char *value) { text = value ? value : ""; return *this; }
  String &operator+=(const char *value) { text += value; return *this; }
  bool operator==(const char *value) const { return text == value; }
};
class StringSumHelper;
class Print;
class Stream;
class __FlashStringHelper;
