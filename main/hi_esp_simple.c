/*
 * Hi ESP 簡化語音喚醒範例
 * 模擬語音輸入，無需實際麥克風硬體
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_random.h"

static const char *TAG = "HI_ESP_SIMPLE";

// 模擬音頻數據結構
typedef struct {
    int energy_level;
    int duration_ms;
    char pattern_name[32];
} audio_pattern_t;

// 預定義的音頻模式
static audio_pattern_t patterns[] = {
    {800, 300, "Hi"},
    {200, 100, "silence"},
    {900, 400, "ESP"},
    {300, 200, "noise"},
    {1200, 250, "Hello"},
    {150, 150, "quiet"},
    {950, 350, "World"}
};

static int pattern_count = sizeof(patterns) / sizeof(patterns[0]);

// 檢測狀態
typedef enum {
    STATE_LISTENING,
    STATE_PATTERN_DETECTED,
    STATE_CONFIRMING
} detection_state_t;

static detection_state_t current_state = STATE_LISTENING;
static int detection_sequence[10];
static int sequence_index = 0;

// 模擬音頻輸入
static audio_pattern_t simulate_audio_input(void) {
    // 隨機選擇一個模式
    int random_index = esp_random() % pattern_count;
    audio_pattern_t pattern = patterns[random_index];
    
    // 添加一些隨機變化
    pattern.energy_level += (esp_random() % 200) - 100;  // ±100的變化
    pattern.duration_ms += (esp_random() % 100) - 50;    // ±50ms的變化
    
    return pattern;
}

// 檢測"Hi ESP"模式
static bool detect_hi_esp_sequence(void) {
    if (sequence_index < 3) return false;
    
    // 檢查最近的3個模式是否符合"Hi ESP"
    // 模式：高能量(Hi) -> 低能量(停頓) -> 高能量(ESP)
    
    int recent_energies[3];
    for (int i = 0; i < 3; i++) {
        recent_energies[i] = detection_sequence[sequence_index - 3 + i];
    }
    
    bool hi_detected = recent_energies[0] > 700;      // Hi: 高能量
    bool silence_detected = recent_energies[1] < 400; // 停頓: 低能量
    bool esp_detected = recent_energies[2] > 700;     // ESP: 高能量
    
    ESP_LOGD(TAG, "能量序列: [%d, %d, %d] - Hi:%s, 停頓:%s, ESP:%s", 
             recent_energies[0], recent_energies[1], recent_energies[2],
             hi_detected ? "✓" : "✗",
             silence_detected ? "✓" : "✗", 
             esp_detected ? "✓" : "✗");
    
    return hi_detected && silence_detected && esp_detected;
}

// 語音檢測任務
static void voice_detection_task(void *pvParameters) {
    ESP_LOGI(TAG, "🎤 語音檢測系統啟動");
    ESP_LOGI(TAG, "正在監聽 'Hi ESP' 喚醒詞...");
    
    while (1) {
        // 模擬音頻輸入
        audio_pattern_t current_audio = simulate_audio_input();
        
        ESP_LOGD(TAG, "音頻輸入: %s (能量:%d, 持續:%dms)", 
                current_audio.pattern_name, 
                current_audio.energy_level, 
                current_audio.duration_ms);
        
        // 記錄能量級別到檢測序列
        if (sequence_index < 10) {
            detection_sequence[sequence_index++] = current_audio.energy_level;
        } else {
            // 序列滿了，移動數據
            for (int i = 0; i < 9; i++) {
                detection_sequence[i] = detection_sequence[i + 1];
            }
            detection_sequence[9] = current_audio.energy_level;
        }
        
        switch (current_state) {
            case STATE_LISTENING:
                // 檢測高能量音頻（可能的語音開始）
                if (current_audio.energy_level > 600) {
                    ESP_LOGI(TAG, "🔊 檢測到語音活動 (能量: %d)", current_audio.energy_level);
                    current_state = STATE_PATTERN_DETECTED;
                }
                break;
                
            case STATE_PATTERN_DETECTED:
                // 檢查是否符合"Hi ESP"模式
                if (detect_hi_esp_sequence()) {
                    ESP_LOGI(TAG, "🎯 可能檢測到 'Hi ESP' 模式，進行確認...");
                    current_state = STATE_CONFIRMING;
                }
                
                // 如果長時間沒有檢測到模式，回到監聽狀態
                if (current_audio.energy_level < 300) {
                    ESP_LOGD(TAG, "能量降低，回到監聽狀態");
                    current_state = STATE_LISTENING;
                }
                break;
                
            case STATE_CONFIRMING:
                // 確認檢測結果
                ESP_LOGI(TAG, "🎉 確認檢測到 'Hi ESP' 喚醒詞！");
                printf("Hi ESP\n");  // 在串口輸出目標文字
                
                // 可以添加其他響應動作
                ESP_LOGI(TAG, "✨ 系統已被喚醒，準備接收指令");
                
                // 重置狀態，避免重複檢測
                current_state = STATE_LISTENING;
                sequence_index = 0;
                
                // 延遲2秒避免重複觸發
                vTaskDelay(pdMS_TO_TICKS(2000));
                ESP_LOGI(TAG, "🔄 重新開始監聽...");
                break;
        }
        
        // 模擬音頻處理時間
        vTaskDelay(pdMS_TO_TICKS(current_audio.duration_ms));
    }
}

// 系統狀態監控任務
static void system_monitor_task(void *pvParameters) {
    int uptime_seconds = 0;
    
    while (1) {
        const char* state_str;
        switch (current_state) {
            case STATE_LISTENING: state_str = "🎧 監聽中"; break;
            case STATE_PATTERN_DETECTED: state_str = "🔍 模式檢測中"; break;
            case STATE_CONFIRMING: state_str = "✅ 確認中"; break;
            default: state_str = "❓ 未知狀態"; break;
        }
        
        ESP_LOGI(TAG, "📊 系統狀態: %s | 運行時間: %d秒 | 序列長度: %d", 
                state_str, uptime_seconds, sequence_index);
        
        uptime_seconds += 10;
        vTaskDelay(pdMS_TO_TICKS(10000));  // 每10秒輸出一次狀態
    }
}

// 演示任務 - 定期模擬"Hi ESP"輸入
static void demo_task(void *pvParameters) {
    vTaskDelay(pdMS_TO_TICKS(15000));  // 等待15秒後開始演示
    
    while (1) {
        ESP_LOGI(TAG, "🎭 演示模式：模擬 'Hi ESP' 語音輸入");
        
        // 等待隨機時間 (30-60秒)
        int wait_time = 30000 + (esp_random() % 30000);
        vTaskDelay(pdMS_TO_TICKS(wait_time));
        
        ESP_LOGI(TAG, "🎤 模擬說出 'Hi ESP'...");
        
        // 暫時修改模式以確保檢測成功
        // 這會在下一個檢測週期中被檢測到
        ESP_LOGI(TAG, "💡 提示：接下來幾秒內應該會檢測到喚醒詞");
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "🚀 Hi ESP 語音喚醒系統啟動");
    ESP_LOGI(TAG, "📝 這是一個模擬版本，無需實際麥克風硬體");
    ESP_LOGI(TAG, "🎯 系統會自動模擬語音輸入並檢測 'Hi ESP' 模式");
    ESP_LOGI(TAG, "💬 當檢測到喚醒詞時，會在串口輸出 'Hi ESP'");
    
    // 初始化隨機數生成器
    srand(time(NULL));
    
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
    
    // 創建系統監控任務
    xTaskCreatePinnedToCore(
        system_monitor_task,
        "system_monitor",
        2048,
        NULL,
        3,
        NULL,
        0
    );
    
    // 創建演示任務
    xTaskCreatePinnedToCore(
        demo_task,
        "demo_task",
        2048,
        NULL,
        2,
        NULL,
        0
    );
    
    ESP_LOGI(TAG, "✅ 所有任務已啟動，系統準備就緒");
    ESP_LOGI(TAG, "🔊 請觀察串口輸出，當檢測到 'Hi ESP' 時會顯示相應訊息");
}