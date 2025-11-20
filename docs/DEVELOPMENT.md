# 開發指南

## 環境設置

### Windows

```bash
# 1. 安裝 ESP-IDF v5.5
# 下載並運行安裝程序：https://dl.espressif.com/dl/esp-idf/

# 2. 設置環境
setup_idf.bat

# 3. 驗證安裝
idf.py --version
```

### Linux/Mac

```bash
# 1. 安裝依賴
sudo apt-get install git wget flex bison gperf python3 python3-pip python3-venv cmake ninja-build ccache libffi-dev libssl-dev dfu-util libusb-1.0-0

# 2. 克隆 ESP-IDF
mkdir -p ~/esp
cd ~/esp
git clone --recursive https://github.com/espressif/esp-idf.git
cd esp-idf
git checkout v5.5

# 3. 安裝工具
./install.sh esp32s3

# 4. 設置環境
. $HOME/esp/esp-idf/export.sh
```

---

## 編譯和燒錄

### 使用批次腳本（Windows）

```bash
# 完整流程
build.bat              # 編譯
flash.bat              # 燒錄
monitor.bat            # 監控

# 或一次完成
scripts\build_flash_monitor.bat
```

### 使用 idf.py

```bash
# 配置專案
idf.py menuconfig

# 編譯
idf.py build

# 燒錄
idf.py -p COM3 flash

# 監控
idf.py -p COM3 monitor

# 一次完成
idf.py -p COM3 flash monitor
```

### 清理建置

```bash
# 清理建置文件
idf.py clean

# 完全清理（包括配置）
idf.py fullclean
```

---

## 工作模式

### 關鍵詞檢測模式（默認）

```bash
switch_mode.bat keyword
build.bat
flash.bat
```

**功能：**
- 持續監聽 "Hi ESP"
- 自動錄音 3 秒
- 上傳到服務器

### 數據收集模式

```bash
switch_mode.bat collect
build.bat
flash.bat
```

**功能：**
- 收集訓練數據
- 保存到 SD 卡
- 用於 ML 模型訓練

### 測試模式

```bash
switch_mode.bat test
build.bat
flash.bat
```

**功能：**
- 測試麥克風
- 顯示音頻數據
- 調試硬件問題

---

## 配置選項

### WiFi 設置

編輯 `main/hi_esp_keyword.c`：

```c
#define WIFI_SSID       "你的WiFi名稱"
#define WIFI_PASSWORD   "你的WiFi密碼"
```

### 服務器設置

```c
#define SERVER_URL      "http://your-server.com/api/audio"
#define API_KEY         "your-api-key"
```

### 檢測參數

```c
#define ENERGY_THRESHOLD    300000  // 能量閾值
#define KEYWORD_WINDOW_MS   500     // 檢測窗口（毫秒）
#define RECORD_TIME_MS      3000    // 錄音時長（毫秒）
```

### 音頻參數

```c
#define I2S_SAMPLE_RATE     16000   // 採樣率（Hz）
#define I2S_BITS_PER_SAMPLE 32      // 位深度
```

---

## 調試技巧

### 增加日誌級別

```bash
idf.py menuconfig
# Component config → Log output → Default log verbosity → Debug
```

或在代碼中：

```c
esp_log_level_set("*", ESP_LOG_DEBUG);
esp_log_level_set("HI_ESP", ESP_LOG_VERBOSE);
```

### 監控記憶體

```c
ESP_LOGI(TAG, "可用 DRAM: %lu KB", 
         heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024);
ESP_LOGI(TAG, "可用 PSRAM: %lu KB", 
         heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024);
```

### 性能分析

```c
#include "esp_timer.h"

int64_t start = esp_timer_get_time();
// 你的代碼
int64_t end = esp_timer_get_time();
ESP_LOGI(TAG, "執行時間: %lld us", end - start);
```

### 查看任務狀態

```c
#include "freertos/task.h"

char buffer[2048];
vTaskList(buffer);
ESP_LOGI(TAG, "任務列表:\n%s", buffer);
```

---

## 代碼結構

### 主要組件

```
main/
├── core/
│   └── main.c              # 程式入口
├── audio/
│   ├── hi_esp_inmp441.c    # I2S 音頻驅動
│   └── audio_upload.c      # 音頻上傳
├── keyword/
│   └── hi_esp_keyword.c    # 關鍵詞檢測
├── storage/
│   ├── sd_card_manager.c   # SD 卡管理
│   └── data_collector.c    # 數據收集
└── network/
    └── wifi_manager.c      # WiFi 管理
```

### 添加新功能

1. **創建新文件**

```c
// main/my_feature.c
#include "my_feature.h"

void my_feature_init(void) {
    // 初始化代碼
}
```

2. **創建頭文件**

```c
// main/my_feature.h
#ifndef MY_FEATURE_H
#define MY_FEATURE_H

void my_feature_init(void);

#endif
```

3. **更新 CMakeLists.txt**

```cmake
idf_component_register(
    SRCS "hi_esp_keyword.c"
         "my_feature.c"  # 添加新文件
    ...
)
```

---

## 測試

### 單元測試

```bash
cd tests
pytest test_hi_esp.py
```

### 硬件測試

```bash
# 測試麥克風
switch_mode.bat test
build.bat
flash.bat

# 測試 WiFi
# 查看串口輸出中的 WiFi 連接狀態

# 測試上傳
# 說 "Hi ESP" 並檢查服務器日誌
```

### 性能測試

```c
// 測試檢測延遲
int64_t detect_start = esp_timer_get_time();
// 檢測代碼
int64_t detect_end = esp_timer_get_time();
ESP_LOGI(TAG, "檢測延遲: %lld ms", (detect_end - detect_start) / 1000);

// 測試上傳速度
int64_t upload_start = esp_timer_get_time();
// 上傳代碼
int64_t upload_end = esp_timer_get_time();
ESP_LOGI(TAG, "上傳時間: %lld ms", (upload_end - upload_start) / 1000);
```

---

## 常見任務

### 更改採樣率

```c
// main/hi_esp_keyword.c
#define I2S_SAMPLE_RATE  32000  // 改為 32kHz
```

重新計算緩衝區大小：

```c
#define TOTAL_SAMPLES  (I2S_SAMPLE_RATE * RECORD_TIME_MS / 1000)
```

### 更改錄音時長

```c
#define RECORD_TIME_MS  5000  // 改為 5 秒
```

### 添加新的檢測算法

```c
bool my_detection_algorithm(int16_t *audio, size_t len) {
    // 你的檢測邏輯
    return true;  // 檢測到關鍵詞
}

// 在主循環中使用
if (my_detection_algorithm(buffer, samples)) {
    start_recording();
}
```

### 支持多個關鍵詞

```c
typedef enum {
    KEYWORD_HI_ESP,
    KEYWORD_HELLO,
    KEYWORD_TEST
} keyword_t;

keyword_t detect_keyword(int16_t *audio, size_t len) {
    // 檢測邏輯
    return KEYWORD_HI_ESP;
}
```

---

## 優化建議

### 記憶體優化

```c
// 使用 PSRAM 分配大型緩衝區
int16_t *buffer = heap_caps_malloc(size, MALLOC_CAP_SPIRAM);

// 及時釋放不用的記憶體
free(buffer);
buffer = NULL;

// 使用靜態分配（如果大小固定）
static int16_t buffer[48000];
```

### 性能優化

```c
// 使用 DMA 減少 CPU 負載
i2s_config.use_apll = true;

// 降低任務優先級（如果不緊急）
xTaskCreate(task, "task", 4096, NULL, 5, NULL);  // 優先級 5

// 使用看門狗避免阻塞
esp_task_wdt_add(NULL);
esp_task_wdt_reset();
```

### 功耗優化

```c
// 使用 Light Sleep
esp_sleep_enable_timer_wakeup(1000000);  // 1 秒
esp_light_sleep_start();

// 降低 CPU 頻率
esp_pm_config_esp32s3_t pm_config = {
    .max_freq_mhz = 160,
    .min_freq_mhz = 80,
};
esp_pm_configure(&pm_config);
```

---

## 版本控制

### Git 工作流

```bash
# 創建新分支
git checkout -b feature/my-feature

# 提交更改
git add .
git commit -m "Add my feature"

# 推送到遠程
git push origin feature/my-feature

# 合併到主分支
git checkout main
git merge feature/my-feature
```

### 版本標籤

```bash
# 創建標籤
git tag -a v1.0.0 -m "Release version 1.0.0"

# 推送標籤
git push origin v1.0.0
```

---

## 持續集成

### GitHub Actions 示例

```yaml
name: Build

on: [push, pull_request]

jobs:
  build:
    runs-on: ubuntu-latest
    steps:
      - uses: actions/checkout@v2
      - name: Setup ESP-IDF
        uses: espressif/esp-idf-ci-action@v1
      - name: Build
        run: idf.py build
```

---

## 文檔

### 生成 API 文檔

```bash
# 安裝 Doxygen
sudo apt-get install doxygen

# 生成文檔
doxygen Doxyfile

# 查看文檔
open docs/html/index.html
```

### 代碼註釋規範

```c
/**
 * @brief 初始化 INMP441 麥克風
 * 
 * @param sample_rate 採樣率（Hz）
 * @return esp_err_t ESP_OK 成功，其他失敗
 */
esp_err_t inmp441_init(uint32_t sample_rate);
```
