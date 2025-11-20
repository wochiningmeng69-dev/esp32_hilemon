@echo off
REM 串口監控

setlocal

REM 默認端口
set PORT=COM3

REM 如果提供了參數，使用參數作為端口
if not "%1"=="" set PORT=%1

echo 正在監控 %PORT%...
echo 按 Ctrl+] 退出
echo.

idf.py -p %PORT% monitor

endlocal
