@echo off
REM 燒錄到設備

setlocal

REM 默認端口
set PORT=COM3

REM 如果提供了參數，使用參數作為端口
if not "%1"=="" set PORT=%1

echo 正在燒錄到 %PORT%...
echo.

idf.py -p %PORT% flash

if %ERRORLEVEL% EQU 0 (
    echo.
    echo ✅ 燒錄成功
    echo.
) else (
    echo.
    echo ❌ 燒錄失敗
    echo.
    echo 提示：
    echo 1. 檢查端口是否正確（當前：%PORT%）
    echo 2. 確認沒有其他程序佔用端口
    echo 3. 嘗試重新插拔 USB
    echo.
    pause
    exit /b 1
)

endlocal
