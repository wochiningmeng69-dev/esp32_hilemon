#ifndef AUDIO_UTIL_H
#define AUDIO_UTIL_H

#include <Arduino.h>
#include <driver/i2s.h>

// ===== 取樣參數 =====
static const int   SAMPLE_RATE     = 16000;  // Hz
static const int   BITS_PER_SAMPLE = 16;     // 16-bit
static const int   CHANNELS        = 1;      // mono（讀左聲道）

// ===== I2S 腳位（ESP32-S3 推薦組合）=====
// 請把麥克風接到：BCLK=GPIO39、WS/LRCK=GPIO38、DATA=GPIO37
static const int   I2S_PIN_BCLK = 39;  // SCK/BCLK
static const int   I2S_PIN_WS   = 38;  // LRCK/WS
static const int   I2S_PIN_DATA = 37;  // SD (mic -> ESP32)

// ===== 分塊錄音設定（S3 N16R8 / 8MB PSRAM）=====
// 4KB/chunk，效能與記憶體使用平衡
static const int   CHUNK_BYTES        = 4096;

// ★ 錄音時間在原來 30 秒的基礎上加長 10 秒 → 40 秒
static const int   MAX_RECORD_SECONDS = 40;

static const size_t BYTES_PER_SEC     = (size_t)SAMPLE_RATE * CHANNELS * (BITS_PER_SAMPLE/8);
static const size_t MAX_PCM_BYTES     = (size_t)MAX_RECORD_SECONDS * BYTES_PER_SEC;
static const size_t MAX_CHUNKS        = (MAX_PCM_BYTES + CHUNK_BYTES - 1) / CHUNK_BYTES;

// ===== 對外函式 =====
bool   connectWiFi(const char* ssid, const char* password);
void   i2s_init_mic();
void   write_wav_header(uint8_t* wavHeaderDst, size_t pcmBytes, int sampleRate, int bitsPerSample, int channels);

// 分塊池：開始 / 追加 / 結束
bool   chunk_pool_begin();
size_t chunk_pool_append(const uint8_t* data, size_t len);
void   chunk_pool_end(bool free_all);

// 串流上傳（header + 分塊 PCM），上傳過程邊送邊釋放
bool   upload_audio_json_stream_chunks(const char* url,
                                       const char* apiKey,
                                       const uint8_t* header, size_t header_len,
                                       size_t total_pcm_bytes);

#endif // AUDIO_UTIL_H
