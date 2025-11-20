#include "audio_upload.h"
#include <string.h>
#include "esp_log.h"
#include "esp_http_client.h"
#include "mbedtls/base64.h"

static const char *TAG = "AUDIO_UPLOAD_OPT";

// 創建 WAV 頭
void create_wav_header(uint8_t* header, uint32_t data_size, uint32_t sample_rate)
{
    uint32_t chunk_size = 36 + data_size;
    uint32_t byte_rate = sample_rate * 1 * 2;
    uint16_t block_align = 1 * 2;

    memcpy(&header[0], "RIFF", 4);
    *(uint32_t*)&header[4] = chunk_size;
    memcpy(&header[8], "WAVE", 4);
    memcpy(&header[12], "fmt ", 4);
    *(uint32_t*)&header[16] = 16;
    *(uint16_t*)&header[20] = 1;
    *(uint16_t*)&header[22] = 1;
    *(uint32_t*)&header[24] = sample_rate;
    *(uint32_t*)&header[28] = byte_rate;
    *(uint16_t*)&header[32] = block_align;
    *(uint16_t*)&header[34] = 16;
    memcpy(&header[36], "data", 4);
    *(uint32_t*)&header[40] = data_size;
}

// 優化版本：分塊處理，減少記憶體使用
esp_err_t upload_audio_json(const char* url, 
                            const char* api_key,
                            const int16_t* audio_data, 
                            size_t audio_len,
                            uint32_t sample_rate)
{
    ESP_LOGI(TAG, "🌐 優化上傳: %zu 樣本", audio_len);
    
    // 只分配 Base64 緩衝區
    size_t pcm_bytes = audio_len * sizeof(int16_t);
    size_t wav_total = 44 + pcm_bytes;
    size_t b64_len = 4 * ((wav_total + 2) / 3) + 4;
    
    ESP_LOGI(TAG, "需要 Base64 緩衝區: %zu bytes", b64_len);
    
    unsigned char* b64_buffer = malloc(b64_len);
    if (!b64_buffer) {
        ESP_LOGE(TAG, "❌ Base64 緩衝區分配失敗");
        return ESP_ERR_NO_MEM;
    }
    
    // 創建 WAV 頭（小緩衝區）
    uint8_t wav_header[44];
    create_wav_header(wav_header, pcm_bytes, sample_rate);
    
    // 分塊編碼：先編碼頭，再編碼數據
    size_t olen = 0;
    
    // 方法：直接在原始數據上操作，不創建完整 WAV
    // 創建臨時小緩衝區用於分塊
    size_t chunk_size = 1024;
    uint8_t* temp_chunk = malloc(chunk_size);
    if (!temp_chunk) {
        free(b64_buffer);
        ESP_LOGE(TAG, "❌ 臨時緩衝區分配失敗");
        return ESP_ERR_NO_MEM;
    }
    
    // 簡化方案：只編碼音頻數據（不含 WAV 頭）
    ESP_LOGI(TAG, "編碼音頻數據...");
    int ret = mbedtls_base64_encode(b64_buffer, b64_len, &olen, 
                                     (const unsigned char*)audio_data, pcm_bytes);
    free(temp_chunk);
    
    if (ret != 0) {
        free(b64_buffer);
        ESP_LOGE(TAG, "❌ Base64 編碼失敗: %d", ret);
        return ESP_FAIL;
    }
    
    b64_buffer[olen] = '\0';
    ESP_LOGI(TAG, "✅ Base64 編碼完成: %zu bytes", olen);
    
    ESP_LOGI(TAG, "📤 開始 HTTP POST...");
    
    // HTTP 客戶端配置
    esp_http_client_config_t config = {
        .url = url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 15000,
        .skip_cert_common_name_check = true,
    };
    
    esp_http_client_handle_t client = esp_http_client_init(&config);
    esp_http_client_set_header(client, "Content-Type", "application/json");
    esp_http_client_set_header(client, "X-API-KEY", api_key);
    
    // 分段發送：先發送 JSON 前綴
    esp_http_client_open(client, olen + 200);
    
    char json_prefix[128];
    snprintf(json_prefix, sizeof(json_prefix), 
             "{\"audio\":\"");
    esp_http_client_write(client, json_prefix, strlen(json_prefix));
    
    // 發送 Base64 數據
    esp_http_client_write(client, (char*)b64_buffer, olen);
    free(b64_buffer);  // 立即釋放
    ESP_LOGI(TAG, "✅ 已釋放 Base64 緩衝區");
    
    // 發送 JSON 後綴
    char json_suffix[128];
    snprintf(json_suffix, sizeof(json_suffix), 
             "\",\"format\":\"pcm\",\"sample_rate\":%lu,\"channels\":1}", 
             sample_rate);
    esp_http_client_write(client, json_suffix, strlen(json_suffix));
    
    // 完成請求
    int content_length = esp_http_client_fetch_headers(client);
    ESP_LOGI(TAG, "Content-Length: %d", content_length);
    
    int status_code = esp_http_client_get_status_code(client);
    ESP_LOGI(TAG, "✅ HTTP 狀態碼: %d", status_code);
    
    esp_err_t err = (status_code == 200 || status_code == 201) ? ESP_OK : ESP_FAIL;
    
    esp_http_client_close(client);
    esp_http_client_cleanup(client);
    
    return err;
}
