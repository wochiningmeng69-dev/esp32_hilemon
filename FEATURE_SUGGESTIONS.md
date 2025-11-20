# 功能改進建議

## 📅 分析日期：2025-11-16

基於當前代碼分析，以下是功能改進建議，按優先級和實現難度排序。

---

## 🎯 高優先級改進（建議優先實現）

### 1. 音頻播放功能 ⭐⭐⭐⭐⭐

**現狀**：
- 已經下載 TTS 音頻到 SD 卡（voice.wav）
- 但沒有播放功能，用戶聽不到 AI 回覆

**建議實現**：
```c
// 添加 I2S 音頻輸出（使用 MAX98357A 或類似的 I2S DAC）
#define I2S_SPK_BCK_PIN    GPIO_NUM_14
#define I2S_SPK_WS_PIN     GPIO_NUM_15
#define I2S_SPK_DATA_PIN   GPIO_NUM_13

// 播放 WAV 文件
esp_err_t play_wav_file(const char* filename) {
    // 1. 從 SD 卡讀取 WAV
    // 2. 解析 WAV 頭
    // 3. 通過 I2S 輸出到喇叭
    // 4. 支持暫停/繼續
}
```

**優點**：
- 完整的語音對話體驗
- 真正的語音助手功能
- 用戶體驗大幅提升

**實現難度**：中等
**預計時間**：2-3 小時

---

### 2. 離線喚醒詞檢測（Edge Impulse 或 TensorFlow Lite） ⭐⭐⭐⭐⭐

**現狀**：
- ❌ **目前使用簡單的能量檢測**（不是 ML 模型）
- 準確度 70-80%
- 誤觸發率較高
- 雖然有 ML 訓練文檔，但**尚未實際部署模型**

**建議實現**：
```c
// 使用 Edge Impulse 訓練的模型
#include "edge-impulse-sdk/classifier/ei_run_classifier.h"

bool detect_keyword_ml(int16_t *audio, size_t length) {
    signal_t signal;
    signal.total_length = length;
    signal.get_data = &get_audio_signal_data;
    
    ei_impulse_result_t result;
    run_classifier(&signal, &result, false);
    
    // 檢查 "Hi ESP" 類別的置信度
    if (result.classification[0].value > 0.8) {
        return true;
    }
    return false;
}
```

**優點**：
- 準確度提升到 95%+
- 大幅減少誤觸發
- 可以添加多個喚醒詞
- 離線運行，無需網絡

**實現難度**：中等
**預計時間**：4-6 小時（包括訓練）

**資源**：
- [Edge Impulse](https://www.edgeimpulse.com/)
- [ESP32 範例](https://docs.edgeimpulse.com/docs/deployment/running-your-impulse-esp32)

---

### 3. 本地命令識別 ⭐⭐⭐⭐

**現狀**：
- 所有語音都上傳到服務器
- 簡單命令也需要網絡

**建議實現**：
```c
// 本地識別簡單命令
typedef enum {
    CMD_NONE,
    CMD_TURN_ON,
    CMD_TURN_OFF,
    CMD_VOLUME_UP,
    CMD_VOLUME_DOWN,
    CMD_STOP
} local_command_t;

local_command_t detect_local_command(int16_t *audio, size_t length) {
    // 使用簡單的模板匹配或小型 ML 模型
    // 識別常用命令
    return CMD_NONE;
}

void handle_local_command(local_command_t cmd) {
    switch(cmd) {
        case CMD_TURN_ON:
            gpio_set_level(LED_PIN, 1);
            play_response("已開啟");
            break;
        case CMD_TURN_OFF:
            gpio_set_level(LED_PIN, 0);
            play_response("已關閉");
            break;
        // ...
    }
}
```

**優點**：
- 快速響應（無網絡延遲）
- 節省流量和服務器成本
- 離線也能使用基本功能
- 隱私保護（敏感命令不上傳）

**實現難度**：中等
**預計時間**：3-4 小時

---

### 4. 多輪對話支持 ⭐⭐⭐⭐

**現狀**：
- 每次對話都是獨立的
- 無法進行連續對話

**建議實現**：
```c
// 對話上下文管理
typedef struct {
    char session_id[64];
    int turn_count;
    time_t last_interaction;
    bool in_conversation;
} conversation_context_t;

conversation_context_t conv_ctx = {0};

void start_conversation(void) {
    // 生成 session ID
    snprintf(conv_ctx.session_id, sizeof(conv_ctx.session_id), 
             "sess_%ld", time(NULL));
    conv_ctx.in_conversation = true;
    conv_ctx.turn_count = 0;
    
    ESP_LOGI(TAG, "🗣️ 開始對話: %s", conv_ctx.session_id);
}

void end_conversation(void) {
    conv_ctx.in_conversation = false;
    ESP_LOGI(TAG, "👋 結束對話");
}

// 在上傳時附加 session_id
esp_err_t upload_with_context(const char* url, 
                              const int16_t* audio,
                              size_t length) {
    // 添加 X-Session-ID header
    esp_http_client_set_header(client, "X-Session-ID", conv_ctx.session_id);
    // ...
}
```

**服務器端需要**：
- 保存對話歷史
- 根據 session_id 提供上下文相關回覆

**優點**：
- 更自然的對話體驗
- 可以進行複雜的多輪交互
- 支持追問和澄清

**實現難度**：中等
**預計時間**：2-3 小時（ESP32 端）

---

### 5. 視覺反饋（LED 指示） ⭐⭐⭐

**現狀**：
- 只有串口日誌
- 用戶不知道系統狀態

**建議實現**：
```c
// LED 狀態指示
#define LED_PIN         GPIO_NUM_2
#define LED_LISTENING   0  // 藍色：監聽中
#define LED_PROCESSING  1  // 黃色：處理中
#define LED_SPEAKING    2  // 綠色：播放回覆
#define LED_ERROR       3  // 紅色：錯誤

void led_init(void) {
    gpio_set_direction(LED_PIN, GPIO_MODE_OUTPUT);
}

void led_set_state(int state) {
    switch(state) {
        case LED_LISTENING:
            // 慢速閃爍
            break;
        case LED_PROCESSING:
            // 快速閃爍
            break;
        case LED_SPEAKING:
            // 常亮
            break;
        case LED_ERROR:
            // 快速閃爍 3 次
            break;
    }
}

// 或使用 WS2812B RGB LED 顯示更豐富的狀態
```

**優點**：
- 直觀的狀態反饋
- 改善用戶體驗
- 調試更容易

**實現難度**：簡單
**預計時間**：1 小時

---

## 🚀 中優先級改進

### 6. 音量控制和自動增益 ⭐⭐⭐

**現狀**：
- 已有基本的 AGC
- 但沒有用戶可調的音量控制

**建議實現**：
```c
// 可調音量
typedef struct {
    float mic_gain;      // 麥克風增益 (0.5 - 4.0)
    float speaker_volume; // 喇叭音量 (0.0 - 1.0)
    bool agc_enabled;    // 自動增益控制
} audio_settings_t;

audio_settings_t audio_cfg = {
    .mic_gain = 2.0,
    .speaker_volume = 0.7,
    .agc_enabled = true
};

// 保存到 NVS
void save_audio_settings(void) {
    nvs_handle_t nvs;
    nvs_open("audio", NVS_READWRITE, &nvs);
    nvs_set_blob(nvs, "settings", &audio_cfg, sizeof(audio_cfg));
    nvs_commit(nvs);
    nvs_close(nvs);
}

// 語音命令調整音量
// "音量調大" -> mic_gain += 0.5
// "音量調小" -> mic_gain -= 0.5
```

**優點**：
- 適應不同環境
- 用戶可自定義
- 持久化設置

**實現難度**：簡單
**預計時間**：2 小時

---

### 7. 喚醒詞自定義 ⭐⭐⭐

**現狀**：
- 固定使用 "Hi ESP"
- 無法更改

**建議實現**：
```c
// 支持多個喚醒詞
typedef struct {
    char keyword[32];
    bool enabled;
    float threshold;
} wakeword_t;

wakeword_t wakewords[] = {
    {"Hi ESP", true, 0.8},
    {"Hey Assistant", true, 0.8},
    {"小助手", true, 0.8}
};

// 通過 Web 界面或語音命令配置
// "更改喚醒詞為小助手"
```

**優點**：
- 個性化體驗
- 支持多語言
- 避免與其他設備衝突

**實現難度**：中等（需要重新訓練模型）
**預計時間**：4-6 小時

---

### 8. 省電模式 ⭐⭐⭐

**現狀**：
- 持續運行，功耗較高
- 不適合電池供電

**建議實現**：
```c
// 智能省電
typedef enum {
    POWER_ACTIVE,      // 活躍模式
    POWER_IDLE,        // 空閒模式（降低採樣率）
    POWER_SLEEP        // 睡眠模式（只檢測喚醒詞）
} power_mode_t;

void enter_idle_mode(void) {
    // 降低 CPU 頻率
    esp_pm_config_esp32s3_t pm_config = {
        .max_freq_mhz = 80,
        .min_freq_mhz = 40,
    };
    esp_pm_configure(&pm_config);
    
    // 降低採樣率
    i2s_set_sample_rates(I2S_NUM, 8000);
    
    ESP_LOGI(TAG, "💤 進入省電模式");
}

void enter_active_mode(void) {
    // 恢復正常頻率
    esp_pm_config_esp32s3_t pm_config = {
        .max_freq_mhz = 240,
        .min_freq_mhz = 80,
    };
    esp_pm_configure(&pm_config);
    
    // 恢復採樣率
    i2s_set_sample_rates(I2S_NUM, 16000);
    
    ESP_LOGI(TAG, "⚡ 進入活躍模式");
}

// 無活動 30 秒後自動進入省電模式
```

**優點**：
- 延長電池壽命
- 降低發熱
- 環保節能

**實現難度**：中等
**預計時間**：3-4 小時

---

### 9. OTA 更新 ⭐⭐⭐

**現狀**：
- 需要 USB 連接更新
- 不方便遠程部署

**建議實現**：
```c
#include "esp_ota_ops.h"
#include "esp_https_ota.h"

void check_for_updates(void) {
    const char* update_url = "https://your-server.com/firmware/latest.bin";
    
    esp_http_client_config_t config = {
        .url = update_url,
        .cert_pem = server_cert_pem,
    };
    
    esp_err_t ret = esp_https_ota(&config);
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "✅ 更新成功，重啟中...");
        esp_restart();
    }
}

// 定期檢查更新（每天一次）
// 或通過語音命令 "檢查更新"
```

**優點**：
- 遠程更新固件
- 快速修復 bug
- 添加新功能

**實現難度**：中等
**預計時間**：2-3 小時

---

## 💡 低優先級改進（進階功能）

### 10. Web 配置界面 ⭐⭐

**建議實現**：
```c
// 啟動 HTTP 服務器
#include "esp_http_server.h"

httpd_handle_t start_webserver(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;
    
    if (httpd_start(&server, &config) == ESP_OK) {
        // 註冊處理器
        httpd_register_uri_handler(server, &wifi_config_uri);
        httpd_register_uri_handler(server, &audio_settings_uri);
        httpd_register_uri_handler(server, &system_info_uri);
    }
    return server;
}

// 訪問 http://192.168.x.x 配置設備
```

**功能**：
- WiFi 配置
- 音頻設置
- 喚醒詞管理
- 系統信息
- 日誌查看

**實現難度**：中高
**預計時間**：6-8 小時

---

### 11. 多設備協同 ⭐⭐

**建議實現**：
```c
// ESP-NOW 或 MQTT 通信
#include "esp_now.h"

typedef struct {
    uint8_t device_id[6];
    char device_name[32];
    bool is_master;
} device_info_t;

// 主設備處理語音，從設備播放回覆
// 實現全屋語音助手
```

**優點**：
- 多房間覆蓋
- 立體聲播放
- 分布式處理

**實現難度**：高
**預計時間**：8-10 小時

---

### 12. 情境模式 ⭐⭐

**建議實現**：
```c
typedef enum {
    MODE_NORMAL,      // 正常模式
    MODE_QUIET,       // 安靜模式（降低音量）
    MODE_MEETING,     // 會議模式（只記錄不回覆）
    MODE_SLEEP,       // 睡眠模式（只響應緊急命令）
    MODE_PARTY        // 派對模式（音樂控制）
} scene_mode_t;

void set_scene_mode(scene_mode_t mode) {
    switch(mode) {
        case MODE_QUIET:
            audio_cfg.speaker_volume = 0.3;
            audio_cfg.mic_gain = 1.5;
            break;
        case MODE_MEETING:
            enable_recording_only();
            break;
        // ...
    }
}

// 語音命令切換模式
// "進入安靜模式"
// "開始會議模式"
```

**實現難度**：中等
**預計時間**：3-4 小時

---

### 13. 語音備忘錄 ⭐⭐

**建議實現**：
```c
// 快速錄音備忘
void start_voice_memo(void) {
    ESP_LOGI(TAG, "🎙️ 開始錄音備忘...");
    
    // 錄音直到檢測到靜音或達到最大時長
    // 保存到 SD 卡
    // 可選：上傳到雲端並轉文字
}

// 語音命令
// "記錄備忘" -> 開始錄音
// "停止" -> 結束錄音
// "播放最後一條備忘" -> 播放
```

**實現難度**：簡單
**預計時間**：2 小時

---

### 14. 智能家居控制 ⭐⭐⭐

**建議實現**：
```c
// 集成 Home Assistant / MQTT
#include "mqtt_client.h"

void control_smart_device(const char* device, const char* action) {
    char topic[128];
    snprintf(topic, sizeof(topic), "homeassistant/%s/set", device);
    
    esp_mqtt_client_publish(mqtt_client, topic, action, 0, 1, 0);
    
    ESP_LOGI(TAG, "🏠 控制設備: %s -> %s", device, action);
}

// 語音命令
// "打開客廳燈" -> control_smart_device("light_living", "ON")
// "設置溫度為 25 度" -> control_smart_device("ac", "25")
```

**實現難度**：中等
**預計時間**：4-6 小時

---

### 15. 語音識別緩存 ⭐⭐

**建議實現**：
```c
// 緩存常見問題的回覆
typedef struct {
    char question_hash[32];
    char cached_response[512];
    time_t timestamp;
} cache_entry_t;

#define CACHE_SIZE 20
cache_entry_t response_cache[CACHE_SIZE];

bool check_cache(const char* audio_hash, char* response) {
    for (int i = 0; i < CACHE_SIZE; i++) {
        if (strcmp(response_cache[i].question_hash, audio_hash) == 0) {
            // 檢查是否過期（24 小時）
            if (time(NULL) - response_cache[i].timestamp < 86400) {
                strcpy(response, response_cache[i].cached_response);
                return true;
            }
        }
    }
    return false;
}
```

**優點**：
- 快速響應常見問題
- 節省 API 調用
- 離線也能回答部分問題

**實現難度**：中等
**預計時間**：3 小時

---

## 📊 優先級總結

### 立即實現（1-2 週）
1. ✅ 音頻播放功能（完整對話體驗）
2. ✅ LED 狀態指示（用戶反饋）
3. ✅ 音量控制（用戶體驗）

### 短期實現（1 個月）
4. ✅ Edge Impulse 喚醒詞（提升準確度）
5. ✅ 本地命令識別（快速響應）
6. ✅ 多輪對話支持（自然交互）

### 中期實現（2-3 個月）
7. ✅ 省電模式（電池供電）
8. ✅ OTA 更新（遠程維護）
9. ✅ Web 配置界面（易用性）

### 長期實現（3+ 個月）
10. ✅ 智能家居控制
11. ✅ 多設備協同
12. ✅ 情境模式

---

## 🛠️ 實現建議

### 開發順序
```
第 1 週：音頻播放 + LED 指示
第 2 週：音量控制 + 測試
第 3-4 週：Edge Impulse 訓練和集成
第 5-6 週：本地命令識別
第 7-8 週：多輪對話支持
```

### 測試策略
1. 每個功能獨立測試
2. 集成測試
3. 長時間穩定性測試
4. 用戶體驗測試

### 文檔更新
- 每個新功能添加到 README.md
- 更新 HARDWARE_SETUP.md（如果有新硬件）
- 更新 TROUBLESHOOTING.md（新的常見問題）
- 更新 CHANGELOG.md

---

## 💬 需要討論的問題

1. **音頻輸出硬件**：你有 I2S DAC 或喇叭模組嗎？
2. **功能優先級**：你最想要哪些功能？
3. **使用場景**：主要用於什麼場景？（家庭、辦公、車載？）
4. **預算**：是否願意添加額外硬件？（LED、喇叭、按鈕等）

---

## 📚 相關資源

### 音頻播放
- [ESP32 I2S 音頻輸出](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/i2s.html)
- [MAX98357A I2S DAC](https://www.adafruit.com/product/3006)

### Edge Impulse
- [官方文檔](https://docs.edgeimpulse.com/)
- [ESP32 部署指南](https://docs.edgeimpulse.com/docs/deployment/running-your-impulse-esp32)

### 智能家居
- [Home Assistant](https://www.home-assistant.io/)
- [ESP32 MQTT](https://github.com/espressif/esp-mqtt)

---

**最後更新**：2025-11-16
