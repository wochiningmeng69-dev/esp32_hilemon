/*
 * Hi ESP 最簡化語音喚醒範例
 * 基於Hello World，添加模擬語音喚醒功能
 */

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "HI_ESP";

// 簡單的檢測狀態
static int detection_counter = 0;
static bool wake_word_detected = false;

// 模擬語音檢測函數
static bool simulate_voice_detection(void) {
    // 每10次循環模擬檢測到一次"Hi ESP"
    detection_counter++;
    
    if (detection_counter >= 10) {
        detection_counter = 0;
        return true;  // 模擬檢測到"Hi ESP"
    }
    
    return false;
}

// 語音檢測任務
static void voice_detection_task(void *pvParameters) {
    ESP_LOGI(TAG, "語音檢測任務啟動");
    ESP_LOGI(TAG, "正在監聽 'Hi ESP' 喚醒詞...");
    
    while (1) {
        // 模擬語音處理
        if (simulate_voice_detection()) {
            ESP_LOGI(TAG, "檢測到 'Hi ESP' 喚醒詞！");
            printf("Hi ESP\n");  // 在串口輸出目標文字
            wake_word_detected = true;
            
            // 延遲避免重複檢測
            vTaskDelay(pdMS_TO_TICKS(3000));
            wake_word_detected = false;
            ESP_LOGI(TAG, "重新開始監聽...");
        }
        
        // 每秒檢測一次
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

// 狀態顯示任務
static void status_task(void *pvParameters) {
    int uptime = 0;
    
    while (1) {
        if (wake_word_detected) {
            ESP_LOGI(TAG, "狀態: 已喚醒 | 運行時間: %d秒", uptime);
        } else {
            ESP_LOGI(TAG, "狀態: 監聽中 | 運行時間: %d秒", uptime);
        }
        
        uptime += 5;
        vTaskDelay(pdMS_TO_TICKS(5000));  // 每5秒顯示一次狀態
    }
}

void app_main(void) {
    printf("Hello world!\n");
    
    ESP_LOGI(TAG, "Hi ESP 語音喚醒系統啟動");
    ESP_LOGI(TAG, "這是一個簡化的演示版本");
    
    // 顯示芯片信息（保留原Hello World功能）
    esp_chip_info_t chip_info;
    esp_chip_info(&chip_info);
    printf("This is %s chip with %d CPU core(s)\n", CONFIG_IDF_TARGET, chip_info.cores);
    
    ESP_LOGI(TAG, "創建語音檢測任務...");
    
    // 創建語音檢測任務
    xTaskCreate(
        voice_detection_task,
        "voice_detect",
        2048,
        NULL,
        5,
        NULL
    );
    
    // 創建狀態顯示任務
    xTaskCreate(
        status_task,
        "status",
        2048,
        NULL,
        3,
        NULL
    );
    
    ESP_LOGI(TAG, "系統準備就緒，開始監聽 'Hi ESP'");
    
    // 主循環
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(10000));
    }
}