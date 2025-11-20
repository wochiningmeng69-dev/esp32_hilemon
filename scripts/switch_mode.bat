@echo off
REM 切換工作模式

setlocal

if "%1"=="" (
    echo 用法：switch_mode.bat [keyword^|test]
    echo.
    echo 模式說明：
    echo   keyword  - 關鍵詞檢測模式（默認）
    echo   test     - 測試模式（測試麥克風）
    echo.
    exit /b 1
)

set MODE=%1

if "%MODE%"=="keyword" (
    echo 切換到關鍵詞檢測模式...
    echo.
    
    REM 更新 CMakeLists.txt
    (
        echo idf_component_register^(
        echo     SRCS "hi_esp_keyword.c" 
        echo          "wifi_manager.c" 
        echo          "audio_upload_optimized.c" 
        echo          "sd_card_manager.c"
        echo     PRIV_REQUIRES spi_flash driver esp_http_client nvs_flash esp_wifi mbedtls esp-tls fatfs sdmmc vfs
        echo     INCLUDE_DIRS ""
        echo ^)
    ) > main\CMakeLists.txt
    
    echo ✅ 已切換到關鍵詞檢測模式
    
) else if "%MODE%"=="test" (
    echo 切換到測試模式...
    echo.
    
    REM 更新 CMakeLists.txt
    (
        echo idf_component_register^(
        echo     SRCS "hi_esp_inmp441_test.c"
        echo     PRIV_REQUIRES spi_flash driver
        echo     INCLUDE_DIRS ""
        echo ^)
    ) > main\CMakeLists.txt
    
    echo ✅ 已切換到測試模式
    
) else (
    echo 錯誤：未知的模式 "%MODE%"
    echo 可用模式：keyword, test
    exit /b 1
)

echo.
echo 下一步：
echo 1. 運行 scripts\build.bat 編譯
echo 2. 運行 scripts\flash.bat 燒錄
echo.

endlocal
