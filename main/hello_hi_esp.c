/*
 * Hello Hi ESP - 最簡單的版本
 * 基於原始Hello World，定期輸出"Hi ESP"
 */

#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_chip_info.h"
#include "esp_flash.h"

void app_main(void)
{
    printf("Hello world!\n");

    /* Print chip information */
    esp_chip_info_t chip_info;
    uint32_t flash_size;
    esp_chip_info(&chip_info);
    printf("This is %s chip with %d CPU core(s), %s%s%s%s, ",
           CONFIG_IDF_TARGET,
           chip_info.cores,
           (chip_info.features & CHIP_FEATURE_WIFI_BGN) ? "WiFi/" : "",
           (chip_info.features & CHIP_FEATURE_BT) ? "BT" : "",
           (chip_info.features & CHIP_FEATURE_BLE) ? "BLE" : "",
           (chip_info.features & CHIP_FEATURE_IEEE802154) ? ", 802.15.4 (Zigbee/Thread)" : "");

    unsigned major_rev = chip_info.revision / 100;
    unsigned minor_rev = chip_info.revision % 100;
    printf("silicon revision v%d.%d, ", major_rev, minor_rev);
    if(esp_flash_get_size(NULL, &flash_size) != ESP_OK) {
        printf("Get flash size failed");
        return;
    }

    printf("%lu MB %s flash\n", flash_size / (1024 * 1024),
           (chip_info.features & CHIP_FEATURE_EMB_FLASH) ? "embedded" : "external");

    printf("Minimum free heap size: %lu bytes\n", esp_get_minimum_free_heap_size());

    printf("\n=== Hi ESP 語音喚醒模擬系統 ===\n");
    printf("系統啟動完成，開始模擬語音檢測...\n");

    // 模擬語音檢測循環
    for (int i = 1; i <= 20; i++) {
        printf("檢測週期 %d: 監聽中...\n", i);
        vTaskDelay(2000 / portTICK_PERIOD_MS);  // 等待2秒
        
        // 每5個週期模擬檢測到"Hi ESP"
        if (i % 5 == 0) {
            printf("🎉 檢測到語音喚醒詞！\n");
            printf("Hi ESP\n");  // 目標輸出
            printf("系統已喚醒，準備接收指令...\n");
            vTaskDelay(1000 / portTICK_PERIOD_MS);  // 等待1秒
        }
    }

    printf("\n演示完成，系統將重啟...\n");
    fflush(stdout);
    
    // 倒數重啟
    for (int i = 5; i >= 0; i--) {
        printf("重啟倒數: %d 秒\n", i);
        vTaskDelay(1000 / portTICK_PERIOD_MS);
    }
    
    printf("正在重啟...\n");
    fflush(stdout);
    esp_restart();
}