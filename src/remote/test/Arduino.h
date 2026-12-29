// The little of Arduino that the tested code and ArduinoJson use.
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
  explicit String(uint32_t value) : text(std::to_string(value)) {}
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
  String &operator+=(char value) { text += value; return *this; }
  char operator[](size_t index) const { return text[index]; }
  bool operator==(const char *value) const { return text == value; }
  bool operator!=(const char *value) const { return text != value; }
  String operator+(const String &other) const { return String((text + other.text).c_str()); }
  int indexOf(const char *part) const { return (int)text.find(part); }
  int indexOf(char part) const { return (int)text.find(part); }
  String substring(int from) const { return String(text.substr(from).c_str()); }
  void remove(int from) { text.erase(from); }
  bool startsWith(const char *start) const { return text.rfind(start, 0) == 0; }
  bool endsWith(const char *end) const {
    return text.size() >= strlen(end) && text.substr(text.size() - strlen(end)) == end;
  }
  bool equalsIgnoreCase(const char *value) const {
    String a(text.c_str()), b(value);
    a.toLowerCase();
    b.toLowerCase();
    return a.text == b.text;
  }
  void toLowerCase() { for (char &c : text) c = (char)tolower(c); }
};
class StringSumHelper;
struct Print {
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t *data, size_t size) = 0;
};
class Stream;
class __FlashStringHelper;
