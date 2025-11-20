#!/usr/bin/env python3
"""
生成測試音頻檔案（用於快速測試訓練流程）
"""

import os
import numpy as np
import soundfile as sf

SAMPLE_RATE = 16000
DURATION = 1.0
SAMPLES = int(SAMPLE_RATE * DURATION)

def generate_sine_wave(frequency, duration=1.0, amplitude=0.3):
    """生成正弦波"""
    t = np.linspace(0, duration, int(SAMPLE_RATE * duration))
    wave = amplitude * np.sin(2 * np.pi * frequency * t)
    return wave.astype(np.float32)

def generate_noise(amplitude=0.1):
    """生成白噪音"""
    noise = amplitude * np.random.randn(SAMPLES)
    return noise.astype(np.float32)

def generate_chirp():
    """生成掃頻信號"""
    t = np.linspace(0, DURATION, SAMPLES)
    f0, f1 = 200, 2000
    chirp = 0.3 * np.sin(2 * np.pi * (f0 + (f1 - f0) * t / DURATION) * t)
    return chirp.astype(np.float32)

def main():
    print("🎵 生成測試音頻檔案...")
    print()
    
    # 創建目錄
    os.makedirs("training_data/hi_esp", exist_ok=True)
    os.makedirs("training_data/noise", exist_ok=True)
    os.makedirs("training_data/other", exist_ok=True)
    
    # 生成 Hi ESP 樣本（使用不同頻率的正弦波模擬）
    print("📂 生成 hi_esp 樣本...")
    for i in range(50):
        freq = 440 + i * 10  # 不同頻率
        audio = generate_sine_wave(freq)
        filename = f"training_data/hi_esp/hi_esp_{i+1:03d}.wav"
        sf.write(filename, audio, SAMPLE_RATE, subtype='PCM_16')
    print(f"✅ 生成 50 個 hi_esp 樣本")
    
    # 生成噪音樣本
    print("📂 生成 noise 樣本...")
    for i in range(30):
        audio = generate_noise(amplitude=0.05 + i * 0.002)
        filename = f"training_data/noise/noise_{i+1:03d}.wav"
        sf.write(filename, audio, SAMPLE_RATE, subtype='PCM_16')
    print(f"✅ 生成 30 個 noise 樣本")
    
    # 生成其他語音樣本（使用掃頻信號模擬）
    print("📂 生成 other 樣本...")
    for i in range(30):
        audio = generate_chirp() * (0.5 + i * 0.01)
        filename = f"training_data/other/other_{i+1:03d}.wav"
        sf.write(filename, audio, SAMPLE_RATE, subtype='PCM_16')
    print(f"✅ 生成 30 個 other 樣本")
    
    print()
    print("=" * 60)
    print("🎉 測試音頻生成完成！")
    print("=" * 60)
    print()
    print("⚠️  注意：這些是測試用的合成音頻")
    print("   實際使用時請用真實的語音錄音")
    print()
    print("🔄 下一步:")
    print("   python train_model.py")
    print()

if __name__ == "__main__":
    try:
        import soundfile
    except ImportError:
        print("❌ 缺少依賴套件")
        print("請執行: pip install soundfile")
        exit(1)
    
    main()
