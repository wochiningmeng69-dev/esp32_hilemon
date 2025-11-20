/*
 * Hi ESP 關鍵詞檢測 + Flash 存儲版本
 * 使用 16MB Flash 的 storage 分區保存錄音
 */

#include <stdio.h>
#include <string.h>
#include <time.h>
#include <sys/time.h>
#include <sys/stat.h>
#include <sys/unistd.h>
#include <dirent.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/i2s.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_vfs_fat.h"
#include "esp_partition.h"
#include "nvs_flash.h"
#include "wifi_manager.h"
#include "audio_upload.h"

static const char *TAG = "HI_ESP_FLASH";

// WiFi 配置
#define WIFI_SSID       "dlink-6A08"
#define WIFI_PASSWORD   "0952976105"

// 服務器配置
#define SERVER_URL      "https://nonargentiferous-fattily-robbin.ngrok-free.dev/esp32/audio"
#define API_KEY         "lemongai"

// INMP441 I2S 配置
#define I2S_NUM                 I2S_NUM_0
#define I2S_SAMPLE_RATE         16000
#define I2S_BCK_PIN             39
#define I2S_WS_PIN              38
#define I2S_DATA_PIN            37

// 音頻配置（Flash 有足夠空間）
#define AUDIO_BUFFER_SIZE       1024
#define RECORD_TIME_MS          5000    // 5 秒
#define TOTAL_SAMPLES           (I2S_SAMPLE_RATE * RECORD_TIME_MS / 1000)

// 語音檢測配置
#define KEYWORD_WINDOW_MS       500
#define KEYWORD_SAMPLES         (I2S_SAMPLE_RATE * KEYWORD_WINDOW_MS / 1000)
#define ENERGY_THRESHOLD        500000

// Flash 存儲配置
#define MOUNT_POINT "/storage"
static wl_handle_t s_wl_handle = WL_INVALID_HANDLE;
static bool storage_mounted = false;

// WAV 文件頭
typedef struct {
    char riff[4];
    uint32_t chunk_size;
    char wave[4];
    char fmt[4];
    uint32_t fmt_size;
    uint16_t audio_format;
    uint16_t num_channels;
    uint32_t sample_rate;
    uint32_t byte_rate;
    uint16_t block_align;
    uint16_t bits_per_sample;
    char data[4];
    uint32_t data_size;
} __attribute__((packed)) wav_header_t;

// 初始化 Flash 存儲
static esp_err_t init_flash_storage(void) {
    ESP_LOGI(TAG, "初始化 Flash 存儲...");
    
    // 查找 storage 分區
    const esp_partition_t *partition = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_FAT, "storage");
    
    if (partition == NULL) {
        ESP_LOGE(TAG, "❌ 找不到 storage 分區");
        ESP_LOGE(TAG, "請確認分區表配置正確");
        return ESP_FAIL;
    }
    
    ESP_LOGI(TAG, "找到 storage 分區:");
    ESP_LOGI(TAG, "  地址: 0x%lx", partition->address);
    ESP_LOGI(TAG, "  大小: %lu bytes (%.2f MB)", partition->size, partition->size / (1024.0 * 1024.0));
    
    // 掛載配置
    const esp_vfs_fat_mount_config_t mount_config = {
        .max_files = 10,
        .format_if_mount_failed = true,  // 自動格式化
        .allocation_unit_size = 4096
    };
    
    ESP_LOGI(TAG, "嘗試掛載 Flash 存儲...");
    esp_err_t ret = esp_vfs_fat_spiflash_mount_rw_wl(MOUNT_POINT, "storage", 
                                                      &mount_config, &s_wl_handle);
    
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ 掛載失敗: %s", esp_err_to_name(ret));
        
        // 嘗試擦除並重新格式化
        ESP_LOGW(TAG, "嘗試擦除分區...");
        ret = esp_partition_erase_range(partition, 0, partition->size);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "❌ 擦除失敗: %s", esp_err_to_name(ret));
            return ret;
        }
        
        ESP_LOGI(TAG, "重新嘗試掛載...");
        ret = esp_vfs_fat_spiflash_mount_rw_wl(MOUNT_POINT, "storage", 
                                                &mount_config, &s_wl_handle);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "❌ 重新掛載失敗: %s", esp_err_to_name(ret));
            return ret;
        }
    }
    
    storage_mounted = true;
    ESP_LOGI(TAG, "✅ Flash 存儲掛載成功: %s", MOUNT_POINT);
    
    // 測試寫入
    char test_file[128];
    snprintf(test_file, sizeof(test_file), "%s/test.txt", MOUNT_POINT);
    FILE* f = fopen(test_file, "w");
    if (f) {
        fprintf(f, "test");
        fclose(f);
        unlink(test_file);
        ESP_LOGI(TAG, "✅ 寫入測試成功");
    } else {
        ESP_LOGE(TAG, "❌ 寫入測試失敗");
        return ESP_FAIL;
    }
    
    return ESP_OK;
}

// 初始化 INMP441
static esp_err_t init_inmp441(void) {
    ESP_LOGI(TAG, "初始化 INMP441...");
    
    i2s_config_t i2s_config = {
        .mode = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
        .sample_rate = I2S_SAMPLE_RATE,
        .bits_per_sample = I2S_BITS_PER_SAMPLE_16BIT,
        .channel_format = I2S_CHANNEL_FMT_ONLY_LEFT,
        .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_STAND_I2S),
        .intr_alloc_flags = ESP_INTR_FLAG_LEVEL1,
        .dma_buf_count = 8,
        .dma_buf_len = 256,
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

    esp_err_t ret = i2s_driver_install(I2S_NUM, &i2s_config, 0, NULL);
    if (ret != ESP_OK) return ret;
    
    ret = i2s_set_pin(I2S_NUM, &pin_config);
    if (ret != ESP_OK) return ret;
    
    i2s_zero_dma_buffer(I2S_NUM);
    
    ESP_LOGI(TAG, "✅ INMP441 初始化成功");
    return ESP_OK;
}

// 計算能量
static float calculate_energy(int16_t *buffer, int length) {
    float energy = 0.0;
    for (int i = 0; i < length; i++) {
        energy += (float)(buffer[i] * buffer[i]);
    }
    return energy / length;
}

// 檢測語音
static bool detect_voice(int16_t *buffer, int length) {
    float energy = calculate_energy(buffer, length);
    
    static int log_counter = 0;
    if (log_counter++ % 10 == 0) {
        ESP_LOGI(TAG, "📊 能量: %.0f", energy);
    }
    
    return (energy > ENERGY_THRESHOLD);
}

// 生成文件名
static void generate_filename(char* filename, size_t max_len) {
    struct timeval tv;
    gettimeofday(&tv, NULL);
    snprintf(filename, max_len, "audio_%lld.wav", (long long)tv.tv_sec);
}

// 保存 WAV 文件
static esp_err_t save_wav_file(const char* filename, const int16_t* audio_data, 
                               size_t audio_len, uint32_t sample_rate) {
    char filepath[256];
    snprintf(filepath, sizeof(filepath), "%s/%s", MOUNT_POINT, filename);
    
    ESP_LOGI(TAG, "💾 保存到 Flash: %s", filepath);
    
    // 創建 WAV 頭
    wav_header_t header;
    uint32_t data_size = audio_len * sizeof(int16_t);
    
    memcpy(header.riff, "RIFF", 4);
    header.chunk_size = 36 + data_size;
    memcpy(header.wave, "WAVE", 4);
    memcpy(header.fmt, "fmt ", 4);
    header.fmt_size = 16;
    header.audio_format = 1;
    header.num_channels = 1;
    header.sample_rate = sample_rate;
    header.byte_rate = sample_rate * 2;
    header.block_align = 2;
    header.bits_per_sample = 16;
    memcpy(header.data, "data", 4);
    header.data_size = data_size;
    
    FILE* f = fopen(filepath, "wb");
    if (f == NULL) {
        ESP_LOGE(TAG, "❌ 無法創建文件");
        return ESP_FAIL;
    }
    
    fwrite(&header, 1, sizeof(header), f);
    fwrite(audio_data, 1, data_size, f);
    fclose(f);
    
    ESP_LOGI(TAG, "✅ 保存成功: %u bytes", data_size + sizeof(header));
    return ESP_OK;
}

// 列出文件
static void list_files(void) {
    ESP_LOGI(TAG, "📁 Flash 存儲文件列表:");
    
    DIR *dir = opendir(MOUNT_POINT);
    if (dir == NULL) {
        ESP_LOGE(TAG, "無法打開目錄");
        return;
    }
    
    struct dirent *entry;
    int file_count = 0;
    uint32_t total_size = 0;
    
    while ((entry = readdir(dir)) != NULL) {
        char filepath[512];
        int len = snprintf(filepath, sizeof(filepath), "%s/%s", MOUNT_POINT, entry->d_name);
        if (len >= sizeof(filepath)) {
            ESP_LOGW(TAG, "路徑太長，跳過: %s", entry->d_name);
            continue;
        }
        
        struct stat st;
        if (stat(filepath, &st) == 0) {
            ESP_LOGI(TAG, "  %s (%ld bytes)", entry->d_name, (long)st.st_size);
            file_count++;
            total_size += st.st_size;
        }
    }
    
    closedir(dir);
    ESP_LOGI(TAG, "總共 %d 個文件, %u bytes", file_count, total_size);
}

// 錄音並直接保存到 Flash（邊錄邊存）
static void record_save_and_upload(void) {
    ESP_LOGI(TAG, "🎙️  開始錄音 %d 秒...", RECORD_TIME_MS / 1000);
    
    // 生成文件名
    char filename[64];
    generate_filename(filename, sizeof(filename));
    
    char filepath[256];
    snprintf(filepath, sizeof(filepath), "%s/%s", MOUNT_POINT, filename);
    
    // 打開文件準備寫入
    FILE* f = NULL;
    if (storage_mounted) {
        f = fopen(filepath, "wb");
        if (f == NULL) {
            ESP_LOGE(TAG, "❌ 無法創建文件");
            return;
        }
        
        // 先寫入 WAV 頭（稍後更新）
        wav_header_t header;
        memset(&header, 0, sizeof(header));
        fwrite(&header, 1, sizeof(header), f);
    }
    
    // 分配小緩衝區用於錄音
    int16_t *temp_buffer = (int16_t*)malloc(AUDIO_BUFFER_SIZE);
    if (!temp_buffer) {
        if (f) fclose(f);
        ESP_LOGE(TAG, "❌ 無法分配緩衝區");
        return;
    }
    
    // 邊錄邊存
    size_t samples_recorded = 0;
    size_t bytes_read;
    
    while (samples_recorded < TOTAL_SAMPLES) {
        esp_err_t ret = i2s_read(I2S_NUM, temp_buffer, AUDIO_BUFFER_SIZE, 
                                 &bytes_read, pdMS_TO_TICKS(1000));
        
        if (ret == ESP_OK && bytes_read > 0) {
            size_t samples_read = bytes_read / sizeof(int16_t);
            size_t samples_to_write = (samples_recorded + samples_read > TOTAL_SAMPLES) ?
                                      (TOTAL_SAMPLES - samples_recorded) : samples_read;
            
            // 寫入文件
            if (f) {
                fwrite(temp_buffer, sizeof(int16_t), samples_to_write, f);
            }
            
            samples_recorded += samples_to_write;
            
            if (samples_recorded % (I2S_SAMPLE_RATE) == 0) {
                ESP_LOGI(TAG, "錄音進度: %d%%", 
                        (samples_recorded * 100) / TOTAL_SAMPLES);
            }
        }
    }
    
    ESP_LOGI(TAG, "✅ 錄音完成: %zu 樣本", samples_recorded);
    
    // 更新 WAV 頭
    if (f) {
        uint32_t data_size = samples_recorded * sizeof(int16_t);
        
        wav_header_t header;
        memcpy(header.riff, "RIFF", 4);
        header.chunk_size = 36 + data_size;
        memcpy(header.wave, "WAVE", 4);
        memcpy(header.fmt, "fmt ", 4);
        header.fmt_size = 16;
        header.audio_format = 1;
        header.num_channels = 1;
        header.sample_rate = I2S_SAMPLE_RATE;
        header.byte_rate = I2S_SAMPLE_RATE * 2;
        header.block_align = 2;
        header.bits_per_sample = 16;
        memcpy(header.data, "data", 4);
        header.data_size = data_size;
        
        fseek(f, 0, SEEK_SET);
        fwrite(&header, 1, sizeof(header), f);
        fclose(f);
        
        ESP_LOGI(TAG, "✅ 保存成功: %s (%u bytes)", filename, data_size + sizeof(header));
    }
    
    // 上傳到服務器（讀取前 2 秒）
    if (wifi_is_connected() && storage_mounted) {
        ESP_LOGI(TAG, "📤 準備上傳到服務器...");
        
        // 分配 2 秒音頻緩衝區
        size_t upload_samples = I2S_SAMPLE_RATE * 2;
        int16_t *upload_buffer = (int16_t*)malloc(upload_samples * sizeof(int16_t));
        
        if (upload_buffer) {
            // 從文件讀取前 2 秒
            FILE* rf = fopen(filepath, "rb");
            if (rf) {
                fseek(rf, sizeof(wav_header_t), SEEK_SET);
                size_t read_samples = fread(upload_buffer, sizeof(int16_t), upload_samples, rf);
                fclose(rf);
                
                if (read_samples > 0) {
                    esp_err_t ret = upload_audio_json(SERVER_URL, API_KEY, 
                                                      upload_buffer, read_samples, 
                                                      I2S_SAMPLE_RATE);
                    if (ret == ESP_OK) {
                        ESP_LOGI(TAG, "✅ 服務器上傳成功");
                    } else {
                        ESP_LOGE(TAG, "❌ 服務器上傳失敗");
                    }
                }
            }
            free(upload_buffer);
        } else {
            ESP_LOGW(TAG, "⚠️  記憶體不足，跳過上傳");
        }
    }
    
    free(temp_buffer);
    
    // 列出文件
    if (storage_mounted) {
        list_files();
    }
}

// 語音檢測任務
static void voice_detection_task(void *pvParameters) {
    int16_t *buffer = (int16_t*)malloc(KEYWORD_SAMPLES * sizeof(int16_t));
    if (!buffer) {
        ESP_LOGE(TAG, "❌ 無法分配檢測緩衝區");
        vTaskDelete(NULL);
        return;
    }
    
    ESP_LOGI(TAG, "🎤 開始監聽語音...");
    ESP_LOGI(TAG, "💡 請對著麥克風說話來觸發錄音");
    
    size_t bytes_read;
    int cooldown = 0;
    int consecutive_voice = 0;
    
    while (1) {
        esp_err_t ret = i2s_read(I2S_NUM, buffer, 
                                 KEYWORD_SAMPLES * sizeof(int16_t), 
                                 &bytes_read, pdMS_TO_TICKS(100));
        
        if (ret == ESP_OK && bytes_read > 0) {
            int samples = bytes_read / sizeof(int16_t);
            
            if (cooldown > 0) {
                cooldown--;
                vTaskDelay(pdMS_TO_TICKS(10));
                continue;
            }
            
            if (detect_voice(buffer, samples)) {
                consecutive_voice++;
                
                if (consecutive_voice >= 3) {
                    ESP_LOGI(TAG, "🔊 檢測到語音！");
                    
                    record_save_and_upload();
                    
                    consecutive_voice = 0;
                    cooldown = 30;
                    
                    ESP_LOGI(TAG, "🔄 繼續監聽...");
                }
            } else {
                consecutive_voice = 0;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "========================================");
    ESP_LOGI(TAG, "🚀 Hi ESP Flash 存儲版本");
    ESP_LOGI(TAG, "========================================");
    
    // 初始化 NVS
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 初始化 Flash 存儲
    ESP_LOGI(TAG, "💾 初始化 Flash 存儲...");
    ret = init_flash_storage();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ Flash 存儲初始化失敗");
        return;
    }
    
    // 初始化 WiFi
    ESP_LOGI(TAG, "📡 初始化 WiFi...");
    ret = wifi_init_sta(WIFI_SSID, WIFI_PASSWORD);
    if (ret != ESP_OK) {
        ESP_LOGW(TAG, "⚠️  WiFi 連接失敗");
    }
    
    // 初始化 INMP441
    ESP_LOGI(TAG, "🎤 初始化 INMP441...");
    ret = init_inmp441();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "❌ INMP441 初始化失敗");
        return;
    }
    
    ESP_LOGI(TAG, "");
    ESP_LOGI(TAG, "✅ 系統初始化完成");
    ESP_LOGI(TAG, "📌 功能:");
    ESP_LOGI(TAG, "   ✓ 語音檢測");
    ESP_LOGI(TAG, "   ✓ Flash 存儲 (12MB 可用)");
    ESP_LOGI(TAG, "   ✓ 服務器上傳");
    ESP_LOGI(TAG, "   ✓ 5 秒錄音");
    ESP_LOGI(TAG, "");
    
    // 創建語音檢測任務
    xTaskCreate(voice_detection_task, "voice_detect", 8192, NULL, 5, NULL);
}
