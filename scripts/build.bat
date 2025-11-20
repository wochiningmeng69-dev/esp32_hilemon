@echo off
REM 編譯專案

echo 正在編譯專案...
echo.

idf.py build

if %ERRORLEVEL% EQU 0 (
    echo.
    echo ✅ 編譯成功
    echo.
    idf.py size
) else (
    echo.
    echo ❌ 編譯失敗
    echo.
    pause
    exit /b 1
)
