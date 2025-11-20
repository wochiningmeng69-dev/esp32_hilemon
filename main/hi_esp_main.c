/*
 * Hi ESP 語音喚醒範例
 * 基於xiaozhi-replica專案的語音喚醒功能
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "driver/i2s.h"
#include "driver/gpio.h"

static const char *TAG = "HI_ESP";

// 音頻配置
#define SAMPLE_RATE     16000
#define I2S_NUM         I2S_NUM_0
#define I2S_BCK_IO      GPIO_NUM_26
#define I2S_WS_IO       GPIO_NUM_25
#define I2S_DO_IO       GPIO_NUM_22
#define I2S_DI_IO       GPIO_NUM_23

// 緩衝區大小
#define BUFFER_SIZE     1024
#define DETECTION_WINDOW 8000  // 0.5秒的音頻數據

// 簡單的語音檢測閾值
#define VOLUME_THRESHOLD 1000
#define SILENCE_THRESHOLD 500

// 狀態定義
typedef enum {
    STATE_LISTENING,
    STATE_DETECTED,
    STATE_PROCESSING
} detection_state_t;

static detection_state_t current_state = STATE_LISTENING;
static int16_t audio_buffer[BUFFER_SIZE];
static int detection_counter = 0;

// I2S配置
static void i2s_init(void) {
    i2s_config_t i2s_config = {
        .mode = I2S_MODE_MASTER | I2S_MODE_RX,
        .sample_rate = SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = I2S_COMM_FORMAT_STAND_I2S,
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL2,
        .dma_buf_count = 4,
        .dma_buf_len = BUFFER_SIZE,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };

    i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_BCK_IO,
        .ws_io_num = I2S_WS_IO,
        .data_out_num = I2S_DO_IO,
        .data_in_num = I2S_DI_IO
    };

    ESP_ERROR_CHECK(i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL));
    ESP_ERROR_CHECK(i2s_set_pin(I2S_NUM, &pin_config));
    ESP_ERROR_CHECK(i2s_zero_dma_buffer(I2S_NUM));
}

// 計算音頻能量
static int calculate_energy(int16_t *buffer, int length) {
    long long energy = 0;
    for (int i = 0; i < length; i++) {
        energy += (long long)buffer[i] * buffer[i];
    }
    return (int)(energy / length);
}

// 簡單的語音活動檢測
static bool detect_voice_activity(int16_t *buffer, int length) {
    int energy = calculate_energy(buffer, length);
    return energy > VOLUME_THRESHOLD;
}

// 簡化的"Hi ESP"檢測
// 實際應用中應該使用更複雜的語音識別算法
static bool detect_hi_esp_pattern(int16_t *buffer, int length) {
    // 這是一個非常簡化的檢測方法
    // 檢測兩個音節的模式：短暫的聲音 -> 短暫停頓 -> 較長的聲音
    
    int segment_size = length / 4;
    int energy1 = calculate_energy(buffer, segment_size);
    int energy2 = calculate_energy(buffer + segment_size, segment_size);
    int energy3 = calculate_energy(buffer + 2 * segment_size, segment_size);
    int energy4 = calculate_energy(buffer + 3 * segment_size, segment_size);
    
    // 檢測模式：高-低-高-中等 (Hi - 停頓 - ESP)
    bool pattern_match = (energy1 > VOLUME_THRESHOLD) &&
                        (energy2 < SILENCE_THRESHOLD) &&
                        (energy3 > VOLUME_THRESHOLD) &&
                        (energy4 > SILENCE_THRESHOLD);
    
    if (pattern_match) {
        ESP_LOGI(TAG, "能量模式: %d-%d-%d-%d", energy1, energy2, energy3, energy4);
    }
    
    return pattern_match;
}

// 語音檢測任務
static void voice_detection_task(void *pvParameters) {
    size_t bytes_read;
    int16_t detection_buffer[DETECTION_WINDOW];
    int buffer_index = 0;
    
    ESP_LOGI(TAG, "語音檢測任務啟動，等待 'Hi ESP' 喚醒詞...");
    
    while (1) {
        // 讀取音頻數據
        esp_err_t ret = i2s_read(I2S_NUM, audio_buffer, sizeof(audio_buffer), &bytes_read, portMAX_DELAY);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "I2S讀取錯誤: %s", esp_err_to_name(ret));
            continue;
        }
        
        int samples_read = bytes_read / sizeof(int16_t);
        
        switch (current_state) {
            case STATE_LISTENING:
                // 檢測語音活動
                if (detect_voice_activity(audio_buffer, samples_read)) {
                    ESP_LOGI(TAG, "檢測到語音活動，開始錄音...");
                    current_state = STATE_DETECTED;
                    buffer_index = 0;
                    detection_counter = 0;
                }
                break;
                
            case STATE_DETECTED:
                // 收集音頻數據進行分析
                for (int i = 0; i < samples_read && buffer_index < DETECTION_WINDOW; i++) {
                    detection_buffer[buffer_index++] = audio_buffer[i];
                }
                
                detection_counter++;
                
                // 如果收集了足夠的數據或超時
                if (buffer_index >= DETECTION_WINDOW || detection_counter > 50) {
                    current_state = STATE_PROCESSING;
                }
                break;
                
            case STATE_PROCESSING:
                // 分析收集的音頻數據
                if (detect_hi_esp_pattern(detection_buffer, buffer_index)) {
                    ESP_LOGI(TAG, "🎉 檢測到 'Hi ESP' 喚醒詞！");
                    printf("Hi ESP\n");  // 在串口輸出
                    
                    // 可以在這裡添加其他響應動作
                    // 例如：點亮LED、播放回應音效等
                    
                    // 短暫延遲避免重複檢測
                    vTaskDelay(pdMS_TO_TICKS(2000));
                } else {
                    ESP_LOGD(TAG, "未檢測到喚醒詞模式");
                }
                
                // 重置狀態
                current_state = STATE_LISTENING;
                buffer_index = 0;
                detection_counter = 0;
                break;
        }
        
        // 短暫延遲
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

// 狀態監控任務
static void status_monitor_task(void *pvParameters) {
    while (1) {
        ESP_LOGI(TAG, "系統狀態: %s", 
                current_state == STATE_LISTENING ? "監聽中" :
                current_state == STATE_DETECTED ? "檢測中" : "處理中");
        
        vTaskDelay(pdMS_TO_TICKS(5000));  // 每5秒輸出一次狀態
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Hi ESP 語音喚醒系統啟動");
    ESP_LOGI(TAG, "說出 'Hi ESP' 來觸發檢測");
    
    // 初始化I2S
    i2s_init();
    
    // 創建語音檢測任務
    xTaskCreatePinnedToCore(
        voice_detection_task,
        "voice_detection",
        4096,
        NULL,
        5,
        NULL,
        1
    );
    
    // 創建狀態監控任務
    xTaskCreatePinnedToCore(
        status_monitor_task,
        "status_monitor",
        2048,
        NULL,
        3,
        NULL,
        0
    );
    
    ESP_LOGI(TAG, "所有任務已啟動，系統準備就緒");
}