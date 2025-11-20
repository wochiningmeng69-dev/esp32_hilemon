# 硬件設置指南

## INMP441 麥克風

### 引腳說明

| INMP441 | 功能 | 說明 |
|---------|------|------|
| VDD | 電源 | 3.3V 電源 |
| GND | 地線 | 接地 |
| L/R | 聲道選擇 | GND=左聲道, VDD=右聲道 |
| WS | 字選擇 | I2S 字時鐘 (LRCLK) |
| SCK | 串行時鐘 | I2S 位時鐘 (BCLK) |
| SD | 串行數據 | I2S 數據輸出 |

### 推薦接線

| INMP441 | ESP32-S3 | 說明 |
|---------|----------|------|
| VDD | 3.3V | ⚠️ 不是 5V！ |
| GND | GND | 電源負極 |
| L/R | GND | 左聲道選擇 |
| WS | GPIO 38 | I2S 字時鐘 |
| SCK | GPIO 39 | I2S 位時鐘 |
| SD | GPIO 37 | I2S 數據 |

### 接線圖

```
ESP32-S3                INMP441
┌─────────────┐         ┌─────────────┐
│    3.3V     │────────▶│    VDD      │
│    GND      │────────▶│    GND      │
│    GND      │────────▶│    L/R      │ (左聲道)
│  GPIO 38    │────────▶│    WS       │
│  GPIO 39    │────────▶│    SCK      │
│  GPIO 37    │◀────────│    SD       │
└─────────────┘         └─────────────┘
```

### 硬件檢查清單

- [ ] 所有連接牢固
- [ ] 電源電壓正確（3.3V）
- [ ] L/R 引腳接地（選擇左聲道）
- [ ] 沒有短路
- [ ] INMP441 模組完好無損

### 改善音質（可選）

1. **添加濾波電容**：在 VDD 和 GND 之間添加 100nF 電容
2. **縮短線材**：使用 < 10cm 的短線
3. **改善接地**：確保 GND 連接牢固
4. **遠離干擾源**：遠離電源線、WiFi 天線

---

## SD 卡模組（可選）

### SPI 模式（推薦）

| SD 卡模組 | ESP32-S3 |
|----------|----------|
| CS       | GPIO 10  |
| MOSI     | GPIO 11  |
| CLK      | GPIO 12  |
| MISO     | GPIO 13  |
| VCC      | 3.3V     |
| GND      | GND      |

### SD 卡要求

- **格式**：FAT32
- **容量**：建議 4GB - 32GB
- **速度**：Class 10 或更高

### 功能

- 自動保存錄音到 SD 卡
- 離線工作（無需 WiFi）
- 本地備份
- 文件格式：WAV（16kHz, 16-bit, 單聲道）

---

## PSRAM 配置

### 檢查 PSRAM

ESP32-S3 部分型號內建 PSRAM（如 ESP32-S3-N16R8 的 R8 表示 8MB PSRAM）。

### 啟用 PSRAM

PSRAM 已在 `sdkconfig.defaults` 中配置：

```
CONFIG_SPIRAM=y
CONFIG_SPIRAM_MODE_OCT=y
CONFIG_SPIRAM_SPEED_80M=y
CONFIG_SPIRAM_USE_MALLOC=y
```

### 驗證 PSRAM

啟動時查看日誌：

```
I (xxx) spiram: Found 8MB PSRAM device
I (xxx) spiram: Speed: 80MHz
I (xxx) HI_ESP_KEYWORD: 可用 PSRAM: 8192 KB
```

### PSRAM 用途

- 大型音頻緩衝區（468 KB @ 48kHz）
- 機器學習模型數據
- 臨時數據存儲

---

## 電源要求

### 最小電源規格

- **電壓**：5V（USB）
- **電流**：≥ 500mA
- **穩定性**：紋波 < 100mV

### 功耗估算

| 模式 | 電流 |
|------|------|
| 待機 | ~80mA |
| WiFi 連接 | ~150mA |
| 錄音中 | ~200mA |
| 上傳中 | ~250mA |

### 電源建議

- 使用優質 USB 線（短且粗）
- 避免使用 USB Hub
- 如果不穩定，使用外部 5V 電源

---

## 故障排除

### 麥克風無聲音

**檢查：**
1. VDD 是否連接到 3.3V（不是 5V）
2. L/R 是否接地
3. 引腳連接是否正確
4. 麥克風是否損壞

**測試：**
```bash
switch_mode.bat test
```

### 噪音太大

**硬件改善：**
1. 添加 100nF 濾波電容
2. 縮短線材
3. 改善接地
4. 遠離干擾源

**軟件調整：**
```c
// 在 hi_esp_keyword.c 中
#define NOISE_GATE_THRESHOLD  100  // 增加噪音門限
```

### SD 卡初始化失敗

**檢查：**
1. SD 卡格式是否為 FAT32
2. 接線是否正確
3. 電源是否穩定
4. SD 卡是否損壞

**解決：**
- 重新格式化 SD 卡為 FAT32
- 更換 SD 卡
- 檢查電源供應

---

## 自定義引腳配置

如果需要使用不同的 GPIO 引腳，修改 `main/hi_esp_inmp441.c`：

```c
#define I2S_BCK_PIN     GPIO_NUM_39  // SCK 引腳
#define I2S_WS_PIN      GPIO_NUM_38  // WS 引腳
#define I2S_DATA_PIN    GPIO_NUM_37  // SD 引腳
```

### 可用 GPIO

- **推薦**：GPIO 21, 22, 23, 25, 26, 27, 32, 33, 37, 38, 39
- **避免**：GPIO 0, 2, 4, 5, 12, 15（啟動時有特殊功能）

---

## 性能優化

### 降低延遲

```c
#define I2S_DMA_BUF_COUNT   4   // 減少 DMA 緩衝區數量
#define I2S_DMA_BUF_LEN     512 // 減小緩衝區大小
```

### 提高音質

```c
#define I2S_SAMPLE_RATE     32000  // 提高採樣率
```

### 降低功耗

```c
// 不使用時關閉 I2S
i2s_driver_uninstall(I2S_NUM_0);
```
