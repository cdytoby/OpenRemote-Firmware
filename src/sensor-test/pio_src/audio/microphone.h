#pragma once

#include <Arduino.h>
#include <driver/i2s_std.h>

// The I2S microphone. It shares SD_SCK / SD_MOSI / SD_MISO with the card, so
// it can only start once the SD bus has been released.
class Microphone {
public:
  enum class StartResult { Started, NoChannel, ChannelNotStarted };

  static void power(bool on);

  StartResult start();
  void stop();
  bool running() const { return channel != nullptr; }

  // Returns how many samples were read; zero after a timeout or an error.
  size_t read(int32_t *samples, size_t capacity, uint32_t timeoutMs);

private:
  i2s_chan_handle_t channel = nullptr;
};
