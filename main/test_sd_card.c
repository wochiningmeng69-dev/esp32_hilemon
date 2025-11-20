/*
 * SD 卡獨立測試程式
 * 用於診斷 SD 卡問題
 */

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "sd_card_manager.h"

static const char *TAG = "SD_TEST";

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "🧪 SD 卡測試程式");
    ESP_LOGI(TAG, "========================================");
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "📌 SD 卡接線:");
    ESP_LOGI(TAG, "   CS   → GPIO 10");
    ESP_LOGI(TAG, "   MOSI → GPIO 11");
    ESP_LOGI(TAG, "   CLK  → GPIO 12");
    ESP_LOGI(TAG, "   MISO → GPIO 13");
    ESP_LOGI(TAG, "   VCC  → 3.3V");
    ESP_LOGI(TAG, "   GND  → GND");
    ESP_LOGI(TAG, "");
    
    // 初始化 SD 卡
    ESP_LOGI(TAG, "開始初始化 SD 卡...");
    esp_err_t ret = sd_card_init();
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ SD 卡初始化失敗");
        ESP_LOGE(TAG, "");
        ESP_LOGE(TAG, "請檢查:");
        ESP_LOGE(TAG, "1. SD 卡是否插好");
        ESP_LOGE(TAG, "2. 接線是否正確（特別是 MISO/MOSI）");
        ESP_LOGE(TAG, "3. SD 卡是否格式化為 FAT32");
        ESP_LOGE(TAG, "4. 嘗試更換 SD 卡");
        return;
    }
    
    ESP_LOGI(TAG, "✅ SD 卡初始化成功！");
    ESP_LOGI(TAG, "");
    
    // 列出文件
    ESP_LOGI(TAG, "📁 列出 SD 卡文件:");
    sd_list_files();
    ESP_LOGI(TAG, "");
    
    // 測試寫入
    ESP_LOGI(TAG, "🧪 測試 1: 寫入文本文件");
    FILE* f = fopen("/sdcard/test.txt", "w");
    if (f == NULL) {
        ESP_LOGE(TAG, "❌ 無法創建文件");
    } else {
        fprintf(f, "Hello from ESP32!\n");
        fprintf(f, "SD card test successful.\n");
        fclose(f);
        ESP_LOGI(TAG, "✅ 文件寫入成功");
    }
    
    // 測試讀取
    ESP_LOGI(TAG, "🧪 測試 2: 讀取文件");
    f = fopen("/sdcard/test.txt", "r");
    if (f == NULL) {
        ESP_LOGE(TAG, "❌ 無法讀取文件");
    } else {
        char line[128];
        ESP_LOGI(TAG, "文件內容:");
        while (fgets(line, sizeof(line), f)) {
            printf("  %s", line);
        }
        fclose(f);
        ESP_LOGI(TAG, "✅ 文件讀取成功");
    }
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "✅ 所有測試完成！");
    ESP_LOGI(TAG, "========================================");
}
