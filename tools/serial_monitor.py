import serial
import sys

def monitor_serial(port='COM3', baudrate=115200):
    try:
        # 打開串口
        ser = serial.Serial(port, baudrate, timeout=1)
        print(f"已連接到 {port}，波特率 {baudrate}")
        print("按 Ctrl+C 退出監控")
        print("-" * 50)
        
        while True:
            # 讀取串口數據
            if ser.in_waiting > 0:
                data = ser.readline().decode('utf-8', errors='ignore').strip()
                if data:
                    print(data)
                    
    except serial.SerialException as e:
        print(f"串口錯誤: {e}")
        print("請檢查:")
        print("1. ESP32是否已連接")
        print("2. 端口號是否正確 (當前使用 COM3)")
        print("3. 其他程序是否正在使用該端口")
    except KeyboardInterrupt:
        print("\n監控已停止")
    except Exception as e:
        print(f"錯誤: {e}")
    finally:
        if 'ser' in locals() and ser.is_open:
            ser.close()
            print("串口已關閉")

if __name__ == "__main__":
    monitor_serial()