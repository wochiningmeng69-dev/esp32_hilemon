/*
 * Hi ESP 真實語音喚醒 - INMP441麥克風版本
 * 基於xiaozhi-replica專案，使用INMP441 I2S麥克風
 */

#include <stdio.h>
#include <string.h>
#include <math.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "HI_ESP_INMP441";

// INMP441 I2S 配置（與Arduino代碼一致）
#define I2S_NUM                 I2S_NUM_0
#define I2S_SAMPLE_RATE         16000
#define I2S_SAMPLE_BITS         I2S_BITS_PER_SAMPLE_16BIT  // 使用16位
#define I2S_CHANNEL_NUM         1
#define I2S_DMA_BUF_COUNT       8   // 與Arduino一致
#define I2S_DMA_BUF_LEN         256 // 與Arduino一致

// INMP441 引腳配置 (與Arduino代碼相同的配置)
#define I2S_BCK_PIN             GPIO_NUM_39    // SCK/BCLK
#define I2S_WS_PIN              GPIO_NUM_38    // WS/LRCLK  
#define I2S_DATA_PIN            GPIO_NUM_37    // SD/DOUT
// VDD -> 3.3V, GND -> GND, L/R -> GND (左聲道)

// 音頻處理參數
#define AUDIO_BUFFER_SIZE       1024
#define DETECTION_WINDOW_MS     1000    // 1秒檢測窗口
#define SAMPLES_PER_WINDOW      (I2S_SAMPLE_RATE * DETECTION_WINDOW_MS / 1000)

// 語音檢測閾值（根據實際測試調整）
#define SILENCE_THRESHOLD       50000    // 靜音閾值（提高以適應環境噪音）
#define VOICE_THRESHOLD         200000   // 語音活動閾值（根據測試數據調整）
#define ENERGY_RATIO_THRESHOLD  2.0      // 能量比例閾值

// 檢測狀態（簡化版）
typedef enum {
    STATE_LISTENING,
    STATE_CONFIRMED
} detection_state_t;

static detection_state_t current_state = STATE_LISTENING;
static int16_t audio_buffer[AUDIO_BUFFER_SIZE];  // 16位採樣
static float energy_history[10];
static int energy_index = 0;

// 初始化INMP441 I2S配置
static esp_err_t init_inmp441(void) {
    ESP_LOGI(TAG, "初始化INMP441麥克風...");
    ESP_LOGI(TAG, "步驟1: 準備I2S配置");
    
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = I2S_SAMPLE_RATE,
        .bits_per_sample = I2S_SAMPLE_BITS,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,  // INMP441單聲道
        .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_STAND_I2S),
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,  // 與Arduino一致
        .dma_buf_count = I2S_DMA_BUF_COUNT,
        .dma_buf_len = I2S_DMA_BUF_LEN,
        .use_apll = false,
        .tx_desc_auto_clear = false,
        .fixed_mclk = 0
    };

    ESP_LOGI(TAG, "步驟2: 準備引腳配置");
    i2s_pin_config_t pin_config = {
        .bck_io_num = I2S_BCK_PIN,
        .ws_io_num = I2S_WS_PIN,
        .data_out_num = I2S_PIN_NO_CHANGE,
        .data_in_num = I2S_DATA_PIN
    };

    ESP_LOGI(TAG, "步驟3: 安裝I2S驅動...");
    esp_err_t ret = i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S驅動安裝失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✅ I2S驅動安裝成功");

    ESP_LOGI(TAG, "步驟4: 配置I2S引腳...");
    ret = i2s_set_pin(I2S_NUM, &pin_config);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S引腳配置失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✅ I2S引腳配置成功");

    ESP_LOGI(TAG, "步驟5: 清零DMA緩衝區...");
    ret = i2s_zero_dma_buffer(I2S_NUM);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "I2S DMA緩衝區清零失敗: %s", esp_err_to_name(ret));
        return ret;
    }
    ESP_LOGI(TAG, "✅ DMA緩衝區清零成功");

    ESP_LOGI(TAG, "✅ INMP441初始化完全成功");
    ESP_LOGI(TAG, "📌 引腳配置: SCK=%d, WS=%d, SD=%d", I2S_BCK_PIN, I2S_WS_PIN, I2S_DATA_PIN);
    return ESP_OK;
}

// 計算音頻能量（16位採樣）
static float calculate_energy(int16_t *samples, int length) {
    float energy = 0.0;
    for (int i = 0; i < length; i++) {
        energy += (float)(samples[i] * samples[i]);
    }
    return energy / length;
}

// 檢測語音活動
static bool detect_voice_activity(float energy) {
    return energy > VOICE_THRESHOLD;
}

// "Hi ESP"模式檢測 - 基於音節能量模式
// "Hi" = 短促高能量, 停頓, "ESP" = 較長能量
static bool detect_hi_esp_pattern(void) {
    if (energy_index < 8) return false;
    
    // 獲取最近8個能量樣本
    float samples[8];
    for (int i = 0; i < 8; i++) {
        int idx = (energy_index - 8 + i + 10) % 10;
        samples[i] = energy_history[idx];
    }
    
    // 模式1: Hi(高) - 停頓(低) - ESP(高-高-高)
    // 尋找: 高能量 -> 低能量 -> 連續高能量
    
    bool found_pattern = false;
    
    // 檢查不同的起始位置
    for (int start = 0; start <= 3; start++) {
        if (start + 5 > 7) break;
        
        // "Hi" - 高能量峰值
        bool hi_peak = samples[start] > VOICE_THRESHOLD;
        
        // 停頓 - 能量下降
        bool pause = samples[start + 1] < VOICE_THRESHOLD * 0.5;
        
        // "ESP" - 連續的高能量（至少2個）
        int esp_count = 0;
        for (int i = start + 2; i <= start + 4 && i <= 7; i++) {
            if (samples[i] > VOICE_THRESHOLD * 0.6) {
                esp_count++;
            }
        }
        
        if (hi_peak && pause && esp_count >= 2) {
            found_pattern = true;
            ESP_LOGI(TAG, "🎯 檢測到'Hi ESP'模式 (位置:%d)", start);
            ESP_LOGI(TAG, "   Hi峰值:%.0f, 停頓:%.0f, ESP計數:%d", 
                    samples[start], samples[start+1], esp_count);
            break;
        }
    }
    
    // 備用方案：如果沒找到精確模式，檢查是否有足夠的語音活動
    if (!found_pattern) {
        int high_energy_count = 0;
        for (int i = 0; i < 8; i++) {
            if (samples[i] > VOICE_THRESHOLD) {
                high_energy_count++;
            }
        }
        
        // 如果有3-5個高能量樣本，也認為可能是"Hi ESP"
        if (high_energy_count >= 3 && high_energy_count <= 5) {
            found_pattern = true;
            ESP_LOGI(TAG, "🎯 檢測到語音模式 (高能量樣本:%d)", high_energy_count);
        }
    }
    
    return found_pattern;
}

// 語音檢測任務
static void voice_detection_task(void *pvParameters) {
    size_t bytes_read;
    int consecutive_voice = 0;
    int consecutive_silence = 0;
    
    ESP_LOGI(TAG, "🎤 語音檢測任務啟動");
    ESP_LOGI(TAG, "🔊 請說 'Hi ESP' 來喚醒系統...");
    
    while (1) {
        // 讀取音頻數據
        esp_err_t ret = i2s_read(I2S_NUM, audio_buffer, sizeof(audio_buffer), &bytes_read, portMAX_DELAY);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "I2S讀取失敗: %s", esp_err_to_name(ret));
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }
        
        int samples_read = bytes_read / sizeof(int16_t);
        if (samples_read == 0) continue;
        
        // 計算當前音頻能量
        float current_energy = calculate_energy(audio_buffer, samples_read);
        
        // 更新能量歷史
        energy_history[energy_index] = current_energy;
        energy_index = (energy_index + 1) % 10;
        
        // 調試：顯示能量值（每20次顯示一次）
        static int debug_counter = 0;
        if (++debug_counter >= 20) {
            ESP_LOGI(TAG, "📈 當前能量: %.0f (閾值: %d)", current_energy, VOICE_THRESHOLD);
            debug_counter = 0;
        }
        
        // 狀態機 - 收集能量數據後進行模式匹配
        switch (current_state) {
            case STATE_LISTENING:
                if (detect_voice_activity(current_energy)) {
                    consecutive_voice++;
                    consecutive_silence = 0;
                } else {
                    // 語音結束，檢查是否匹配"Hi ESP"模式
                    if (consecutive_voice >= 3) {
                        if (detect_hi_esp_pattern()) {
                            ESP_LOGI(TAG, "🎉 檢測到'Hi ESP'喚醒詞！");
                            printf("Hi ESP\n");  // 串口輸出
                            current_state = STATE_CONFIRMED;
                        } else {
                            ESP_LOGD(TAG, "語音不匹配'Hi ESP'模式");
                        }
                    }
                    consecutive_voice = 0;
                    consecutive_silence++;
                }
                break;
                
            case STATE_CONFIRMED:
                ESP_LOGI(TAG, "✨ 系統已喚醒");
                
                // 重置狀態，準備下次檢測
                current_state = STATE_LISTENING;
                energy_index = 0;
                consecutive_voice = 0;
                consecutive_silence = 0;
                
                // 延遲2秒避免重複檢測
                vTaskDelay(pdMS_TO_TICKS(2000));
                ESP_LOGI(TAG, "🔄 重新開始監聽...");
                break;
                
            default:
                current_state = STATE_LISTENING;
                break;
        }
        
        // 短暫延遲
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

// 狀態監控任務
static void status_monitor_task(void *pvParameters) {
    int uptime = 0;
    
    while (1) {
        const char* state_str;
        switch (current_state) {
            case STATE_LISTENING: state_str = "🎧 監聽中"; break;
            case STATE_CONFIRMED: state_str = "✅ 已確認喚醒"; break;
            default: state_str = "❓ 未知狀態"; break;
        }
        
        // 計算平均能量
        float avg_energy = 0;
        for (int i = 0; i < 10; i++) {
            avg_energy += energy_history[i];
        }
        avg_energy /= 10;
        
        ESP_LOGI(TAG, "📊 %s | 運行: %ds | 平均能量: %.0f", 
                state_str, uptime, avg_energy);
        
        uptime += 10;
        vTaskDelay(pdMS_TO_TICKS(10000));  // 每10秒輸出狀態
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "🚀 Hi ESP INMP441語音喚醒系統啟動");
    ESP_LOGI(TAG, "🎤 使用INMP441數字麥克風進行真實語音檢測");
    
    // 檢查硬件連接提示
    ESP_LOGI(TAG, "⚠️  請確認INMP441接線:");
    ESP_LOGI(TAG, "   VDD -> 3.3V");
    ESP_LOGI(TAG, "   GND -> GND");
    ESP_LOGI(TAG, "   L/R -> GND (左聲道)");
    ESP_LOGI(TAG, "   WS  -> GPIO %d", I2S_WS_PIN);
    ESP_LOGI(TAG, "   SCK -> GPIO %d", I2S_BCK_PIN);
    ESP_LOGI(TAG, "   SD  -> GPIO %d", I2S_DATA_PIN);
    
    // 初始化INMP441麥克風
    ESP_LOGI(TAG, "開始初始化INMP441...");
    esp_err_t ret = init_inmp441();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ INMP441初始化失敗，系統停止");
        ESP_LOGE(TAG, "💡 請檢查:");
        ESP_LOGE(TAG, "   1. 硬件接線是否正確");
        ESP_LOGE(TAG, "   2. INMP441模組是否正常");
        ESP_LOGE(TAG, "   3. 電源電壓是否為3.3V");
        ESP_LOGE(TAG, "   4. 是否有短路或接觸不良");
        return;
    }
    
    ESP_LOGI(TAG, "📋 系統配置:");
    ESP_LOGI(TAG, "   採樣率: %d Hz", I2S_SAMPLE_RATE);
    ESP_LOGI(TAG, "   位深度: 16位");
    ESP_LOGI(TAG, "   聲道: 單聲道 (左聲道)");
    ESP_LOGI(TAG, "   語音閾值: %d", VOICE_THRESHOLD);
    ESP_LOGI(TAG, "   靜音閾值: %d", SILENCE_THRESHOLD);
    ESP_LOGI(TAG, "💡 使用能量模式匹配檢測'Hi ESP'");
    ESP_LOGI(TAG, "💡 模式: 高能量(Hi) -> 停頓 -> 連續能量(ESP)");
    
    // 創建語音檢測任務
    xTaskCreatePinnedToCore(
        voice_detection_task,
        "voice_detection",
        8192,  // 增加堆疊大小
        NULL,
        5,
        NULL,
        1
    );
    
    // 創建狀態監控任務
    xTaskCreatePinnedToCore(
        status_monitor_task,
        "status_monitor",
        4096,
        NULL,
        3,
        NULL,
        0
    );
    
    ESP_LOGI(TAG, "✅ 所有任務已啟動");
    ESP_LOGI(TAG, "🗣️  請對著麥克風說 'Hi ESP' 來測試喚醒功能");
    ESP_LOGI(TAG, "📌 確保INMP441正確連接到指定引腳");
}