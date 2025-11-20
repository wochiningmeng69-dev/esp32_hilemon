/*
 * INMP441 麥克風簡單測試 - 使用新 I2S 驅動
 * 用於確認麥克風是否正常工作
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s_std.h"
#include "esp_log.h"

static const char *TAG = "MIC_TEST";

// INMP441 配置
#define I2S_NUM                 I2S_NUM_0
#define I2S_SAMPLE_RATE         16000
#define I2S_BCK_PIN             GPIO_NUM_39
#define I2S_WS_PIN              GPIO_NUM_38
#define I2S_DATA_PIN            GPIO_NUM_37

#define BUFFER_SIZE             1024

static i2s_chan_handle_t rx_handle = NULL;

// 初始化 INMP441
static esp_err_t init_inmp441(void) {
    ESP_LOGI(TAG, "初始化 INMP441...");
    
    // I2S 通道配置
    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM, I2S_ROLE_MASTER);
    esp_err_t ret = i2s_new_channel(&chan_cfg, NULL, &rx_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "創建 I2S 通道失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    
    // I2S 標準配置
    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(I2S_SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = I2S_GPIO_UNUSED,
            .bclk = I2S_BCK_PIN,
            .ws = I2S_WS_PIN,
            .dout = I2S_GPIO_UNUSED,
            .din = I2S_DATA_PIN,
            .invert_flags = {
                .mclk_inv = false,
                .bclk_inv = false,
                .ws_inv = false,
            },
        },
    };
    
    ret = i2s_channel_init_std_mode(rx_handle, &std_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "初始化標準模式失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    
    ret = i2s_channel_enable(rx_handle);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "啟用通道失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    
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

// 測試任務
static void test_task(void *pvParameters) {
    int16_t *buffer = (int16_t*)malloc(BUFFER_SIZE);
    if (!buffer) {
        ESP_LOGE(TAG, "❌ 無法分配緩衝區");
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "🎤 開始測試麥克風...");
    ESP_LOGI(TAG, "💡 請對著麥克風說話或製造聲音");
    
    size_t bytes_read;
    int test_count = 0;
    
    while (1) {
        esp_err_t ret = i2s_channel_read(rx_handle, buffer, BUFFER_SIZE, 
                                         &bytes_read, pdMS_TO_TICKS(1000));
        
        if (ret == ESP_OK && bytes_read > 0) {
            int samples = bytes_read / sizeof(int16_t);
            float energy = calculate_energy(buffer, samples);
            
            // 計算統計信息
            int16_t min_val = 32767;
            int16_t max_val = -32768;
            int non_zero = 0;
            
            for (int i = 0; i < samples; i++) {
                if (buffer[i] != 0) non_zero++;
                if (buffer[i] < min_val) min_val = buffer[i];
                if (buffer[i] > max_val) max_val = buffer[i];
            }
            
            test_count++;
            ESP_LOGI(TAG, "📊 測試 #%d:", test_count);
            ESP_LOGI(TAG, "   讀取: %zu 字節, %d 樣本", bytes_read, samples);
            ESP_LOGI(TAG, "   能量: %.0f", energy);
            ESP_LOGI(TAG, "   範圍: %d ~ %d", min_val, max_val);
            ESP_LOGI(TAG, "   非零: %d/%d (%.1f%%)", non_zero, samples, 
                    (float)non_zero * 100.0 / samples);
            ESP_LOGI(TAG, "   前4樣本: %d, %d, %d, %d", 
                    buffer[0], buffer[1], buffer[2], buffer[3]);
            
            // 判斷狀態
            if (energy > 5000) {
                ESP_LOGI(TAG, "🔊 檢測到強音頻！");
            } else if (energy > 1000) {
                ESP_LOGI(TAG, "🔉 檢測到音頻");
            } else if (energy > 100) {
                ESP_LOGI(TAG, "🔈 檢測到微弱音頻");
            } else {
                ESP_LOGI(TAG, "🔇 靜音或無輸入");
            }
            ESP_LOGI(TAG, "---");
            
        } else {
            ESP_LOGE(TAG, "❌ I2S 讀取失敗: %s", esp_err_to_name(ret));
        }
        
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "🚀 INMP441 麥克風測試程序");
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "📌 INMP441 接線:");
    ESP_LOGI(TAG, "   VDD → 3.3V");
    ESP_LOGI(TAG, "   GND → GND");
    ESP_LOGI(TAG, "   L/R → GND");
    ESP_LOGI(TAG, "   WS  → GPIO %d", I2S_WS_PIN);
    ESP_LOGI(TAG, "   SCK → GPIO %d", I2S_BCK_PIN);
    ESP_LOGI(TAG, "   SD  → GPIO %d", I2S_DATA_PIN);
    ESP_LOGI(TAG, "");
    
    // 初始化麥克風
    esp_err_t ret = init_inmp441();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ 初始化失敗");
        return;
    }
    
    // 創建測試任務
    xTaskCreate(test_task, "test", 4096, NULL, 5, NULL);
}
