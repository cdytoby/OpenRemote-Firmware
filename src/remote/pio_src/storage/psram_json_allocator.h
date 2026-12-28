#pragma once

#include <Arduino.h>
#include <ArduinoJson.h>

// Set in platformio.ini. Without them ArduinoJson caps a string value at 65535
// characters on this 32-bit target, which no backup carrying an embedded theme
// wallpaper can satisfy - and the failure surfaces as NoMemory with megabytes
// free, which is a hard thing to recognise twice. Fail the build instead.
static_assert(ARDUINOJSON_STRING_LENGTH_SIZE >= 4,
              "ARDUINOJSON_STRING_LENGTH_SIZE must be 4: backups embed base64 "
              "theme wallpapers far longer than 65535 characters");
static_assert(ARDUINOJSON_SLOT_ID_SIZE >= 4,
              "ARDUINOJSON_SLOT_ID_SIZE must be 4: a full backup exceeds 65535 "
              "document slots");

class PsramJsonAllocator : public ArduinoJson::Allocator {
 public:
  void *allocate(size_t size) override {
    void *memory = psramFound() ? ps_malloc(size) : nullptr;
    return memory ? memory : malloc(size);
  }
  void deallocate(void *pointer) override { free(pointer); }
  void *reallocate(void *pointer, size_t size) override {
    void *memory = psramFound() ? ps_realloc(pointer, size) : nullptr;
    return memory ? memory : realloc(pointer, size);
  }
};

extern PsramJsonAllocator psramJsonAllocator;
