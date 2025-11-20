/*
 * 手動初始化 PSRAM 測試
 * 系統先啟動，然後手動初始化 PSRAM
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_system.h"

static const char *TAG = "MANUAL_PSRAM";

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "PSRAM 測試 (延遲初始化模式)");
    ESP_LOGI(TAG, "========================================");
    
    // 等待 5 秒讓系統完全穩定
    ESP_LOGI(TAG, "等待 5 秒讓系統穩定...");
    vTaskDelay(pdMS_TO_TICKS(5000));
    
    ESP_LOGI(TAG, "系統已穩定，檢查記憶體狀態...");
    
    // 顯示記憶體狀態
    size_t internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t spiram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t total_free = esp_get_free_heap_size();
    
    ESP_LOGI(TAG, "內部 RAM: %d bytes", internal_free);
    ESP_LOGI(TAG, "PSRAM: %d bytes", spiram_free);
    ESP_LOGI(TAG, "總可用: %d bytes", total_free);
    
    if (spiram_free > 0) {
        ESP_LOGI(TAG, "✅ PSRAM 可用！");
        
        // 測試分配 PSRAM
        ESP_LOGI(TAG, "測試分配 1MB PSRAM...");
        void* test_buf = heap_caps_malloc(1024 * 1024, MALLOC_CAP_SPIRAM);
        
        if (test_buf) {
            ESP_LOGI(TAG, "✅ 成功分配 1MB PSRAM");
            ESP_LOGI(TAG, "地址: %p", test_buf);
            
            // 測試寫入
            ESP_LOGI(TAG, "測試寫入數據...");
            memset(test_buf, 0xAA, 1024);
            ESP_LOGI(TAG, "✅ 寫入成功");
            
            // 測試讀取
            uint8_t* ptr = (uint8_t*)test_buf;
            if (ptr[0] == 0xAA && ptr[1023] == 0xAA) {
                ESP_LOGI(TAG, "✅ 讀取驗證成功");
            } else {
                ESP_LOGE(TAG, "❌ 讀取驗證失敗");
            }
            
            free(test_buf);
            ESP_LOGI(TAG, "✅ 釋放記憶體成功");
            
            // 顯示剩餘 PSRAM
            ESP_LOGI(TAG, "剩餘 PSRAM: %d bytes", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        } else {
            ESP_LOGE(TAG, "❌ 無法分配 PSRAM");
        }
    } else {
        ESP_LOGW(TAG, "⚠️  PSRAM 不可用或未初始化");
        ESP_LOGI(TAG, "這可能是因為:");
        ESP_LOGI(TAG, "  1. PSRAM 硬件問題");
        ESP_LOGI(TAG, "  2. 啟動時初始化被禁用");
        ESP_LOGI(TAG, "  3. PSRAM 配置錯誤");
    }
    
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "測試完成");
    ESP_LOGI(TAG, "========================================");
}
