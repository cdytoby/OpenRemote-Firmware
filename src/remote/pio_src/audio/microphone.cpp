#include "audio/microphone.h"

#include <Arduino.h>
#include <SD.h>
#include <driver/gpio.h>
#include <driver/i2s_std.h>

#include "bluetooth/atvv_protocol.h"
#include "hardware/pins.h"
#include "network/setup_access_point.h"
#include "storage/sd_card.h"
#include "usb/usb_serial.h"
#include "web/web_transfer.h"

static SemaphoreHandle_t microphoneMutex = nullptr;
static i2s_chan_handle_t microphoneRxChannel = nullptr;
bool realMicrophoneActive = false;
volatile bool microphoneStopPending = false;
int16_t microphoneAdpcmPredictor = 0;
int8_t microphoneAdpcmStepIndex = 0;

uint32_t microphoneUnderrunCount = 0;   // reported when a voice stream ends

static const int16_t MICROPHONE_ADPCM_STEP_TABLE[89] = {
  7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31,
  34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
  143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449,
  494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411,
  1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026,
  4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
  11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623,
  27086, 29794, 32767
};
static const int8_t MICROPHONE_ADPCM_INDEX_TABLE[16] = {
  -1, -1, -1, -1, 2, 4, 6, 8,
  -1, -1, -1, -1, 2, 4, 6, 8
};

static void resetMicrophoneSignalChain();

static uint8_t encodeMicrophoneAdpcmSample(int16_t sample) {
  int step = MICROPHONE_ADPCM_STEP_TABLE[microphoneAdpcmStepIndex];
  int difference = (int)sample - microphoneAdpcmPredictor;
  uint8_t code = 0;
  if (difference < 0) {
    code = 8;
    difference = -difference;
  }

  int delta = step >> 3;
  if (difference >= step) {
    code |= 4;
    difference -= step;
    delta += step;
  }
  step >>= 1;
  if (difference >= step) {
    code |= 2;
    difference -= step;
    delta += step;
  }
  step >>= 1;
  if (difference >= step) {
    code |= 1;
    delta += step;
  }

  if (code & 8) microphoneAdpcmPredictor -= delta;
  else microphoneAdpcmPredictor += delta;
  microphoneAdpcmPredictor = constrain((int)microphoneAdpcmPredictor, -32768, 32767);
  microphoneAdpcmStepIndex = constrain(
    (int)microphoneAdpcmStepIndex + MICROPHONE_ADPCM_INDEX_TABLE[code], 0, 88);
  return code;
}

bool startRealMicrophoneCapture() {
  if (realMicrophoneActive) return true;
  if (webConfigTransferBusy() || usbSdTransferActive() || setupApActive) {
    Serial.println("I2S microphone: shared SD pins are busy");
    return false;
  }
  if (!microphoneMutex) microphoneMutex = xSemaphoreCreateMutex();
  if (!microphoneMutex) return false;

  if (sdReady) {
    sdReady = false;
    SD.end();
    sdSpi.end();
  }
  pinMode(PIN_SD_CS, OUTPUT);
  digitalWrite(PIN_SD_CS, HIGH);
  digitalWrite(PIN_SD_EN, HIGH);
  pinMode(PIN_MIC_POWER, OUTPUT);
  digitalWrite(PIN_MIC_POWER, HIGH);
  delay(20);

  i2s_chan_config_t channelConfig = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_AUTO, I2S_ROLE_MASTER);
  // 4 x 80 samples was 20ms of buffering at 16kHz while the audio task consumes
  // 80 samples every 5ms - i.e. exactly real time, with 20ms of slack for BLE
  // notifies, LVGL redraws and SD work to fit into. Anything slower than that
  // missed a read, and the miss used to be filled with fabricated silence,
  // which Google's endpointer hears as the user stopping - the reported
  // "Chromecast stops listening half way through". 8 x 240 gives 120ms.
  channelConfig.dma_desc_num = 8;
  channelConfig.dma_frame_num = 240;
  esp_err_t error = i2s_new_channel(&channelConfig, nullptr, &microphoneRxChannel);
  if (error == ESP_OK) {
    i2s_std_config_t config = {
      .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(16000),
      .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(
        I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
      .gpio_cfg = {
        .mclk = I2S_GPIO_UNUSED,
        .bclk = (gpio_num_t)PIN_MIC_BCLK,
        .ws = (gpio_num_t)PIN_MIC_WS,
        .dout = I2S_GPIO_UNUSED,
        .din = (gpio_num_t)PIN_MIC_DATA,
        .invert_flags = {
          .mclk_inv = false,
          .bclk_inv = false,
          .ws_inv = false,
        },
      },
    };
    config.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
    error = i2s_channel_init_std_mode(microphoneRxChannel, &config);
    if (error == ESP_OK) error = i2s_channel_enable(microphoneRxChannel);
  }
  if (error != ESP_OK) {
    Serial.printf("I2S microphone: initialise failed (%d)\n", (int)error);
    if (microphoneRxChannel) {
      i2s_del_channel(microphoneRxChannel);
      microphoneRxChannel = nullptr;
    }
    digitalWrite(PIN_MIC_POWER, LOW);
    sdReady = initSdStorage();
    return false;
  }

  microphoneAdpcmPredictor = 0;
  microphoneAdpcmStepIndex = 0;
  resetMicrophoneSignalChain();
  realMicrophoneActive = true;
  Serial.println("I2S microphone: live capture ready");
  return true;
}

void stopRealMicrophoneCapture() {
  if (!realMicrophoneActive && !microphoneRxChannel) return;
  if (microphoneMutex) xSemaphoreTake(microphoneMutex, portMAX_DELAY);
  if (microphoneRxChannel) {
    i2s_channel_disable(microphoneRxChannel);
    i2s_del_channel(microphoneRxChannel);
    microphoneRxChannel = nullptr;
  }
  realMicrophoneActive = false;
  digitalWrite(PIN_MIC_POWER, LOW);
  if (microphoneMutex) xSemaphoreGive(microphoneMutex);
  delay(2);
  sdReady = initSdStorage();
  Serial.printf("I2S microphone: stopped; SD %s\n",
                sdReady ? "restored" : "unavailable");
}

/*
  Microphone signal chain, rebuilt in 3.34.

  The old path did this, per output sample:

      int32_t first = samples[i * 4] >> 14;   // keep every 2nd sample, 12dB gain
      encodeMicrophoneAdpcmSample(constrain(first, -32768, 32767));

  Two defects in that one line, both of which hurt recognition badly:

  1. Dropping every second sample is decimation with no anti-alias filter.
     Everything above 4kHz in the 16kHz capture folds straight back into the
     0-4kHz band as noise. Speech energy above 4kHz is mostly fricatives -
     s, sh, f, t - so the aliasing lands hardest on exactly the consonants a
     recogniser leans on, and it cannot be undone later.

  2. ">> 14" on a 24-bit sample left-justified in a 32-bit I2S word is a 12dB
     gain, and constrain() then hard-clips anything above a quarter of full
     scale. Normal speech clips, and clipping generates broadband harmonics
     which alias too.

  Now: DC block (MEMS mics carry a large DC offset that otherwise eats ADPCM
  dynamic range), gain with a soft knee instead of a wall, then a 23-tap
  windowed-sinc low-pass at 3.4kHz before decimating. Measured response:
  -0.0dB at 1kHz, -2.2dB at 3kHz, -18dB at 4kHz, below -49dB from 5kHz up.

  Filter and DC state are file-scope on purpose: they must run continuously
  across frame boundaries. Resetting them every 5ms frame would put a step
  discontinuity into the signal 200 times a second.
*/
static const int16_t MIC_LP_TAPS[23] = {
  64, 73, -92, -295, 41, 812, 482, -1538,
  -2217, 2188, 9924, 13884, 9924, 2188, -2217, -1538,
  482, 812, 41, -295, -92, 73, 64,
};
static const uint8_t MIC_LP_TAP_COUNT = 23;
static int16_t micFilterHistory[MIC_LP_TAP_COUNT] = {0};
static int32_t micDcPrevIn = 0;
static int32_t micDcPrevOut = 0;

static void resetMicrophoneSignalChain() {
  memset(micFilterHistory, 0, sizeof(micFilterHistory));
  micDcPrevIn = 0;
  micDcPrevOut = 0;
}

// 32-bit I2S word -> DC-blocked, gained, soft-limited 16-bit sample.
static inline int16_t micConditionSample(int32_t raw) {
  int32_t s = raw >> 8;                       // 24-bit signed

  // One-pole DC blocker, corner ~20Hz at 16kHz: y = x - x1 + 0.988*y1.
  int32_t hp = s - micDcPrevIn + ((micDcPrevOut * 253) >> 8);
  micDcPrevIn = s;
  micDcPrevOut = hp;

  int32_t v = hp >> 6;                        // 24-bit -> 16-bit, +12dB

  // Soft knee above 75% instead of a hard wall: loud speech compresses rather
  // than square-waving, so it stops generating the harmonics that alias.
  const int32_t knee = 24576;
  if (v > knee)       v = knee + ((v - knee) >> 2);
  else if (v < -knee) v = -knee + ((v + knee) >> 2);
  if (v > 32767)      v = 32767;
  else if (v < -32768) v = -32768;
  return (int16_t)v;
}

// Push one 16kHz sample through the anti-alias filter and return its output.
static inline int16_t micFilterSample(int16_t sample) {
  for (uint8_t i = MIC_LP_TAP_COUNT - 1; i > 0; i--) {
    micFilterHistory[i] = micFilterHistory[i - 1];
  }
  micFilterHistory[0] = sample;
  int32_t acc = 0;
  for (uint8_t i = 0; i < MIC_LP_TAP_COUNT; i++) {
    acc += (int32_t)MIC_LP_TAPS[i] * (int32_t)micFilterHistory[i];
  }
  acc >>= 15;                                  // Q15 -> linear
  if (acc > 32767) acc = 32767;
  else if (acc < -32768) acc = -32768;
  return (int16_t)acc;
}

bool readRealMicrophoneAdpcmFrame(uint8_t *frame) {
  if (!frame || !realMicrophoneActive || !microphoneRxChannel || !microphoneMutex) return false;

  const size_t wanted = atvvFrameBytes;              // bytes of ADPCM to produce
  const size_t outSamples = wanted * 2;              // two 4-bit samples per byte
  // 8kHz output is decimated 2:1, so it needs twice as many captured samples
  // as it emits. 16kHz is the capture rate itself, so it needs exactly as many.
  const size_t needSamples = (atvvActiveCodec == ATVV_CODEC_ADPCM_16KHZ)
                             ? outSamples : outSamples * 2;

  static int32_t samples[ATVV_MAX_FRAME_BYTES * 2];  // 320 at the 160-byte frame
  if (needSamples > sizeof(samples) / sizeof(samples[0])) return false;

  size_t bytesRead = 0;
  if (xSemaphoreTake(microphoneMutex, pdMS_TO_TICKS(20)) != pdTRUE) return false;
  esp_err_t error = i2s_channel_read(microphoneRxChannel, samples,
                                     needSamples * sizeof(int32_t),
                                     &bytesRead, pdMS_TO_TICKS(30));
  bool complete = (error == ESP_OK && bytesRead >= needSamples * sizeof(int32_t));
  if (complete) {
    // Nibble order is HIGH first, then low, per Google's ATVV spec. This code
    // previously packed "low | (high << 4)", putting the FIRST sample of each
    // pair in the low nibble - so every pair arrived transposed. That corrupts
    // an IMA ADPCM stream at any rate, because each sample's decode depends on
    // the predictor state the previous one left behind; swapping them makes
    // the decoder track a signal that was never sent.
    if (atvvActiveCodec == ATVV_CODEC_ADPCM_16KHZ) {
      // No filter and no decimation: 16kHz is the capture rate. The anti-alias
      // filter exists only to make the 2:1 drop to 8kHz safe, and running it
      // here would just remove the top octave this mode exists to keep.
      for (size_t i = 0; i < wanted; i++) {
        uint8_t hi = encodeMicrophoneAdpcmSample(micConditionSample(samples[i * 2]));
        uint8_t lo = encodeMicrophoneAdpcmSample(micConditionSample(samples[i * 2 + 1]));
        frame[i] = (uint8_t)((hi << 4) | lo);
      }
    } else {
      for (size_t i = 0; i < wanted; i++) {
        // Filter every captured sample, keep every second one. Filtering only
        // the kept samples would not be an anti-alias filter at all.
        int16_t a = micFilterSample(micConditionSample(samples[i * 4]));
        (void)micFilterSample(micConditionSample(samples[i * 4 + 1]));
        int16_t b = micFilterSample(micConditionSample(samples[i * 4 + 2]));
        (void)micFilterSample(micConditionSample(samples[i * 4 + 3]));
        uint8_t hi = encodeMicrophoneAdpcmSample(a);
        uint8_t lo = encodeMicrophoneAdpcmSample(b);
        frame[i] = (uint8_t)((hi << 4) | lo);
      }
    }
  }
  xSemaphoreGive(microphoneMutex);
  return complete;
}
