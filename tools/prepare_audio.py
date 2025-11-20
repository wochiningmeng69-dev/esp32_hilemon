#!/usr/bin/env python3
"""
音頻檔案準備工具
將任意音頻檔案轉換為訓練所需的格式
"""

import os
import librosa
import soundfile as sf
import numpy as np

# 目標參數
TARGET_SR = 16000  # 採樣率
TARGET_DURATION = 1.0  # 秒
TARGET_SAMPLES = int(TARGET_SR * TARGET_DURATION)

def convert_audio(input_path, output_path):
    """
    轉換音頻檔案為訓練格式
    """
    try:
        # 載入音頻（自動轉換採樣率和單聲道）
        audio, sr = librosa.load(input_path, sr=TARGET_SR, mono=True)
        
        # 調整長度到 1 秒
        if len(audio) < TARGET_SAMPLES:
            # 補零
            audio = np.pad(audio, (0, TARGET_SAMPLES - len(audio)))
        else:
            # 截斷
            audio = audio[:TARGET_SAMPLES]
        
        # 儲存為 WAV
        sf.write(output_path, audio, TARGET_SR, subtype='PCM_16')
        
        print(f"✅ {os.path.basename(input_path)} → {os.path.basename(output_path)}")
        return True
        
    except Exception as e:
        print(f"❌ 轉換失敗 {input_path}: {e}")
        return False

def batch_convert(input_dir, output_dir, category):
    """
    批次轉換目錄中的所有音頻檔案
    """
    # 創建輸出目錄
    category_dir = os.path.join(output_dir, category)
    os.makedirs(category_dir, exist_ok=True)
    
    # 支援的音頻格式
    audio_extensions = ['.wav', '.mp3', '.m4a', '.flac', '.ogg', '.aac']
    
    # 遍歷輸入目錄
    files = [f for f in os.listdir(input_dir) 
             if os.path.splitext(f)[1].lower() in audio_extensions]
    
    if not files:
        print(f"⚠️  在 {input_dir} 中沒有找到音頻檔案")
        return 0
    
    print(f"\n📂 處理 {category} 類別 ({len(files)} 個檔案)...")
    
    success_count = 0
    for i, filename in enumerate(files):
        input_path = os.path.join(input_dir, filename)
        output_filename = f"{category}_{i+1:03d}.wav"
        output_path = os.path.join(category_dir, output_filename)
        
        if convert_audio(input_path, output_path):
            success_count += 1
    
    print(f"✅ 完成 {success_count}/{len(files)} 個檔案\n")
    return success_count

def main():
    print("=" * 60)
    print("🎵 音頻檔案準備工具")
    print("=" * 60)
    print()
    print("📋 使用說明:")
    print("1. 創建以下目錄結構:")
    print("   raw_audio/")
    print("   ├── hi_esp/     (放你的 'Hi ESP' 錄音)")
    print("   ├── noise/      (放背景噪音)")
    print("   └── other/      (放其他語音)")
    print()
    print("2. 支援格式: WAV, MP3, M4A, FLAC, OGG, AAC")
    print("3. 程式會自動轉換為 16kHz, 16-bit, Mono, 1秒")
    print()
    
    # 檢查輸入目錄
    input_base = "raw_audio"
    output_base = "training_data"
    
    if not os.path.exists(input_base):
        print(f"❌ 找不到 '{input_base}' 目錄")
        print(f"請創建目錄並放入音頻檔案")
        return
    
    # 創建輸出目錄
    os.makedirs(output_base, exist_ok=True)
    
    # 處理三個類別
    categories = ["hi_esp", "noise", "other"]
    total_converted = 0
    
    for category in categories:
        input_dir = os.path.join(input_base, category)
        if os.path.exists(input_dir):
            count = batch_convert(input_dir, output_base, category)
            total_converted += count
        else:
            print(f"⚠️  跳過 {category} (目錄不存在)")
    
    print("=" * 60)
    print(f"🎉 轉換完成！總共 {total_converted} 個檔案")
    print("=" * 60)
    print()
    print("📁 輸出目錄: training_data/")
    print()
    print("🔄 下一步:")
    print("1. 將 training_data 目錄複製到 SD 卡")
    print("   或")
    print("2. 直接執行: python train_model.py")
    print()

if __name__ == "__main__":
    # 檢查依賴
    try:
        import librosa
        import soundfile
    except ImportError:
        print("❌ 缺少依賴套件")
        print("請執行: pip install librosa soundfile")
        exit(1)
    
    main()
