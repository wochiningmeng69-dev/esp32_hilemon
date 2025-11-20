# 故障排除指南

## WiFi 問題

### WiFi 連接失敗

**症狀：**
```
❌ WiFi 初始化失敗
❌ WiFi 連接超時
```

**解決方法：**

1. **檢查配置**
   ```c
   #define WIFI_SSID       "正確的WiFi名稱"
   #define WIFI_PASSWORD   "正確的密碼"
   ```

2. **確認 WiFi 頻段**
   - ESP32 只支持 2.4GHz
   - 不支持 5GHz WiFi

3. **檢查信號強度**
   - 將 ESP32 靠近路由器
   - RSSI 應該 > -70 dBm

4. **增加重試次數**
   ```c
   #define MAX_RETRY  10  // 增加到 10 次
   ```

### WiFi 頻繁斷線

**解決方法：**

1. **啟用自動重連**
   ```c
   esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
   esp_wifi_set_auto_connect(true);
   ```

2. **檢查電源穩定性**
   - 使用優質 USB 線
   - 避免使用 USB Hub

3. **降低功耗模式**
   ```c
   esp_wifi_set_ps(WIFI_PS_NONE);  // 關閉省電模式
   ```

---

## 麥克風問題

### 麥克風無聲音

**症狀：**
```
能量: 0
範圍: 0 ~ 0
非零樣本: 0%
```

**解決方法：**

1. **檢查接線**
   - VDD → 3.3V（⚠️ 不是 5V）
   - GND → GND
   - L/R → GND（必須接地）
   - WS → GPIO 38
   - SCK → GPIO 39
   - SD → GPIO 37

2. **運行測試程序**
   ```bash
   switch_mode.bat test
   build.bat
   flash.bat
   ```

3. **檢查麥克風**
   - 更換新的 INMP441 模組
   - 檢查是否有物理損壞

### 噪音太大

**症狀：**
```
能量值波動很大
有持續的背景噪音
```

**硬件改善：**

1. **添加濾波電容**
   - 在 VDD 和 GND 之間添加 100nF 電容

2. **縮短線材**
   - 使用 < 10cm 的短線
   - 使用屏蔽線

3. **改善接地**
   - 確保 GND 連接牢固
   - 使用粗的地線

4. **遠離干擾源**
   - 遠離電源線
   - 遠離 WiFi 天線
   - 遠離電機

**軟件調整：**

```c
// 增加噪音門限
#define NOISE_GATE_THRESHOLD  100  // 從 50 增加到 100

// 增強高通濾波
float alpha = 0.97;  // 從 0.99 改為 0.97
```

### 聲音失真

**症狀：**
- 聲音聽起來像電音
- 聲音不自然

**解決方法：**

1. **降低降噪強度**
   ```c
   #define NOISE_GATE_THRESHOLD  30  // 降低閾值
   float alpha = 0.99;  // 使用輕度濾波
   ```

2. **檢查採樣率**
   ```c
   #define I2S_SAMPLE_RATE  16000  // 確保正確
   ```

3. **檢查位深度**
   ```c
   #define I2S_BITS_PER_SAMPLE  32  // 使用 32 位
   ```

---

## 檢測問題

### 檢測不到關鍵詞

**症狀：**
- 清楚說 "Hi ESP" 也不觸發
- 能量值很低

**解決方法：**

1. **降低能量閾值**
   ```c
   #define ENERGY_THRESHOLD  150000  // 從 300000 降低
   ```

2. **調整說話方式**
   - 距離：20-40cm
   - 音量：正常說話
   - 發音："Hi" (停頓) "ESP"

3. **檢查麥克風方向**
   - INMP441 有方向性
   - 對著麥克風孔說話

4. **運行測試查看能量值**
   ```bash
   switch_mode.bat test
   ```
   
   根據測試結果調整閾值。

### 誤觸發太多

**症狀：**
- 背景噪音觸發錄音
- 說其他詞語也觸發

**解決方法：**

1. **提高能量閾值**
   ```c
   #define ENERGY_THRESHOLD  400000  // 從 300000 提高
   ```

2. **收緊檢測參數**
   ```c
   // 要求更多連續塊
   if (hi_count < 2) continue;  // 從 1 改為 2
   if (esp_count < 2) continue;  // 從 1 改為 2
   
   // 更嚴格的停頓要求
   pause < THRESHOLD * 0.4  // 從 0.5 改為 0.4
   ```

3. **訓練 ML 模型**
   - 參考 [ML_TRAINING.md](ML_TRAINING.md)
   - 準確度可提升到 90-98%

### 檢測延遲太長

**症狀：**
- 說完 "Hi ESP" 後很久才觸發

**解決方法：**

1. **減小檢測窗口**
   ```c
   #define KEYWORD_WINDOW_MS  300  // 從 500 改為 300
   ```

2. **減小 DMA 緩衝區**
   ```c
   #define I2S_DMA_BUF_LEN  512  // 從 1024 改為 512
   ```

3. **提高任務優先級**
   ```c
   xTaskCreate(task, "task", 4096, NULL, 10, NULL);  // 優先級 10
   ```

---

## 上傳問題

### 上傳失敗

**症狀：**
```
❌ 音頻上傳失敗
❌ HTTP POST 失敗
```

**解決方法：**

1. **檢查服務器 URL**
   ```c
   #define SERVER_URL "http://your-server.com/api/audio"
   ```
   - 確認 URL 正確
   - 確認服務器正在運行

2. **檢查 API Key**
   ```c
   #define API_KEY "your-api-key"
   ```

3. **增加超時時間**
   ```c
   .timeout_ms = 30000,  // 增加到 30 秒
   ```

4. **檢查記憶體**
   - 上傳需要約 200KB RAM
   - 如果不足，減少錄音時間

5. **查看 HTTP 狀態碼**
   - 200/201：成功
   - 400：請求格式錯誤
   - 401：API Key 錯誤
   - 500：服務器錯誤

### 上傳速度慢

**解決方法：**

1. **檢查網絡速度**
   - 測試 WiFi 信號強度
   - 靠近路由器

2. **減少數據大小**
   ```c
   #define RECORD_TIME_MS  2000  // 減少到 2 秒
   ```

3. **使用壓縮**
   - 考慮使用 OPUS 編碼
   - 或降低採樣率

---

## 記憶體問題

### 記憶體不足

**症狀：**
```
❌ 無法分配音頻緩衝區
❌ malloc 失敗
```

**解決方法：**

1. **啟用 PSRAM**
   - 檢查 `sdkconfig.defaults`
   - 確認 `CONFIG_SPIRAM=y`

2. **減少緩衝區大小**
   ```c
   #define RECORD_TIME_MS  2000  // 從 3000 改為 2000
   #define I2S_SAMPLE_RATE  16000  // 保持 16kHz
   ```

3. **使用 PSRAM 分配**
   ```c
   int16_t *buffer = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);
   ```

4. **及時釋放記憶體**
   ```c
   free(buffer);
   buffer = NULL;
   ```

### PSRAM 未檢測到

**症狀：**
```
可用 PSRAM: 0 KB
```

**解決方法：**

1. **檢查硬件**
   - 確認開發板有 PSRAM
   - ESP32-S3-N16R8 的 R8 表示 8MB PSRAM

2. **重新配置**
   ```bash
   idf.py menuconfig
   # Component config → ESP PSRAM
   # 選擇 Octal PSRAM
   ```

3. **完整重建**
   ```bash
   idf.py fullclean
   idf.py build
   ```

---

## SD 卡問題

### SD 卡初始化失敗

**症狀：**
```
❌ SD 卡初始化失敗: ESP_ERR_TIMEOUT
```

**解決方法：**

1. **檢查接線**
   - CS → GPIO 10
   - MOSI → GPIO 11
   - CLK → GPIO 12
   - MISO → GPIO 13

2. **檢查 SD 卡**
   - 格式：FAT32
   - 容量：4GB - 32GB
   - 速度：Class 10

3. **重新格式化**
   ```bash
   # Windows
   format X: /FS:FAT32
   
   # Linux
   sudo mkfs.vfat -F 32 /dev/sdX
   ```

4. **檢查電源**
   - SD 卡需要較大電流
   - 使用優質電源

### 無法寫入文件

**症狀：**
```
❌ 無法創建文件
```

**解決方法：**

1. **檢查寫保護**
   - SD 卡側面的開關

2. **檢查空間**
   - 確保有足夠空間

3. **檢查權限**
   - 重新格式化 SD 卡

---

## 編譯問題

### 編譯錯誤

**常見錯誤：**

1. **找不到頭文件**
   ```
   fatal error: xxx.h: No such file or directory
   ```
   
   **解決：**
   - 檢查 `#include` 路徑
   - 更新 `CMakeLists.txt` 中的 `INCLUDE_DIRS`

2. **未定義的引用**
   ```
   undefined reference to `xxx'
   ```
   
   **解決：**
   - 檢查函數聲明和定義
   - 更新 `CMakeLists.txt` 中的 `PRIV_REQUIRES`

3. **記憶體不足**
   ```
   region `iram0_0_seg' overflowed
   ```
   
   **解決：**
   - 減少代碼大小
   - 使用 `-Os` 優化
   - 移動代碼到 flash

### 燒錄失敗

**症狀：**
```
Could not open COM3, the port is busy
```

**解決方法：**

1. **關閉監控窗口**
   - 按 `Ctrl + ]` 退出監控
   - 或關閉終端

2. **檢查端口**
   ```bash
   check_port.bat
   ```

3. **重新插拔 USB**
   - 拔掉 USB 線
   - 等待 3 秒
   - 重新插入

4. **更換 USB 端口**
   - 嘗試不同的 USB 端口

---

## 性能問題

### CPU 使用率過高

**解決方法：**

1. **降低採樣率**
   ```c
   #define I2S_SAMPLE_RATE  8000  // 降低到 8kHz
   ```

2. **增加 DMA 緩衝區**
   ```c
   #define I2S_DMA_BUF_LEN  1024  // 增加緩衝區
   ```

3. **降低任務優先級**
   ```c
   xTaskCreate(task, "task", 4096, NULL, 5, NULL);  // 優先級 5
   ```

### 系統重啟

**症狀：**
- 系統頻繁重啟
- 看門狗超時

**解決方法：**

1. **增加看門狗超時**
   ```c
   esp_task_wdt_init(30, true);  // 30 秒
   ```

2. **定期重置看門狗**
   ```c
   esp_task_wdt_reset();
   ```

3. **檢查堆疊溢出**
   ```c
   xTaskCreate(task, "task", 8192, NULL, 5, NULL);  // 增加堆疊
   ```

---

## 調試工具

### 串口監控

```bash
# 基本監控
idf.py -p COM3 monitor

# 帶過濾
idf.py -p COM3 monitor --print-filter="HI_ESP:V"

# 保存日誌
idf.py -p COM3 monitor > log.txt
```

### GDB 調試

```bash
# 啟動 OpenOCD
openocd -f board/esp32s3-builtin.cfg

# 啟動 GDB
xtensa-esp32s3-elf-gdb build/ESP32.elf
(gdb) target remote :3333
(gdb) monitor reset halt
(gdb) break app_main
(gdb) continue
```

### 記憶體分析

```bash
# 查看記憶體使用
idf.py size

# 詳細分析
idf.py size-components
idf.py size-files
```

---

## 獲取幫助

如果以上方法都無法解決問題：

1. **收集信息**
   - 完整的串口日誌
   - 硬件連接照片
   - 修改過的配置
   - ESP32 型號
   - ESP-IDF 版本

2. **檢查文檔**
   - [ESP-IDF 文檔](https://docs.espressif.com/projects/esp-idf/)
   - [ESP32 論壇](https://esp32.com/)

3. **提交 Issue**
   - 在 GitHub 上提交 Issue
   - 包含詳細的錯誤信息和日誌
