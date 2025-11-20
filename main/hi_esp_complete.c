/*
 * Hi ESP 完整系統 - INMP441 + WiFi + 服務器上傳
 * 使用內部 RAM (無 PSRAM)
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "nvs_flash.h"
#include "wifi_manager.h"
#include "audio_upload.h"

static const char *TAG = "HI_ESP_COMPLETE";

// WiFi 配置 - 請修改為你的 WiFi
#define WIFI_SSID       "YOUR_WIFI_SSID"
#define WIFI_PASSWORD   "YOUR_WIFI_PASSWORD"

// 服務器配置
#define SERVER_URL      "YOUR_SERVER_URL"
#define API_KEY         "YOUR_API_KEY"

// INMP441 I2S 配置
#define I2S_NUM                 I2S_NUM_0
#define I2S_SAMPLE_RATE         16000
#define I2S_BCK_PIN             GPIO_NUM_39
#define I2S_WS_PIN              GPIO_NUM_38
#define I2S_DATA_PIN            GPIO_NUM_37

// 音頻緩衝配置（優化為使用內部 RAM）
#define AUDIO_BUFFER_SIZE       2048    // 2KB 緩衝區（內部 RAM 友好）
#define RECORD_TIME_MS          3000    // 錄音 3 秒
#define TOTAL_SAMPLES           (I2S_SAMPLE_RATE * RECORD_TIME_MS / 1000)

// 語音檢測閾值
#define VOICE_THRESHOLD         5000    // 根據實際環境調整

// 初始化 INMP441
static esp_err_t init_inmp441(void) {
    ESP_LOGI(TAG, "初始化 INMP441 麥克風...");
    
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = I2S_SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 4,
        .dma_buf_len = 512,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_BCK_PIN,
        .ws_io_num = I2S_WS_PIN,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = I2S_DATA_PIN
    };

    esp_err_t ret = i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S 驅動安裝失敗: %s", esp_err_to_name(ret));
        return ret;
    }

    ret = i2s_set_pin(I2S_NUM, &pin_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S 引腳配置失敗: %s", esp_err_to_name(ret));
        return ret;
    }

    i2s_zero_dma_buffer(I2S_NUM);
    ESP_LOGI(TAG, "✅ INMP441 初始化成功");
    return ESP_OK;
}

// 計算音頻能量
static float calculate_energy(int16_t *buffer, int length) {
    float energy = 0.0;
    for (int i = 0; i < length; i++) {
        energy += (float)(buffer[i] * buffer[i]);
    }
    return energy / length;
}

// 錄音並上傳
static void record_and_upload(void) {
    ESP_LOGI(TAG, "🎙️  開始錄音 %d 秒...", RECORD_TIME_MS / 1000);
    
    // 分配音頻緩衝區（使用內部 RAM）
    int16_t *audio_data = (int16_t*)malloc(TOTAL_SAMPLES * sizeof(int16_t));
    if (!audio_data) {
        ESP_LOGE(TAG, "❌ 無法分配音頻緩衝區");
        return;
    }
    
    int16_t *temp_buffer = (int16_t*)malloc(AUDIO_BUFFER_SIZE);
    if (!temp_buffer) {
        free(audio_data);
        ESP_LOGE(TAG, "❌ 無法分配臨時緩衝區");
        return;
    }
    
    // 錄音
    size_t samples_recorded = 0;
    size_t bytes_read;
    
    while (samples_recorded < TOTAL_SAMPLES) {
        esp_err_t ret = i2s_read(I2S_NUM, temp_buffer, AUDIO_BUFFER_SIZE, 
                                 &bytes_read, pdMS_TO_TICKS(1000));
        
        if (ret == ESP_OK && bytes_read > 0) {
            size_t samples_read = bytes_read / sizeof(int16_t);
            size_t samples_to_copy = (samples_recorded + samples_read > TOTAL_SAMPLES) ?
                                     (TOTAL_SAMPLES - samples_recorded) : samples_read;
            
            memcpy(&audio_data[samples_recorded], temp_buffer, 
                   samples_to_copy * sizeof(int16_t));
            samples_recorded += samples_to_copy;
            
            // 顯示進度
            if (samples_recorded % (I2S_SAMPLE_RATE / 2) == 0) {
                ESP_LOGI(TAG, "錄音進度: %d%%", 
                        (samples_recorded * 100) / TOTAL_SAMPLES);
            }
        }
    }
    
    free(temp_buffer);
    ESP_LOGI(TAG, "✅ 錄音完成: %d 樣本", samples_recorded);
    
    // 計算音頻能量
    float energy = calculate_energy(audio_data, samples_recorded);
    ESP_LOGI(TAG, "音頻能量: %.0f", energy);
    
    // 檢查 WiFi 連接
    if (!wifi_is_connected()) {
        ESP_LOGW(TAG, "⚠️  WiFi 未連接，無法上傳");
        free(audio_data);
        return;
    }
    
    // 上傳到服務器
    ESP_LOGI(TAG, "📤 上傳音頻到服務器...");
    esp_err_t ret = upload_audio_json(SERVER_URL, API_KEY, 
                                      audio_data, samples_recorded, 
                                      I2S_SAMPLE_RATE);
    
    if (ret == ESP_OK) {
        ESP_LOGI(TAG, "✅ 音頻上傳成功");
    } else {
        ESP_LOGE(TAG, "❌ 音頻上傳失敗");
    }
    
    free(audio_data);
}

// 語音檢測任務
static void voice_detection_task(void *pvParameters) {
    int16_t *buffer = (int16_t*)malloc(AUDIO_BUFFER_SIZE);
    if (!buffer) {
        ESP_LOGE(TAG, "❌ 無法分配檢測緩衝區");
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "🎤 開始監聽 'Hi ESP'...");
    
    size_t bytes_read;
    int voice_detected_count = 0;
    
    while (1) {
        esp_err_t ret = i2s_read(I2S_NUM, buffer, AUDIO_BUFFER_SIZE, 
                                 &bytes_read, pdMS_TO_TICKS(100));
        
        if (ret == ESP_OK && bytes_read > 0) {
            int samples = bytes_read / sizeof(int16_t);
            float energy = calculate_energy(buffer, samples);
            
            // 檢測語音活動
            if (energy > VOICE_THRESHOLD) {
                voice_detected_count++;
                
                // 連續檢測到語音
                if (voice_detected_count >= 5) {
                    ESP_LOGI(TAG, "🔊 檢測到語音！能量: %.0f", energy);
                    ESP_LOGI(TAG, "🎙️  觸發錄音...");
                    
                    // 錄音並上傳
                    record_and_upload();
                    
                    // 重置計數器
                    voice_detected_count = 0;
                    
                    // 等待 3 秒避免重複觸發
                    vTaskDelay(pdMS_TO_TICKS(3000));
                    ESP_LOGI(TAG, "🔄 繼續監聽...");
                }
            } else {
                // 重置計數器
                if (voice_detected_count > 0) {
                    voice_detected_count--;
                }
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "🚀 Hi ESP 完整系統啟動");
    ESP_LOGI(TAG, "========================================");
    
    // 顯示記憶體狀態
    ESP_LOGI(TAG, "💾 可用記憶體: %lu bytes", esp_get_free_heap_size());
    
    // 初始化 NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 初始化 WiFi
    ESP_LOGI(TAG, "📡 初始化 WiFi...");
    ret = wifi_init_sta(WIFI_SSID, WIFI_PASSWORD);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ WiFi 初始化失敗");
        return;
    }
    
    // 初始化 INMP441
    ESP_LOGI(TAG, "🎤 初始化 INMP441 麥克風...");
    ret = init_inmp441();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ INMP441 初始化失敗");
        return;
    }
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "✅ 系統初始化完成");
    ESP_LOGI(TAG, "📌 INMP441 接線:");
    ESP_LOGI(TAG, "   VDD → 3.3V");
    ESP_LOGI(TAG, "   GND → GND");
    ESP_LOGI(TAG, "   L/R → GND");
    ESP_LOGI(TAG, "   WS  → GPIO %d", I2S_WS_PIN);
    ESP_LOGI(TAG, "   SCK → GPIO %d", I2S_BCK_PIN);
    ESP_LOGI(TAG, "   SD  → GPIO %d", I2S_DATA_PIN);
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "🗣️  請對著麥克風說話來觸發錄音");
    ESP_LOGI(TAG, "📤 錄音後會自動上傳到服務器");
    
    // 創建語音檢測任務
    xTaskCreate(voice_detection_task, "voice_detect", 8192, NULL, 5, NULL);
}
