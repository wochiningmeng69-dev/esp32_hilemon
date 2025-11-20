/*
 * Hi ESP 關鍵詞檢測 + SD 卡保存 + 服務器上傳
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s.h"
#include "esp_log.h"
#include "esp_system.h"
#include "nvs_flash.h"
#include "wifi_manager.h"
#include "audio_upload.h"
#include "sd_card_manager.h"

static const char *TAG = "HI_ESP_SD";

// WiFi 配置
#define WIFI_SSID       "dlink-6A08"
#define WIFI_PASSWORD   "0952976105"

// 服務器配置
#define SERVER_URL      "https://nonargentiferous-fattily-robbin.ngrok-free.dev/esp32/audio"
#define API_KEY         "lemongai"

// INMP441 I2S 配置
#define I2S_NUM                 I2S_NUM_0
#define I2S_SAMPLE_RATE         16000
#define I2S_BCK_PIN             39
#define I2S_WS_PIN              38
#define I2S_DATA_PIN            37

// 音頻配置
#define AUDIO_BUFFER_SIZE       1024
#define RECORD_TIME_MS          3000    // 3 秒（SD 卡有足夠空間）
#define TOTAL_SAMPLES           (I2S_SAMPLE_RATE * RECORD_TIME_MS / 1000)

// 語音檢測配置
#define KEYWORD_WINDOW_MS       500
#define KEYWORD_SAMPLES         (I2S_SAMPLE_RATE * KEYWORD_WINDOW_MS / 1000)
#define ENERGY_THRESHOLD        500000

// 初始化 INMP441
static esp_err_t init_inmp441(void) {
    ESP_LOGI(TAG, "初始化 INMP441...");
    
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
    
    ESP_LOGI(TAG, "✅ INMP441 初始化成功");
    return ESP_OK;
}

// 計算能量
static float calculate_energy(int16_t *buffer, int length) {
    float energy = 0.0;
    for (int i = 0; i < length; i++) {
        energy += (float)(buffer[i] * buffer[i]);
    }
    return energy / length;
}

// 檢測語音
static bool detect_voice(int16_t *buffer, int length) {
    float energy = calculate_energy(buffer, length);
    
    static int log_counter = 0;
    if (log_counter++ % 10 == 0) {
        ESP_LOGI(TAG, "📊 能量: %.0f", energy);
    }
    
    return (energy > ENERGY_THRESHOLD);
}

// 生成文件名（帶時間戳）
static void generate_filename(char* filename, size_t max_len) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    snprintf(filename, max_len, "audio_%ld.wav", tv.tv_sec);
}

// 錄音、保存並上傳
static void record_save_and_upload(void) {
    ESP_LOGI(TAG, "🎙️  開始錄音 %d 秒...", RECORD_TIME_MS / 1000);
    
    // 分配音頻緩衝區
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
            
            if (samples_recorded % (I2S_SAMPLE_RATE / 2) == 0) {
                ESP_LOGI(TAG, "錄音進度: %d%%", 
                        (samples_recorded * 100) / TOTAL_SAMPLES);
            }
        }
    }
    
    free(temp_buffer);
    ESP_LOGI(TAG, "✅ 錄音完成: %zu 樣本", samples_recorded);
    
    // 生成文件名
    char filename[64];
    generate_filename(filename, sizeof(filename));
    
    // 保存到 SD 卡
    if (sd_is_mounted()) {
        ESP_LOGI(TAG, "💾 保存到 SD 卡...");
        esp_err_t ret = sd_save_audio_wav(filename, audio_data, samples_recorded, 
                                          I2S_SAMPLE_RATE);
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "✅ SD 卡保存成功");
        } else {
            ESP_LOGE(TAG, "❌ SD 卡保存失敗");
        }
    } else {
        ESP_LOGW(TAG, "⚠️  SD 卡未掛載，跳過保存");
    }
    
    // 上傳到服務器
    if (wifi_is_connected()) {
        ESP_LOGI(TAG, "📤 上傳到服務器...");
        esp_err_t ret = upload_audio_json(SERVER_URL, API_KEY, 
                                          audio_data, samples_recorded, 
                                          I2S_SAMPLE_RATE);
        if (ret == ESP_OK) {
            ESP_LOGI(TAG, "✅ 服務器上傳成功");
        } else {
            ESP_LOGE(TAG, "❌ 服務器上傳失敗");
        }
    } else {
        ESP_LOGW(TAG, "⚠️  WiFi 未連接，跳過上傳");
    }
    
    free(audio_data);
}

// 語音檢測任務
static void voice_detection_task(void *pvParameters) {
    int16_t *buffer = (int16_t*)malloc(KEYWORD_SAMPLES * sizeof(int16_t));
    if (!buffer) {
        ESP_LOGE(TAG, "❌ 無法分配檢測緩衝區");
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "🎤 開始監聽語音...");
    ESP_LOGI(TAG, "💡 請對著麥克風說話來觸發錄音");
    
    size_t bytes_read;
    int cooldown = 0;
    int consecutive_voice = 0;
    
    while (1) {
        esp_err_t ret = i2s_read(I2S_NUM, buffer, 
                                 KEYWORD_SAMPLES * sizeof(int16_t), 
                                 &bytes_read, pdMS_TO_TICKS(100));
        
        if (ret == ESP_OK && bytes_read > 0) {
            int samples = bytes_read / sizeof(int16_t);
            
            if (cooldown > 0) {
                cooldown--;
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
            
            if (detect_voice(buffer, samples)) {
                consecutive_voice++;
                
                if (consecutive_voice >= 3) {
                    ESP_LOGI(TAG, "🔊 檢測到語音！");
                    
                    record_save_and_upload();
                    
                    consecutive_voice = 0;
                    cooldown = 30;
                    
                    ESP_LOGI(TAG, "🔄 繼續監聽...");
                    
                    // 列出 SD 卡文件
                    if (sd_is_mounted()) {
                        sd_list_files();
                    }
                }
            } else {
                consecutive_voice = 0;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "🚀 Hi ESP SD 卡版本");
    ESP_LOGI(TAG, "========================================");
    
    // 初始化 NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 初始化 SD 卡
    ESP_LOGI(TAG, "💾 初始化 SD 卡...");
    ret = sd_card_init();
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "⚠️  SD 卡初始化失敗，將只上傳到服務器");
    }
    
    // 初始化 WiFi
    ESP_LOGI(TAG, "📡 初始化 WiFi...");
    ret = wifi_init_sta(WIFI_SSID, WIFI_PASSWORD);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "⚠️  WiFi 連接失敗，將只保存到 SD 卡");
    }
    
    // 初始化 INMP441
    ESP_LOGI(TAG, "🎤 初始化 INMP441...");
    ret = init_inmp441();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ INMP441 初始化失敗");
        return;
    }
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "✅ 系統初始化完成");
    ESP_LOGI(TAG, "📌 功能:");
    ESP_LOGI(TAG, "   ✓ 語音檢測");
    ESP_LOGI(TAG, "   ✓ SD 卡保存 (WAV 格式)");
    ESP_LOGI(TAG, "   ✓ 服務器上傳");
    ESP_LOGI(TAG, "");
    
    // 創建語音檢測任務
    xTaskCreate(voice_detection_task, "voice_detect", 8192, NULL, 5, NULL);
}
