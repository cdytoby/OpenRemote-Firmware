#include "selftest/screen_failures.h"

#include <string.h>

void ScreenFailures::add(const char *text) {
  failed = true;
  if (strlen(detail) + strlen(text) + 3 < sizeof(detail)) {
    if (detail[0]) strcat(detail, ", ");
    strcat(detail, text);
  }
}
