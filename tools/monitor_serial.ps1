# PowerShell串口監控腳本
param(
    [string]$Port = "COM3",
    [int]$BaudRate = 115200
)

try {
    # 創建串口對象
    $serialPort = New-Object System.IO.Ports.SerialPort
    $serialPort.PortName = $Port
    $serialPort.BaudRate = $BaudRate
    $serialPort.Parity = [System.IO.Ports.Parity]::None
    $serialPort.DataBits = 8
    $serialPort.StopBits = [System.IO.Ports.StopBits]::One
    $serialPort.Handshake = [System.IO.Ports.Handshake]::None
    $serialPort.ReadTimeout = 1000
    
    # 打開串口
    $serialPort.Open()
    Write-Host "已連接到 $Port，波特率 $BaudRate" -ForegroundColor Green
    Write-Host "按 Ctrl+C 退出監控" -ForegroundColor Yellow
    Write-Host ("-" * 50)
    
    # 監控循環
    while ($true) {
        try {
            if ($serialPort.BytesToRead -gt 0) {
                $data = $serialPort.ReadLine()
                Write-Host $data
            }
            Start-Sleep -Milliseconds 10
        }
        catch [System.TimeoutException] {
            # 忽略超時異常，繼續監控
        }
    }
}
catch {
    Write-Host "錯誤: $($_.Exception.Message)" -ForegroundColor Red
    Write-Host "請檢查:" -ForegroundColor Yellow
    Write-Host "1. ESP32是否已連接" -ForegroundColor Yellow
    Write-Host "2. 端口號是否正確 (當前使用 $Port)" -ForegroundColor Yellow
    Write-Host "3. 其他程序是否正在使用該端口" -ForegroundColor Yellow
}
finally {
    if ($serialPort -and $serialPort.IsOpen) {
        $serialPort.Close()
        Write-Host "串口已關閉" -ForegroundColor Green
    }
}