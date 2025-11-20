# 快速參考

## 🚀 常用命令

### 環境設置
```bash
scripts\setup_idf.bat
```

### 編譯和燒錄
```bash
# 編譯
scripts\build.bat

# 燒錄（默認 COM3）
scripts\flash.bat

# 燒錄到指定端口
scripts\flash.bat COM4

# 監控
scripts\monitor.bat

# 一次完成（手動）
idf.py -p COM3 flash monitor
```

### 模式切換
```bash
# 關鍵詞檢測模式
scripts\switch_mode.bat keyword

# 測試模式
scripts\switch_mode.bat test
```

---

## 📁 重要文件位置

### 文檔
- `README.md` - 專案概述
- `docs/HARDWARE_SETUP.md` - 硬件設置
- `docs/DEVELOPMENT.md` - 開發指南
- `docs/TROUBLESHOOTING.md` - 故障排除
- `docs/ML_TRAINING.md` - ML 訓練

### 程式碼
- `main/hi_esp_keyword.c` - 關鍵詞檢測（主程式）
- `main/hi_esp_collect.c` - 數據收集
- `main/hi_esp_inmp441.c` - 音頻驅動
- `main/wifi_manager.c` - WiFi 管理
- `main/audio_upload_optimized.c` - 音頻上傳
- `main/sd_card_manager.c` - SD 卡管理

### 配置
- `sdkconfig.defaults` - 默認配置
- `main/CMakeLists.txt` - 組件配置
- `CMakeLists.txt` - 專案配置

---

## 🔧 配置修改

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
#define KEYWORD_WINDOW_MS   500     // 檢測窗口
#define RECORD_TIME_MS      3000    // 錄音時長
```

### 音頻參數
```c
#define I2S_SAMPLE_RATE     16000   // 採樣率
```

---

## 🔌 硬件連接

### INMP441 麥克風
| INMP441 | ESP32-S3 |
|---------|----------|
| VDD     | 3.3V     |
| GND     | GND      |
| L/R     | GND      |
| WS      | GPIO 38  |
| SCK     | GPIO 39  |
| SD      | GPIO 37  |

### SD 卡（可選）
| SD 卡 | ESP32-S3 |
|-------|----------|
| CS    | GPIO 10  |
| MOSI  | GPIO 11  |
| CLK   | GPIO 12  |
| MISO  | GPIO 13  |
| VCC   | 3.3V     |
| GND   | GND      |

---

## 🐛 常見問題

### WiFi 連接失敗
```bash
# 檢查配置
# 確認是 2.4GHz WiFi
# 檢查信號強度
```

### 麥克風無聲音
```bash
# 檢查接線
# 確認 VDD 是 3.3V（不是 5V）
# 確認 L/R 接地
# 運行測試模式
scripts\switch_mode.bat test
```

### 端口被佔用
```bash
# 關閉監控窗口（Ctrl + ]）
# 或重新插拔 USB
```

### 檢測不準確
```c
// 調整能量閾值
#define ENERGY_THRESHOLD  250000  // 降低更敏感
#define ENERGY_THRESHOLD  400000  // 提高更嚴格
```

---

## 📊 當前配置

| 項目 | 值 |
|------|-----|
| 採樣率 | 16 kHz |
| 錄音時長 | 3 秒 |
| 記憶體需求 | 96 KB |
| 檢測準確度 | 70-80% |
| 能量閾值 | 300000 |

---

## 🎯 工作流程

### 開發流程
```bash
1. 修改代碼
2. scripts\build.bat
3. scripts\flash.bat
4. scripts\monitor.bat
5. 測試和調試
```

### ML 訓練流程
```bash
1. scripts\switch_mode.bat collect
2. scripts\build.bat
3. scripts\flash.bat
4. 收集數據（110 個樣本）
5. 取出 SD 卡，複製 training_data
6. python tools\train_model.py
7. scripts\switch_mode.bat keyword
8. scripts\build.bat
9. scripts\flash.bat
```

---

## 💡 快速技巧

### 查看可用記憶體
```c
ESP_LOGI(TAG, "可用 DRAM: %lu KB", 
         heap_caps_get_free_size(MALLOC_CAP_8BIT) / 1024);
```

### 查看編譯大小
```bash
idf.py size
```

### 清理建置
```bash
idf.py clean          # 清理建置文件
idf.py fullclean      # 完全清理
```

### 查看日誌
```bash
# 實時監控
idf.py -p COM3 monitor

# 保存日誌
idf.py -p COM3 monitor > log.txt
```

### 退出監控
```
按 Ctrl + ]
```

---

## 📞 獲取幫助

1. 查看 `docs/TROUBLESHOOTING.md`
2. 查看 `README.md`
3. 查看 `CHANGELOG.md`
4. 查看 ESP-IDF 文檔

---

## 🔗 有用的鏈接

- [ESP-IDF 文檔](https://docs.espressif.com/projects/esp-idf/)
- [ESP32-S3 技術規格](https://www.espressif.com/en/products/socs/esp32-s3)
- [INMP441 數據手冊](https://invensense.tdk.com/products/digital/inmp441/)
- [I2S 音頻指南](https://docs.espressif.com/projects/esp-idf/en/latest/esp32/api-reference/peripherals/i2s.html)
