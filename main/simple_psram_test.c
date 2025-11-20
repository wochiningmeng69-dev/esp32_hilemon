/*
 * 簡單 PSRAM 測試 - 不會重啟
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_heap_caps.h"
#include "esp_system.h"

static const char *TAG = "PSRAM_TEST";

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "簡單 PSRAM 測試");
    ESP_LOGI(TAG, "========================================");
    
    // 顯示記憶體狀態
    size_t internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    size_t spiram_free = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    size_t total_free = esp_get_free_heap_size();
    
    ESP_LOGI(TAG, "💾 記憶體狀態:");
    ESP_LOGI(TAG, "   內部 RAM: %d bytes (%.1f KB)", internal_free, internal_free / 1024.0);
    ESP_LOGI(TAG, "   PSRAM: %d bytes (%.1f MB)", spiram_free, spiram_free / 1024.0 / 1024.0);
    ESP_LOGI(TAG, "   總可用: %d bytes", total_free);
    
    if (spiram_free > 0) {
        ESP_LOGI(TAG, "✅ PSRAM 可用！");
        
        // 測試分配 1MB PSRAM
        ESP_LOGI(TAG, "測試分配 1MB PSRAM...");
        void* test_buf = heap_caps_malloc(1024 * 1024, MALLOC_CAP_SPIRAM);
        
        if (test_buf) {
            ESP_LOGI(TAG, "✅ 成功分配 1MB PSRAM at %p", test_buf);
            
            // 測試寫入
            ESP_LOGI(TAG, "測試寫入數據...");
            memset(test_buf, 0x55, 1024);
            
            // 測試讀取
            uint8_t* ptr = (uint8_t*)test_buf;
            if (ptr[0] == 0x55 && ptr[1023] == 0x55) {
                ESP_LOGI(TAG, "✅ 讀寫驗證成功");
            } else {
                ESP_LOGE(TAG, "❌ 讀寫驗證失敗");
            }
            
            free(test_buf);
            ESP_LOGI(TAG, "✅ 釋放成功");
            
            // 顯示剩餘記憶體
            ESP_LOGI(TAG, "剩餘 PSRAM: %d bytes", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
        } else {
            ESP_LOGE(TAG, "❌ 無法分配 PSRAM");
        }
    } else {
        ESP_LOGW(TAG, "⚠️  PSRAM 不可用");
    }
    
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "測試完成 - 系統將保持運行");
    ESP_LOGI(TAG, "========================================");
    
    // 保持運行，不重啟
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "系統運行中... PSRAM: %d bytes", 
                 heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}
