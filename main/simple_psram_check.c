#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

static const char *TAG = "PSRAM_CHECK";

void app_main(void) {
    ESP_LOGI(TAG, "=== ESP32-S3 PSRAM 簡單測試 ===");
    
    // 等待系統穩定
    vTaskDelay(pdMS_TO_TICKS(2000));
    
    // 顯示記憶體資訊
    ESP_LOGI(TAG, "總 Heap: %lu bytes", esp_get_free_heap_size());
    ESP_LOGI(TAG, "內部 RAM: %lu bytes", heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    ESP_LOGI(TAG, "PSRAM: %lu bytes", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    
    // 檢查 PSRAM 是否可用
    size_t psram_size = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
    if (psram_size == 0) {
        ESP_LOGE(TAG, "❌ PSRAM 不可用！");
        ESP_LOGI(TAG, "請檢查 menuconfig 設置：");
        ESP_LOGI(TAG, "  Component config → ESP PSRAM");
        ESP_LOGI(TAG, "  - Support for external, SPI-connected RAM: 啟用");
        ESP_LOGI(TAG, "  - SPI RAM config → Type: Octal");
        ESP_LOGI(TAG, "  - SPI RAM config → Speed: 40MHz");
        return;
    }
    
    ESP_LOGI(TAG, "✅ PSRAM 可用: %.2f MB", psram_size / 1024.0 / 1024.0);
    
    // 測試分配 1MB
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "測試 1: 分配 1MB PSRAM...");
    size_t test_size = 1 * 1024 * 1024;
    uint8_t *psram_ptr = (uint8_t *)heap_caps_malloc(test_size, MALLOC_CAP_SPIRAM);
    
    if (psram_ptr) {
        ESP_LOGI(TAG, "  ✅ 分配成功 at %p", psram_ptr);
        
        // 測試寫入
        ESP_LOGI(TAG, "  測試寫入...");
        for (size_t i = 0; i < test_size; i += 1024) {
            psram_ptr[i] = i % 256;
        }
        ESP_LOGI(TAG, "  ✅ 寫入完成");
        
        // 測試讀取
        ESP_LOGI(TAG, "  測試讀取驗證...");
        bool read_ok = true;
        for (size_t i = 0; i < test_size; i += 1024) {
            if (psram_ptr[i] != i % 256) {
                ESP_LOGE(TAG, "  ❌ 讀取驗證失敗 at offset %u", i);
                read_ok = false;
                break;
            }
        }
        
        if (read_ok) {
            ESP_LOGI(TAG, "  ✅ 讀取驗證成功");
        }
        
        free(psram_ptr);
        ESP_LOGI(TAG, "  ✅ 記憶體已釋放");
    } else {
        ESP_LOGE(TAG, "  ❌ 分配失敗");
    }
    
    // 測試分配 4MB
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "測試 2: 分配 4MB PSRAM...");
    test_size = 4 * 1024 * 1024;
    psram_ptr = (uint8_t *)heap_caps_malloc(test_size, MALLOC_CAP_SPIRAM);
    
    if (psram_ptr) {
        ESP_LOGI(TAG, "  ✅ 分配成功");
        ESP_LOGI(TAG, "  測試寫入/讀取...");
        
        // 簡單測試
        psram_ptr[0] = 0xAA;
        psram_ptr[test_size - 1] = 0x55;
        
        if (psram_ptr[0] == 0xAA && psram_ptr[test_size - 1] == 0x55) {
            ESP_LOGI(TAG, "  ✅ 讀寫測試成功");
        } else {
            ESP_LOGE(TAG, "  ❌ 讀寫測試失敗");
        }
        
        free(psram_ptr);
    } else {
        ESP_LOGE(TAG, "  ❌ 分配失敗");
    }
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "=== 測試完成 ===");
    ESP_LOGI(TAG, "剩餘 PSRAM: %lu bytes", heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    
    // 持續監控
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
        ESP_LOGI(TAG, "PSRAM 狀態: %lu bytes 可用", 
                 heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}
