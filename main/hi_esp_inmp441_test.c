/*
 * INMP441麥克風簡單測試版本
 * 用於診斷初始化問題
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

static const char *TAG = "INMP441_TEST";

// INMP441 I2S 配置 (與Arduino代碼一致)
#define I2S_NUM                 I2S_NUM_0
#define I2S_SAMPLE_RATE         16000
#define I2S_SAMPLE_BITS         I2S_BITS_PER_SAMPLE_16BIT  // Arduino用16位
#define I2S_DMA_BUF_COUNT       8
#define I2S_DMA_BUF_LEN         256

// INMP441 引腳配置 (與Arduino代碼相同的配置)
#define I2S_BCK_PIN             GPIO_NUM_39    // SCK/BCLK
#define I2S_WS_PIN              GPIO_NUM_38    // WS/LRCLK  
#define I2S_DATA_PIN            GPIO_NUM_37    // SD/DOUT

// 簡化的初始化函數
static esp_err_t init_inmp441_simple(void) {
    ESP_LOGI(TAG, "=== 開始INMP441簡單測試 ===");
    
    // I2S配置 (與Arduino代碼一致)
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = I2S_SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,  // Arduino用16位
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_STAND_I2S),
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,  // Arduino用LEVEL1
        .dma_buf_count = 8,   // Arduino用8個緩衝區
        .dma_buf_len = 256,   // Arduino用256長度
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

    ESP_LOGI(TAG, "步驟1: 安裝I2S驅動 (端口=%d, 採樣率=%d)", I2S_NUM, I2S_SAMPLE_RATE);
    esp_err_t ret = i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ I2S驅動安裝失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✅ I2S驅動安裝成功");

    ESP_LOGI(TAG, "步驟2: 配置I2S引腳 (SCK=%d, WS=%d, SD=%d)", 
             I2S_BCK_PIN, I2S_WS_PIN, I2S_DATA_PIN);
    ret = i2s_set_pin(I2S_NUM, &pin_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ I2S引腳配置失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✅ I2S引腳配置成功");

    ESP_LOGI(TAG, "步驟3: 清零DMA緩衝區");
    ret = i2s_zero_dma_buffer(I2S_NUM);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ DMA緩衝區清零失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✅ DMA緩衝區清零成功");

    ESP_LOGI(TAG, "🎉 INMP441初始化完全成功！");
    return ESP_OK;
}

// 詳細的音頻讀取測試 (16位採樣，使用 PSRAM)
static void audio_test_task(void *pvParameters) {
    // 使用 PSRAM 分配更大的緩衝區 (4KB)
    int16_t *audio_buffer = (int16_t*)heap_caps_malloc(4096, MALLOC_CAP_SPIRAM);
    
    if (audio_buffer == NULL) {
        ESP_LOGE(TAG, "❌ 無法分配 PSRAM 緩衝區，使用內部 RAM");
        audio_buffer = (int16_t*)malloc(1024);  // 降級到內部 RAM
        if (audio_buffer == NULL) {
            ESP_LOGE(TAG, "❌ 記憶體分配失敗！");
            vTaskDelete(NULL);
            return;
        }
    } else {
        ESP_LOGI(TAG, "✅ 使用 PSRAM 緩衝區 (4KB) at %p", audio_buffer);
    }
    
    size_t buffer_size = heap_caps_get_allocated_size(audio_buffer);
    size_t bytes_read;
    int test_count = 0;
    
    ESP_LOGI(TAG, "開始詳細音頻讀取測試...");
    ESP_LOGI(TAG, "緩衝區大小: %d bytes", buffer_size);
    ESP_LOGI(TAG, "請對著麥克風說話或製造聲音...");
    
    while (test_count < 20) {  // 測試20次，每次1秒
        esp_err_t ret = i2s_read(I2S_NUM, audio_buffer, buffer_size, &bytes_read, pdMS_TO_TICKS(1000));
        
        if (ret == ESP_OK) {
            int samples = bytes_read / sizeof(int16_t);
            
            // 計算音頻能量和統計
            float energy = 0.0;
            int16_t min_val = INT16_MAX;
            int16_t max_val = INT16_MIN;
            int non_zero_count = 0;
            
            for (int i = 0; i < samples; i++) {
                int16_t sample = audio_buffer[i];
                energy += (float)(sample * sample);
                
                if (sample != 0) non_zero_count++;
                if (sample < min_val) min_val = sample;
                if (sample > max_val) max_val = sample;
            }
            
            energy = energy / samples;
            
            ESP_LOGI(TAG, "📊 測試 %d:", test_count + 1);
            ESP_LOGI(TAG, "   讀取: %d字節, %d樣本", bytes_read, samples);
            ESP_LOGI(TAG, "   能量: %.0f", energy);
            ESP_LOGI(TAG, "   範圍: %d ~ %d", min_val, max_val);
            ESP_LOGI(TAG, "   非零樣本: %d/%d (%.1f%%)", non_zero_count, samples, 
                    (float)non_zero_count * 100.0 / samples);
            ESP_LOGI(TAG, "   前4個樣本: %d, %d, %d, %d", 
                    audio_buffer[0], audio_buffer[1], audio_buffer[2], audio_buffer[3]);
            
            // 判斷麥克風狀態
            if (non_zero_count == 0) {
                ESP_LOGW(TAG, "⚠️  所有樣本都是0 - 可能沒有音頻輸入");
            } else if (energy > 1000) {
                ESP_LOGI(TAG, "🔊 檢測到音頻活動！");
            } else if (energy > 100) {
                ESP_LOGI(TAG, "🔉 檢測到微弱音頻");
            } else {
                ESP_LOGI(TAG, "🔇 靜音狀態");
            }
            
        } else {
            ESP_LOGE(TAG, "❌ 測試 %d: I2S讀取失敗: %s", test_count + 1, esp_err_to_name(ret));
        }
        
        test_count++;
        ESP_LOGI(TAG, "---");
        vTaskDelay(pdMS_TO_TICKS(1000));  // 等待1秒
    }
    
    ESP_LOGI(TAG, "🏁 詳細測試完成");
    ESP_LOGI(TAG, "💡 診斷建議:");
    ESP_LOGI(TAG, "   - 如果能量值總是0: 檢查SD引腳連接");
    ESP_LOGI(TAG, "   - 如果樣本值固定: 檢查SCK和WS引腳");
    ESP_LOGI(TAG, "   - 如果有變化但很小: 檢查電源和L/R引腳");
    ESP_LOGI(TAG, "   - 如果能量>1000: 麥克風工作正常！");
    
    // 釋放緩衝區
    free(audio_buffer);
    ESP_LOGI(TAG, "✅ 已釋放音頻緩衝區");
    
    // 測試完成後停止任務
    vTaskDelete(NULL);
}

void app_main(void) {
    ESP_LOGI(TAG, "🚀 INMP441麥克風硬件測試程序 (with PSRAM)");
    ESP_LOGI(TAG, "📋 此程序用於診斷INMP441初始化問題");
    
    // 顯示記憶體狀態
    ESP_LOGI(TAG, "💾 記憶體狀態:");
    ESP_LOGI(TAG, "   內部 RAM: %d bytes", heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    ESP_LOGI(TAG, "   PSRAM: %d bytes", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    ESP_LOGI(TAG, "   總可用: %d bytes", esp_get_free_heap_size());
    
    ESP_LOGI(TAG, "📌 請確認以下接線:");
    ESP_LOGI(TAG, "   INMP441 VDD -> ESP32 3.3V");
    ESP_LOGI(TAG, "   INMP441 GND -> ESP32 GND");
    ESP_LOGI(TAG, "   INMP441 L/R -> ESP32 GND (選擇左聲道)");
    ESP_LOGI(TAG, "   INMP441 WS  -> ESP32 GPIO %d", I2S_WS_PIN);
    ESP_LOGI(TAG, "   INMP441 SCK -> ESP32 GPIO %d", I2S_BCK_PIN);
    ESP_LOGI(TAG, "   INMP441 SD  -> ESP32 GPIO %d", I2S_DATA_PIN);
    
    // 等待3秒讓用戶看到接線信息
    vTaskDelay(pdMS_TO_TICKS(3000));
    
    // 初始化INMP441
    esp_err_t ret = init_inmp441_simple();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ 初始化失敗，程序停止");
        ESP_LOGE(TAG, "💡 故障排除建議:");
        ESP_LOGE(TAG, "   1. 檢查所有接線是否牢固");
        ESP_LOGE(TAG, "   2. 確認INMP441模組沒有損壞");
        ESP_LOGE(TAG, "   3. 測量電源電壓是否為3.3V");
        ESP_LOGE(TAG, "   4. 嘗試更換不同的GPIO引腳");
        ESP_LOGE(TAG, "   5. 檢查是否有短路");
        return;
    }
    
    ESP_LOGI(TAG, "🎤 開始音頻讀取測試...");
    
    // 創建音頻測試任務
    xTaskCreate(
        audio_test_task,
        "audio_test",
        4096,
        NULL,
        5,
        NULL
    );
    
    ESP_LOGI(TAG, "✅ 測試任務已啟動");
    ESP_LOGI(TAG, "⏳ 請等待測試結果...");
}