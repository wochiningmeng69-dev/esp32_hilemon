#include <WiFi.h>
#include "audio_util.h"

// ===== Wi-Fi / Server（請改成你的） =====
const char* ssid      = "Pixel_8575";
const char* password  = "1989060401";
const char* serverURL = "https://nonargentiferous-fattily-robbin.ngrok-free.dev/esp32/audio";
const char* apiKey    = "lemongai";
// ======================================

#define BUTTON_PIN 13   // 低=按下（外接對地），內部上拉

static bool    isRecording = false;
static size_t  pcmBytesSum = 0;

static inline void show_level(const int16_t* /*s*/, int /*n*/) {
  // no-op（不顯示 ASCII 音量條）
}

void setup() {
  Serial.begin(115200);
  // S3 的 USB-CDC 需要一點時間枚舉
  unsigned long t0 = millis();
  while (!Serial && (millis() - t0) < 2000) { delay(10); }

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  i2s_init_mic();

  Serial.println("\n=== ESP32-S3 N16R8 | Press-to-Record / Release-to-Upload (PSRAM chunks) ===");
  Serial.printf("SampleRate=%d, Bits=%d, Channels=%d\n", SAMPLE_RATE, BITS_PER_SAMPLE, CHANNELS);
  Serial.printf("Chunk bytes=%d, Max seconds=%d\n", CHUNK_BYTES, MAX_RECORD_SECONDS);

  // 開機先連 Wi-Fi（失敗不阻塞錄音）
  Serial.println("📶 連線 Wi-Fi 中…");
  if (!connectWiFi(ssid, password)) {
    Serial.println("⚠️ 尚未連上 Wi-Fi，先允許錄音；上傳時若未連線將直接跳過。");
  }
}

void loop() {
  bool pressed = (digitalRead(BUTTON_PIN) == LOW);

  // ---- 按下：開始錄音（重置分塊池）----
  if (pressed && !isRecording) {
    if (!chunk_pool_begin()) { Serial.println("❌ chunk_pool_begin 失敗"); delay(150); return; }
    isRecording = true;
    pcmBytesSum = 0;
    i2s_zero_dma_buffer(I2S_NUM_0);
    Serial.println("⏺️ Start recording...");
  }

  // ---- 按住：持續讀 I2S -> 追加到分塊 ----
  if (pressed && isRecording) {
    int16_t frame[256];
    size_t bytesRead = 0;
    if (i2s_read(I2S_NUM_0, frame, sizeof(frame), &bytesRead, 50) == ESP_OK && bytesRead > 0) {
      size_t written = chunk_pool_append((uint8_t*)frame, bytesRead);
      pcmBytesSum += written;

      // 不顯示音量條；若要 Plotter 可在此處自行印出 frame[i]
      show_level(frame, bytesRead/sizeof(int16_t));

      if (written < bytesRead) {
        Serial.println("⚠️ chunk pool 已達上限或配額不足，自動停止錄音。");
        pressed = false; // 走結束流程
      }
    }
  }

  // ---- 放開：結束錄音 -> 串流上傳（邊送邊 free）----
  if (!pressed && isRecording) {
    isRecording = false;

    uint8_t header[44];
    write_wav_header(header, pcmBytesSum, SAMPLE_RATE, BITS_PER_SAMPLE, CHANNELS);
    Serial.printf("🛑 Stop. PCM=%u bytes (%.2f sec)\n",
                  (unsigned)pcmBytesSum, (double)pcmBytesSum / BYTES_PER_SEC);

    if (pcmBytesSum == 0) {
      Serial.println("❌ 沒錄到資料，略過上傳。");
      chunk_pool_end(true);
      delay(120);
      return;
    }

    if (WiFi.status() != WL_CONNECTED) {
      Serial.println("❌ Wi-Fi 未連線，跳過這次上傳（不影響下次）。");
      chunk_pool_end(true);
      pcmBytesSum = 0;
      delay(120);
      return;
    }

    const size_t wav_total = 44 + pcmBytesSum;
    Serial.printf("🌐 Streaming upload %u bytes WAV as JSON...\n", (unsigned)wav_total);
    bool ok = upload_audio_json_stream_chunks(serverURL, apiKey, header, sizeof(header), pcmBytesSum);
    Serial.println(ok ? "✅ Upload OK" : "❌ Upload failed");

    chunk_pool_end(true);  // 全部 free，準備下次
    pcmBytesSum = 0;
    delay(120);
  }

  delay(2);
}
