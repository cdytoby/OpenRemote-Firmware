#include "audio/microphone.h"

#include "hardware/pins.h"

static const uint32_t SAMPLE_RATE_HZ = 16000;

void Microphone::power(bool on) {
  if (!on) {
    digitalWrite(PIN_MIC_POWER, LOW);
    return;
  }
  pinMode(PIN_MIC_POWER, OUTPUT);
  digitalWrite(PIN_MIC_POWER, HIGH);    // powers the mic and lights D3
  delay(50);
}

Microphone::StartResult Microphone::start() {
  i2s_chan_config_t chanCfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  if (i2s_new_channel(&chanCfg, nullptr, &channel) != ESP_OK) {
    channel = nullptr;
    return StartResult::NoChannel;
  }

  i2s_std_config_t cfg = {
    .clk_cfg  = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE_HZ),
    .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT,
                                                    I2S_SLOT_MODE_MONO),
    .gpio_cfg = {
      .mclk = I2S_GPIO_UNUSED,
      .bclk = (gpio_num_t)PIN_MIC_BCLK,
      .ws   = (gpio_num_t)PIN_MIC_WS,
      .dout = I2S_GPIO_UNUSED,
      .din  = (gpio_num_t)PIN_MIC_DATA,
      .invert_flags = {false, false, false}
    }
  };
  cfg.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;   // L/R pin is tied to GND

  if (i2s_channel_init_std_mode(channel, &cfg) != ESP_OK ||
      i2s_channel_enable(channel) != ESP_OK) {
    i2s_del_channel(channel);
    channel = nullptr;
    return StartResult::ChannelNotStarted;
  }
  return StartResult::Started;
}

void Microphone::stop() {
  i2s_channel_disable(channel);
  i2s_del_channel(channel);
  channel = nullptr;
}

size_t Microphone::read(int32_t *samples, size_t capacity, uint32_t timeoutMs) {
  size_t bytesRead = 0;
  if (i2s_channel_read(channel, samples, capacity * sizeof(int32_t), &bytesRead,
                       timeoutMs) != ESP_OK) {
    return 0;
  }
  return bytesRead / sizeof(int32_t);
}
