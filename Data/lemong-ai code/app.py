# app.py
# -*- coding: utf-8 -*-
"""
中文語音助理 (Whisper + ChatGPT + gTTS → WAV + 天氣查詢)
監控窗乾淨化，不顯示 FFmpeg 等冗長訊息，完整顯示 AI 回覆與錯誤
Author: LEMONG (改良版)
"""

import os, json, base64, tempfile, datetime, requests, subprocess
import opencc

CC_S2T = opencc.OpenCC('s2tw')  # 簡體 -> 繁體

# === Discord Notifier ===
try:
    from discord_notifier import push_discord
    DISCORD_AVAILABLE = True
except Exception as e:
    DISCORD_AVAILABLE = False
    print("[WARN] Discord Notifier 模組不可用:", e)

# 讀取 Config
CONFIG_FILE = "config.json"
if os.path.exists(CONFIG_FILE):
    with open(CONFIG_FILE, "r", encoding="utf-8") as f:
        config = json.load(f)
else:
    config = {}

OPENWEATHER_API_KEY = os.getenv("OPENWEATHER_API_KEY") or config.get("openweather_api_key")
LOCATION = config.get("LOCATION", {"lat": 22.63, "lon": 120.30, "city": "高雄"})

# === 強制指定 FFmpeg 路徑，加入 PATH ===
FFMPEG_BIN = r"C:\ffmpeg-8.0-full_build\bin"
if os.path.exists(FFMPEG_BIN):
    os.environ["PATH"] = FFMPEG_BIN + os.pathsep + os.environ["PATH"]
    print(f"[INFO] 已將 FFmpeg/bin 加入 PATH: {FFMPEG_BIN}")
else:
    print("[WARN] 找不到 FFmpeg/bin 路徑，Whisper 或 TTS 可能無法使用")

# 測試 FFmpeg 是否可用（靜音）
def test_ffmpeg():
    try:
        result = subprocess.run(
            ["ffmpeg", "-version"], capture_output=True, text=True
        )
        print("[INFO] FFmpeg 版本:", result.stdout.split("\n")[0])
    except Exception as e:
        print("[ERROR] FFmpeg 測試失敗:", e)

test_ffmpeg()

# === Whisper ===
try:
    import whisper
    import torch
    WHISPER_AVAILABLE = True
except Exception as e:
    WHISPER_AVAILABLE = False
    print("[WARN] Whisper 模組不可用:", e)

USE_LOCAL_WHISPER = WHISPER_AVAILABLE
_whisper_model = None

def init_whisper():
    global _whisper_model
    if _whisper_model is None and USE_LOCAL_WHISPER:
        try:
            _whisper_model = whisper.load_model(config.get("whisper_model", "base"))
            print("[INFO] Whisper 模型載入完成")
        except Exception as e:
            print("[ERROR] Whisper 模型載入失敗:", e)
    return _whisper_model

def whisper_stt_from_wav(wav_path):
    if not USE_LOCAL_WHISPER or not wav_path:
        return "[STT fallback] Whisper not enabled or no audio"
    model = init_whisper()
    try:
        result = model.transcribe(wav_path, language=None)
        text = result.get("text", "").strip()
        text_traditional = CC_S2T.convert(text)
        print(f"[STT] {text_traditional}")
        return text_traditional
    except Exception as e:
        error_msg = f"[STT error] {e}"
        print(error_msg)
        if DISCORD_AVAILABLE:
            push_discord(error_msg)
        return error_msg

# === ChatGPT (OpenAI) ===
try:
    from openai import OpenAI
    OPENAI_AVAILABLE = True
except Exception as e:
    OPENAI_AVAILABLE = False
    print("[WARN] OpenAI 模組不可用:", e)

OPENAI_API_KEY = os.getenv("OPENAI_API_KEY") or config.get("openai_api_key")
USE_CHATGPT = OPENAI_AVAILABLE and OPENAI_API_KEY is not None
if USE_CHATGPT:
    client = OpenAI(api_key=OPENAI_API_KEY)
    print("[INFO] OpenAI API 可用")

# === 天氣查詢 ===
def get_weather():
    if not OPENWEATHER_API_KEY:
        error_msg = "[Weather error] API Key 未設定"
        print(error_msg)
        if DISCORD_AVAILABLE:
            push_discord(error_msg)
        return error_msg
    try:
        lat = LOCATION.get("lat", 22.63)
        lon = LOCATION.get("lon", 120.30)
        city_name = LOCATION.get("city", "高雄")
        url = (
            f"http://api.openweathermap.org/data/2.5/forecast?"
            f"lat={lat}&lon={lon}&appid={OPENWEATHER_API_KEY}&units=metric&lang=zh_tw"
        )
        r = requests.get(url)
        data = r.json()
        cod = data.get("cod")
        if str(cod) != "200":
            msg = f"[Weather error] API 回傳代碼 {cod}: {data.get('message','unknown')}"
            print(msg)
            return msg
        forecasts = data.get("list", [])
        if not forecasts:
            msg = "[Weather error] 無法取得天氣預報資料"
            print(msg)
            return msg
        next_hours = forecasts[:3]
        avg_temp = sum(f["main"]["temp"] for f in next_hours)/len(next_hours)
        avg_feels = sum(f["main"]["feels_like"] for f in next_hours)/len(next_hours)
        avg_humidity = sum(f["main"]["humidity"] for f in next_hours)/len(next_hours)
        avg_rain_prob = sum(f.get("pop",0) for f in next_hours)/len(next_hours)*100
        avg_rain = sum(f.get("rain", {}).get("3h",0) for f in next_hours)/len(next_hours)
        avg_wind = sum(f["wind"]["speed"] for f in next_hours)/len(next_hours)
        weather_desc = next_hours[0]["weather"][0]["description"]
        now = datetime.datetime.now()
        date_str = now.strftime("%Y-%m-%d")
        weekday_str = ["星期一","星期二","星期三","星期四","星期五","星期六","星期日"][now.weekday()]
        reply = (
            f"今天是 {date_str} {weekday_str}\n"
            f"地點：{city_name}\n"
            f"天氣狀況：{weather_desc}\n"
            f"平均氣溫：{avg_temp:.1f}°C（體感 {avg_feels:.1f}°C）\n"
            f"平均濕度：{avg_humidity:.0f}%\n"
            f"預估降雨機率：約 {avg_rain_prob:.0f}%\n"
            f"預測降雨量：約 {avg_rain:.1f} mm（未來9小時）\n"
            f"平均風速：{avg_wind:.1f} m/s"
        )
        print(f"[Weather] {reply}")
        return reply
    except Exception as e:
        error_msg = f"[Weather error] {e}"
        print(error_msg)
        if DISCORD_AVAILABLE:
            push_discord(error_msg)
        return error_msg

# === ChatGPT 回覆 ===
def call_chatgpt(user_question):
    if not USE_CHATGPT:
        reply = f"[AI fallback] 我聽到: {user_question}"
        print(f"[AI] {reply}")
        return reply
    try:
        keywords = ["天氣","氣溫","下雨","降雨","溫度","濕度","風速"]
        if any(k in user_question for k in keywords):
            return get_weather()
        prompt = f"使用者的語音內容是：「{user_question}」。請用中文回答對應的意思。"
        response = client.chat.completions.create(
            model="gpt-4o-mini",
            messages=[{"role":"user","content":prompt}],
            max_tokens=int(config.get("max_tokens",100)),
            temperature=0.7
        )
        reply = response.choices[0].message.content.strip()
        print(f"[AI] {reply}")
        return reply
    except Exception as e:
        error_msg = f"[AI error] {e}\n使用者問: {user_question}"
        print(error_msg)
        if DISCORD_AVAILABLE:
            push_discord(error_msg)
        return error_msg

# === gTTS → WAV Base64 ===
try:
    from gtts import gTTS
    GTTS_AVAILABLE = True
except Exception as e:
    GTTS_AVAILABLE = False
    print("[WARN] gTTS 模組不可用:", e)

from langdetect import detect

def text_to_mp3_base64(text, speed=2, bitrate="64k"):
    """
    將文字轉 MP3 Base64，支援加速和低比特率，適合 ESP32 播放
    自動偵測語言：中→zh，英→en
    """
    if not GTTS_AVAILABLE:
        return None
    try:
        # 自動偵測語言
        lang = "zh"
        try:
            detected = detect(text)
            if detected in ["en", "fr", "de", "ja", "ko"]:
                lang = detected
        except:
            pass

        # 暫存 MP3 原始檔
        with tempfile.NamedTemporaryFile(suffix=".mp3", delete=False) as tf:
            mp3_path = tf.name
        gTTS(text=text, lang=lang).save(mp3_path)

        # 暫存 MP3 處理後檔
        with tempfile.NamedTemporaryFile(suffix=".mp3", delete=False) as tf:
            mp3_out_path = tf.name

        # FFmpeg 轉檔加速 + 降比特率
        subprocess.run([
            os.path.join(FFMPEG_BIN, "ffmpeg.exe"),
            "-y",
            "-i", mp3_path,
            "-filter:a", f"atempo={speed}" if speed <= 2 else f"atempo=2.0,atempo={speed/2}",
            "-b:a", bitrate,
            mp3_out_path
        ], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, check=True)

        # 轉 Base64
        with open(mp3_out_path, "rb") as f:
            b64 = base64.b64encode(f.read()).decode("utf-8")

        return b64

    except Exception as e:
        error_msg = f"[TTS error] {e}"
        print(error_msg)
        if DISCORD_AVAILABLE:
            push_discord(error_msg)
        return None

    finally:
        for p in [mp3_path, mp3_out_path]:
            try:
                os.remove(p)
            except:
                pass

# === Gradio 處理 ===
def gradio_process_file(wav_path):
    if not wav_path:
        print("[ERROR] 沒有上傳音訊或檔案讀取失敗")
        return None,"","❌ 沒有上傳音訊檔案或檔案讀取失敗"
    stt_text = whisper_stt_from_wav(wav_path)
    ai_reply = call_chatgpt(stt_text)
    out_b64 = text_to_mp3_base64(ai_reply)
    tmp_out = None
    if out_b64:
        with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as tf:
            tf.write(base64.b64decode(out_b64))
            tmp_out = tf.name
    print("✅ 全流程完成")
    if DISCORD_AVAILABLE:
        push_discord("✅ 語音助理全流程成功完成一次執行。")
    return tmp_out, stt_text, ai_reply

# === 主程式 ===
def main():
    import gradio as gr
    with gr.Blocks() as demo:
        gr.Markdown(
            "# 中文語音助理 (Whisper + ChatGPT + gTTS + 天氣查詢)\n⚠️ 請先上傳 WAV 音訊，再按 Run"
        )
        audio_in = gr.Audio(label="Upload WAV", type="filepath")
        btn = gr.Button("Run")
        text_out = gr.Textbox(label="STT Text")
        ai_out = gr.Textbox(label="AI Reply")
        audio_out = gr.Audio(label="TTS Output")
        btn.click(fn=gradio_process_file, inputs=[audio_in], outputs=[audio_out, text_out, ai_out])
    demo.launch(server_name="0.0.0.0", server_port=7860, share=True)

if __name__ == "__main__":
    if USE_LOCAL_WHISPER:
        init_whisper()
    main()
