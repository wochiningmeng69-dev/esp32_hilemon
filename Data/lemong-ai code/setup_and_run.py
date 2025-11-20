import os
import sys
import subprocess
import time

# --- 虛擬環境設定 ---
venv_path = os.path.join(os.getcwd(), "venv")
if os.name == "nt":
    python_exec = os.path.join(venv_path, "Scripts", "python.exe")
    pip_exec = os.path.join(venv_path, "Scripts", "pip.exe")
else:
    python_exec = os.path.join(venv_path, "bin", "python")
    pip_exec = os.path.join(venv_path, "bin", "pip")

# 安裝依賴
print("📦 安裝 requirements...")
subprocess.run([pip_exec, "install", "-r", "requirements.txt"], check=True)

# --- 同時啟動三個程式 ---
scripts = ["app.py", "esp32api.py"]
processes = []

for script in scripts:
    print(f"🚀 啟動 {script} ...")
    p = subprocess.Popen([python_exec, script], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    processes.append(p)
    time.sleep(1)  # 每個程式稍微延遲啟動

# 可選：持續監控
try:
    while True:
        for p in processes:
            output = p.stdout.readline()
            if output:
                print(output.decode().strip())
except KeyboardInterrupt:
    print("🛑 停止所有程式...")
    for p in processes:
        p.terminate()
