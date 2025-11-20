#include <Arduino.h>

const size_t TEST_SIZE = 1024 * 1024; // 1 MB 測試
const int RETRY_INTERVAL_MS = 3000;   // 3 秒重試一次

void testPSRAM() {
  Serial.println("===== 開始 PSRAM 測試 =====");

  Serial.printf("總 PSRAM 大小: %u bytes\n", ESP.getPsramSize());
  Serial.printf("可用 PSRAM 大小: %u bytes\n", ESP.getFreePsram());

  uint8_t* testBlock = (uint8_t*)ps_malloc(TEST_SIZE);
  if (!testBlock) {
    Serial.println("❌ 分配 PSRAM 失敗！");
    return;
  }

  Serial.println("✅ 成功分配 1 MB PSRAM，開始寫入測試...");

  for (size_t i = 0; i < TEST_SIZE; i++) {
    testBlock[i] = (uint8_t)(i & 0xFF);
  }

  Serial.println("✅ 寫入完成，開始驗證...");

  bool passed = true;
  for (size_t i = 0; i < TEST_SIZE; i++) {
    if (testBlock[i] != (uint8_t)(i & 0xFF)) {
      Serial.printf("❌ 驗證失敗於位置 %u (讀取到 %u)\n", i, testBlock[i]);
      passed = false;
      break;
    }
  }

  if (passed) Serial.println("🎉 PSRAM 測試通過！");
  free(testBlock);
}

void setup() {
  Serial.begin(115200);
  while (!Serial) delay(10);

  Serial.println("\n===== ESP32-S3 PSRAM 自動偵測 =====");

  // 持續偵測 PSRAM
  while (!psramFound()) {
    Serial.println("❌ 未偵測到 PSRAM，3 秒後重試...");
    delay(RETRY_INTERVAL_MS);
  }

  Serial.println("✅ 已偵測到 PSRAM !");
  testPSRAM();
}

void loop() {
  // 無需重複測試，保持空白
}
