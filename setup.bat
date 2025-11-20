@echo off
REM Hi ESP 專案快速設置腳本

echo.
echo ========================================
echo   Hi ESP 語音關鍵詞檢測系統
echo ========================================
echo.

REM 檢查 ESP-IDF 環境
if not defined IDF_PATH (
    echo 正在設置 ESP-IDF 環境...
    call scripts\setup_idf.bat
) else (
    echo ✅ ESP-IDF 環境已設置
)

echo.
echo 專案已準備就緒！
echo.
echo 📚 快速開始：
echo.
echo 1. 連接硬件（參考 docs\HARDWARE_SETUP.md）
echo 2. 配置 WiFi（編輯 main\hi_esp_keyword.c）
echo 3. 編譯專案：scripts\build.bat
echo 4. 燒錄設備：scripts\flash.bat COM3
echo 5. 監控輸出：scripts\monitor.bat COM3
echo.
echo 📖 更多信息：
echo    - README.md - 專案概述
echo    - QUICK_REFERENCE.md - 快速參考
echo    - docs\ - 詳細文檔
echo.

pause
