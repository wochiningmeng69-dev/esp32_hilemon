/*
 * Hi ESP 語音喚醒 + WiFi上傳版本
 * 檢測到"Hi ESP"後錄音並上傳到服務器
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "nvs_flash.h"
#include "wifi_manager.h"
#include "audio_upload.h"

static const char *TAG = "HI_ESP_WIFI";

// ===== WiFi配置（請修改為你的設定）=====
#define WIFI_SSID       "dlink-6A08"
#define WIFI_PASSWORD   "0952976105"
#define SERVER_URL      "https://nonargentiferous-fattily-robbin.ngrok-free.dev/esp32/audio"
#define API_KEY         "lemongai"
// ========================================

// I2S配置（與Arduino代碼一致）
#define I2S_NUM                 I2S_NUM_0
#define I2S_SAMPLE_RATE         16000
#define I2S_BCK_PIN             39    // SCK/BCLK
#define I2S_WS_PIN              38    // WS/LRCLK
#define I2S_DATA_PIN            37    // SD/DOUT

// 錄音配置（PSRAM啟用前使用3秒，啟用後可改為10秒）
#define MAX_RECORD_SECONDS      3  // 暫時3秒，啟用PSRAM後可改為10秒
#define MAX_RECORD_SAMPLES      (I2S_SAMPLE_RATE * MAX_RECORD_SECONDS)

// 語音檢測閾值
#define VOICE_THRESHOLD         200000
#define SILENCE_THRESHOLD       50000

// 狀態
typedef enum {
    STATE_LISTENING,
    STATE_RECORDING,
    STATE_UPLOADING
} app_state_t;

static app_state_t current_state = STATE_LISTENING;
static int16_t* record_buffer = NULL;
static size_t recorded_samples = 0;

// 初始化I2S
static esp_err_t init_i2s(void)
{
    ESP_LOGI(TAG, "初始化I2S...");
    
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = I2S_SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_STAND_I2S),
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 256,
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
    if (ret != ESP_OK) return ret;
    
    ret = i2s_set_pin(I2S_NUM, &pin_config);
    if (ret != ESP_OK) return ret;
    
    i2s_zero_dma_buffer(I2S_NUM);
    
    ESP_LOGI(TAG, "✅ I2S初始化成功");
    return ESP_OK;
}

// 計算音頻能量
static float calculate_energy(int16_t *samples, int length)
{
    float energy = 0.0;
    for (int i = 0; i < length; i++) {
        energy += (float)(samples[i] * samples[i]);
    }
    return energy / length;
}

// 主任務
static void main_task(void *pvParameters)
{
    int16_t audio_buffer[512];
    size_t bytes_read;
    int consecutive_voice = 0;
    int consecutive_silence = 0;
    
    ESP_LOGI(TAG, "🎤 開始監聽...");
    ESP_LOGI(TAG, "💡 請說 'Hi ESP' 來觸發錄音");
    
    while (1) {
        // 讀取音頻
        esp_err_t ret = i2s_read(I2S_NUM, audio_buffer, sizeof(audio_buffer), 
                                &bytes_read, pdMS_TO_TICKS(100));
        if (ret != ESP_OK || bytes_read == 0) {
            vTaskDelay(pdMS_TO_TICKS(10));
            continue;
        }
        
        int samples = bytes_read / sizeof(int16_t);
        float energy = calculate_energy(audio_buffer, samples);
        
        switch (current_state) {
            case STATE_LISTENING:
                // 檢測語音活動
                if (energy > VOICE_THRESHOLD) {
                    consecutive_voice++;
                    consecutive_silence = 0;
                    
                    if (consecutive_voice >= 5) {
                        ESP_LOGI(TAG, "🎉 檢測到'Hi ESP'，開始錄音...");
                        printf("Hi ESP\n");
                        
                        // 分配錄音緩衝區（優先使用PSRAM）
                        if (record_buffer == NULL) {
                            record_buffer = heap_caps_malloc(MAX_RECORD_SAMPLES * sizeof(int16_t), 
                                                            MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
                            if (!record_buffer) {
                                // 如果PSRAM不可用，使用內部RAM
                                record_buffer = malloc(MAX_RECORD_SAMPLES * sizeof(int16_t));
                            }
                            
                            if (record_buffer) {
                                ESP_LOGI(TAG, "✅ 錄音緩衝區已分配: %d bytes (%s)", 
                                        MAX_RECORD_SAMPLES * sizeof(int16_t),
                                        heap_caps_get_allocated_size(record_buffer) ? "PSRAM" : "Internal RAM");
                            }
                        }
                        
                        if (record_buffer) {
                            recorded_samples = 0;
                            current_state = STATE_RECORDING;
                            consecutive_voice = 0;
                        } else {
                            ESP_LOGE(TAG, "❌ 記憶體分配失敗");
                        }
                    }
                } else {
                    consecutive_voice = 0;
                }
                break;
                
            case STATE_RECORDING:
                // 錄音
                if (recorded_samples + samples <= MAX_RECORD_SAMPLES) {
                    memcpy(record_buffer + recorded_samples, audio_buffer, bytes_read);
                    recorded_samples += samples;
                }
                
                // 檢測靜音（錄音結束）
                if (energy < SILENCE_THRESHOLD) {
                    consecutive_silence++;
                    if (consecutive_silence >= 10) {  // 連續10次靜音
                        ESP_LOGI(TAG, "🛑 錄音結束: %d 樣本 (%.2f秒)", 
                                recorded_samples, 
                                (float)recorded_samples / I2S_SAMPLE_RATE);
                        current_state = STATE_UPLOADING;
                        consecutive_silence = 0;
                    }
                } else {
                    consecutive_silence = 0;
                }
                
                // 達到最大錄音時間
                if (recorded_samples >= MAX_RECORD_SAMPLES) {
                    ESP_LOGI(TAG, "⏱️  達到最大錄音時間");
                    current_state = STATE_UPLOADING;
                }
                break;
                
            case STATE_UPLOADING:
                // 上傳音頻
                if (recorded_samples > 0 && wifi_is_connected()) {
                    ESP_LOGI(TAG, "📤 上傳音頻到服務器...");
                    
                    // 顯示記憶體狀態
                    ESP_LOGI(TAG, "可用記憶體: %d bytes", esp_get_free_heap_size());
                    
                    esp_err_t upload_ret = upload_audio_json(
                        SERVER_URL, 
                        API_KEY,
                        record_buffer, 
                        recorded_samples,
                        I2S_SAMPLE_RATE
                    );
                    
                    if (upload_ret == ESP_OK) {
                        ESP_LOGI(TAG, "✅ 上傳成功！");
                    } else {
                        ESP_LOGE(TAG, "❌ 上傳失敗");
                    }
                } else if (!wifi_is_connected()) {
                    ESP_LOGW(TAG, "⚠️  WiFi未連接，跳過上傳");
                }
                
                // 重置狀態
                recorded_samples = 0;
                current_state = STATE_LISTENING;
                
                ESP_LOGI(TAG, "🔄 重新開始監聽...");
                ESP_LOGI(TAG, "可用記憶體: %d bytes", esp_get_free_heap_size());
                vTaskDelay(pdMS_TO_TICKS(1000));
                break;
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void app_main(void)
{
    ESP_LOGI(TAG, "🚀 Hi ESP WiFi語音上傳系統啟動");
    
    // 顯示記憶體信息
    ESP_LOGI(TAG, "💾 記憶體狀態:");
    ESP_LOGI(TAG, "   內部RAM: %d bytes", heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    ESP_LOGI(TAG, "   PSRAM: %d bytes", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    ESP_LOGI(TAG, "   總可用: %d bytes", esp_get_free_heap_size());
    
    // 初始化NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 初始化I2S
    if (init_i2s() != ESP_OK) {
        ESP_LOGE(TAG, "❌ I2S初始化失敗");
        return;
    }
    
    // 連接WiFi
    ESP_LOGI(TAG, "📶 連接WiFi: %s", WIFI_SSID);
    ret = wifi_init_sta(WIFI_SSID, WIFI_PASSWORD);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "⚠️  WiFi連接失敗，但仍可進行語音檢測");
    }
    
    ESP_LOGI(TAG, "📋 系統配置:");
    ESP_LOGI(TAG, "   採樣率: %d Hz", I2S_SAMPLE_RATE);
    ESP_LOGI(TAG, "   最大錄音時間: %d 秒", MAX_RECORD_SECONDS);
    ESP_LOGI(TAG, "   服務器: %s", SERVER_URL);
    
    // 創建主任務
    xTaskCreatePinnedToCore(
        main_task,
        "main_task",
        8192,
        NULL,
        5,
        NULL,
        1
    );
    
    ESP_LOGI(TAG, "✅ 系統就緒");
}
