#pragma once

// Collects what the display tests found wrong, as one line of text.
class ScreenFailures {
public:
  void add(const char *text);
  bool any() const { return failed; }
  const char *text() const { return detail; }

private:
  bool failed = false;
  char detail[240] = "";
};
