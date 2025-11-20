# esp32_api.py
# -*- coding: utf-8 -*-
"""
改成：把結果放在公網固定路徑，ESP32 主動抓；新資料原子置換，目錄內只保留 1 音檔 + 1 文字檔
同時在 TTS 產生 voice.wav 後，自動轉出 voice.mp3 一併上傳
"""

import os
import json
import tempfile
import base64
import hashlib
import subprocess
import io
from datetime import datetime, timezone
from flask import Flask, request, jsonify, send_file, Response, make_response
from flask_cors import CORS
from pyngrok import ngrok

# === 你原本的 AI 模組 ===
# 若要消除 Whisper 在 CPU 上的 FP16 提示，可在 whisper_stt_from_wav() 裡呼叫 model.transcribe(..., fp16=False)
from app import whisper_stt_from_wav, call_chatgpt, text_to_mp3_base64

# === Discord Notifier (可選) ===
try:
    from discord_notifier import push_discord
    DISCORD_AVAILABLE = True
except Exception as e:
    DISCORD_AVAILABLE = False
    print("[WARN] Discord Notifier 模組不可用:", e)

# === Config ===
CONFIG_FILE = "config.json"
config = {}
if os.path.exists(CONFIG_FILE):
    with open(CONFIG_FILE, "r", encoding="utf-8") as f:
        config = json.load(f)

NGROK_AUTHTOKEN = os.getenv("NGROK_AUTHTOKEN") or config.get("ngrok_authtoken")
ESP32_API_KEY   = os.getenv("ESP32_API_KEY")   or config.get("esp32_api_key", "changeme")
FLASK_PORT      = int(os.getenv("FLASK_PORT")  or config.get("flask_port", 5000))

# === 公開目錄與固定檔名 ===
PUBLIC_DIR     = config.get("public_dir", "public")
AUDIO_WAV_FILE = os.path.join(PUBLIC_DIR, "voice.wav")
AUDIO_MP3_FILE = os.path.join(PUBLIC_DIR, "voice.mp3")
TEXT_FILE      = os.path.join(PUBLIC_DIR, "message.txt")
META_FILE      = os.path.join(PUBLIC_DIR, "meta.json")

# 確保目錄存在
os.makedirs(PUBLIC_DIR, exist_ok=True)

app = Flask(__name__)
app.config['JSON_AS_ASCII'] = False  # 確保中文不被轉義為 Unicode
CORS(app)

def check_api_key():
    key = request.headers.get("X-API-KEY") or request.args.get("api_key")
    return key == ESP32_API_KEY

# === 原子寫入工具 ===
def atomic_write_bytes(path: str, data: bytes):
    tmp_path = path + ".tmp"
    with open(tmp_path, "wb") as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    os.replace(tmp_path, path)

def atomic_write_text(path: str, text: str, encoding="utf-8"):
    atomic_write_bytes(path, text.encode(encoding))

# === 檔案資訊 ===
def compute_sha256_of_file(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(65536), b""):
            h.update(chunk)
    return h.hexdigest()

def file_size(path: str) -> int:
    return os.path.getsize(path) if os.path.exists(path) else 0

# === WAV → MP3 轉檔（優先 pydub，其次 ffmpeg CLI） ===
def wav_bytes_to_mp3_bytes(wav_bytes: bytes, bitrate="128k") -> bytes:
    # 方案 A: pydub + ffmpeg/avlib
    try:
        from pydub import AudioSegment  # type: ignore
        seg = AudioSegment.from_wav(io.BytesIO(wav_bytes))
        out_buf = io.BytesIO()
        seg.export(out_buf, format="mp3", bitrate=bitrate)
        return out_buf.getvalue()
    except Exception:
        pass
    # 方案 B: 直接用 ffmpeg CLI
    try:
        with tempfile.NamedTemporaryFile(suffix=".wav", delete=False) as tmp_in:
            tmp_in.write(wav_bytes)
            in_path = tmp_in.name
        with tempfile.NamedTemporaryFile(suffix=".mp3", delete=False) as tmp_out:
            out_path = tmp_out.name
        cmd = ["ffmpeg", "-y", "-loglevel", "error", "-i", in_path, "-b:a", bitrate, out_path]
        subprocess.check_call(cmd)
        with open(out_path, "rb") as f:
            mp3_bytes = f.read()
        try:
            os.remove(in_path)
            os.remove(out_path)
        except Exception:
            pass
        return mp3_bytes
    except Exception as e:
        # 轉檔失敗就回空 bytes（上游判斷是否寫入）
        try:
            os.remove(in_path)
        except Exception:
            pass
        try:
            os.remove(out_path)
        except Exception:
            pass
        print("⚠️ WAV→MP3 轉檔失敗：", e)
        return b""

# === base64→wav 工具 ===
def save_base64_to_wav(b64str, suffix=".wav"):
    if not b64str:
        return None
    if b64str.startswith("data:"):
        b64str = b64str.split(",", 1)[1]
    try:
        tmp = tempfile.NamedTemporaryFile(suffix=suffix, delete=False)
        tmp_path = tmp.name
        tmp.close()
        with open(tmp_path, "wb") as f:
            f.write(base64.b64decode(b64str))
        return tmp_path
    except Exception as e:
        print("⚠️ save_base64_to_wav 失敗:", e)
        return None

# === meta.json ===
def write_meta():
    now_utc = datetime.now(timezone.utc).isoformat().replace("+00:00", "Z")
    meta = {
        "updated_at":      now_utc,
        "text_exists":     os.path.exists(TEXT_FILE),
        "audio_wav_exists": os.path.exists(AUDIO_WAV_FILE),
        "audio_mp3_exists": os.path.exists(AUDIO_MP3_FILE),
        "text_bytes":       file_size(TEXT_FILE),
        "audio_wav_bytes":  file_size(AUDIO_WAV_FILE),
        "audio_mp3_bytes":  file_size(AUDIO_MP3_FILE),
        "text_sha256":      compute_sha256_of_file(TEXT_FILE) if os.path.exists(TEXT_FILE) else "",
        "audio_wav_sha256": compute_sha256_of_file(AUDIO_WAV_FILE) if os.path.exists(AUDIO_WAV_FILE) else "",
        "audio_mp3_sha256": compute_sha256_of_file(AUDIO_MP3_FILE) if os.path.exists(AUDIO_MP3_FILE) else "",
    }
    # 版本：任何一個檔變更都會改變 version
    meta["version"] = f'{meta["updated_at"]}:{meta["audio_wav_sha256"][:8]}:{meta["audio_mp3_sha256"][:8]}:{meta["text_sha256"][:8]}'
    atomic_write_text(META_FILE, json.dumps(meta, ensure_ascii=False))

# =========================
# 1) ESP32 上傳音訊 → Whisper + ChatGPT + TTS
# =========================
@app.route("/esp32/audio", methods=["POST"])
def receive_audio():
    result = {"stt_text": "", "ai_reply": "", "tts_saved": False, "errors": []}
    tmp_wav = None
    tts_wav_path = None

    try:
        if not check_api_key():
            result["errors"].append("API Key 錯誤或缺失，請確認 Header 'X-API-KEY'")
            return jsonify(result), 401

        content_type = request.content_type or ""
        # 收音檔（三種接收方式）
        if "file" in request.files:
            f = request.files["file"]
            ext = os.path.splitext(f.filename)[1] or ".wav"
            tmp_wav = tempfile.NamedTemporaryFile(suffix=ext, delete=False).name
            f.save(tmp_wav)
        elif request.is_json:
            data = request.get_json(silent=True)
            if not data or "audio" not in data:
                raise ValueError("JSON 缺少 'audio' 欄位")
            tmp_wav = tempfile.NamedTemporaryFile(suffix=".wav", delete=False).name
            audio_data = data["audio"]
            if audio_data.startswith("data:"):
                audio_data = audio_data.split(",", 1)[1]
            with open(tmp_wav, "wb") as f:
                f.write(base64.b64decode(audio_data))
        elif request.data:
            ext = ".wav"
            if "mpeg" in content_type:
                ext = ".mp3"
            elif "ogg" in content_type:
                ext = ".ogg"
            elif "wav" in content_type:
                ext = ".wav"
            tmp_wav = tempfile.NamedTemporaryFile(suffix=ext, delete=False).name
            with open(tmp_wav, "wb") as f:
                f.write(request.data)
        else:
            raise ValueError("未偵測到任何音訊資料")

        # STT → ChatGPT → TTS
        try:
            result["stt_text"] = whisper_stt_from_wav(tmp_wav)
        except Exception as e:
            result["errors"].append(f"STT 錯誤: {e}")
        try:
            result["ai_reply"] = call_chatgpt(result["stt_text"])
        except Exception as e:
            result["errors"].append(f"AI 錯誤: {e}")
        try:
            tts_b64 = text_to_mp3_base64(result["ai_reply"])  # 這裡先得到 WAV(Base64)
            tts_wav_path = save_base64_to_wav(tts_b64, suffix=".wav")
        except Exception as e:
            result["errors"].append(f"TTS 錯誤: {e}")

        # === 寫入 WAV + 轉 MP3 後寫入 ===
        if tts_wav_path and os.path.exists(tts_wav_path):
            with open(tts_wav_path, "rb") as rf:
                wav_bytes = rf.read()
            # 寫 WAV
            atomic_write_bytes(AUDIO_WAV_FILE, wav_bytes)
            result["tts_saved"] = True

            # 轉 MP3 並寫入
            mp3_bytes = wav_bytes_to_mp3_bytes(wav_bytes, bitrate="128k")
            if mp3_bytes:
                atomic_write_bytes(AUDIO_MP3_FILE, mp3_bytes)
            else:
                # 若轉檔失敗，不阻斷流程；只是不更新 MP3
                print("⚠️ 未能產生 MP3，請確認已安裝 pydub + ffmpeg 或系統有 ffmpeg")

        # 寫入文字
        atomic_write_text(TEXT_FILE, result["ai_reply"] or "")

        # 最後才更新 meta（避免半檔）
        write_meta()

     # === ✅ 顯示成功訊息 ===
        if not result["errors"]:
            wav_size = file_size(AUDIO_WAV_FILE)
            txt_size = file_size(TEXT_FILE)
            mp3_size = file_size(AUDIO_MP3_FILE)
            print("✅ 已成功將音檔和文字檔 post 到 /public 目錄")
            print(f"   音檔: {AUDIO_WAV_FILE} ({wav_size} bytes)")
            if os.path.exists(AUDIO_MP3_FILE):
                print(f"   MP3: {AUDIO_MP3_FILE} ({mp3_size} bytes)")
            print(f"   文字檔: {TEXT_FILE} ({txt_size} bytes)")


    except Exception as e:
        err_msg = f"❌ 處理錯誤: {e}"
        result["errors"].append(err_msg)
        if DISCORD_AVAILABLE:
            try: push_discord(err_msg)
            except Exception: pass
        return jsonify(result), 500
    finally:
        for p in [tmp_wav, tts_wav_path]:
            if p and os.path.exists(p):
                try: os.remove(p)
                except Exception: pass

    code = 206 if result["errors"] else 200
    # === Discord 通知維持 ===    
    if DISCORD_AVAILABLE:
        try:
            msg = "⚠️ 部分失敗" if result["errors"] else "✅ 已寫入 public/* (wav/mp3/txt)"
            preview = (result['ai_reply'] or "")[:40]
            push_discord(f"{msg} STT='{result['stt_text']}' → {preview}")
        except Exception:
            pass
    
    # 返回 JSON 時確保中文不被轉義
    response = jsonify(result)
    response.headers['Content-Type'] = 'application/json; charset=utf-8'
    return response, code

# =========================
# 2) 公開下載端點（ESP32 用 GET 抓取）
# =========================
def _no_cache(resp):
    resp.headers["Cache-Control"] = "no-store, no-cache, must-revalidate, max-age=0"
    resp.headers["Pragma"] = "no-cache"
    resp.headers["Expires"] = "0"
    return resp

@app.route("/public/voice.wav", methods=["GET"])
def public_voice_wav():
    if not os.path.exists(AUDIO_WAV_FILE):
        return "Not Found", 404
    resp = make_response(send_file(AUDIO_WAV_FILE, mimetype="audio/wav",
                                   as_attachment=False, download_name="voice.wav"))
    return _no_cache(resp)

@app.route("/public/voice.mp3", methods=["GET"])
def public_voice_mp3():
    if not os.path.exists(AUDIO_MP3_FILE):
        return "Not Found", 404
    resp = make_response(send_file(AUDIO_MP3_FILE, mimetype="audio/mpeg",
                                   as_attachment=False, download_name="voice.mp3"))
    return _no_cache(resp)

@app.route("/public/message.txt", methods=["GET"])
def public_message():
    if not os.path.exists(TEXT_FILE):
        return "Not Found", 404
    with open(TEXT_FILE, "r", encoding="utf-8") as f:
        text = f.read()
    resp = make_response(Response(text, mimetype="text/plain; charset=utf-8"))
    return _no_cache(resp)

@app.route("/public/meta.json", methods=["GET"])
def public_meta():
    if not os.path.exists(META_FILE):
        write_meta()
    resp = make_response(send_file(META_FILE, mimetype="application/json; charset=utf-8"))
    return _no_cache(resp)

# =========================
# 3) 管理端：直接替換唯一檔（支援 MP3）
# =========================
@app.route("/public/replace", methods=["POST"])
def public_replace():
    if not check_api_key():
        return jsonify({"error": "unauthorized"}), 401

    text_value = None
    audio_wav_bytes = None
    audio_mp3_bytes = None

    if request.is_json:
        data = request.get_json(silent=True) or {}
        text_value = data.get("text")
        audio_b64_wav = data.get("audio_base64") or data.get("audio_base64_wav")
        audio_b64_mp3 = data.get("audio_base64_mp3")
        if audio_b64_wav:
            if audio_b64_wav.startswith("data:"):
                audio_b64_wav = audio_b64_wav.split(",", 1)[1]
            audio_wav_bytes = base64.b64decode(audio_b64_wav)
        if audio_b64_mp3:
            if audio_b64_mp3.startswith("data:"):
                audio_b64_mp3 = audio_b64_mp3.split(",", 1)[1]
            audio_mp3_bytes = base64.b64decode(audio_b64_mp3)
    else:
        # multipart/form-data
        text_value = request.form.get("text")
        if "file" in request.files:  # 沿用舊欄位：視為 WAV
            audio_wav_bytes = request.files["file"].read()
        if "file_wav" in request.files:
            audio_wav_bytes = request.files["file_wav"].read()
        if "file_mp3" in request.files:
            audio_mp3_bytes = request.files["file_mp3"].read()

    if text_value is not None:
        atomic_write_text(TEXT_FILE, text_value)
    if audio_wav_bytes is not None:
        atomic_write_bytes(AUDIO_WAV_FILE, audio_wav_bytes)
    if audio_mp3_bytes is not None:
        atomic_write_bytes(AUDIO_MP3_FILE, audio_mp3_bytes)

    write_meta()
    return jsonify({"status": "ok"})

# =========================
# 4) ngrok 啟動（維持）
# =========================
def start_ngrok():
    if NGROK_AUTHTOKEN:
        os.environ["NGROK_AUTHTOKEN"] = NGROK_AUTHTOKEN
    tunnel = ngrok.connect(FLASK_PORT)
    print(f"✅ ngrok 公網 URL: {tunnel.public_url}")
    print("⚠️ ESP32 請使用此網址呼叫 /esp32/audio 或 GET /public/*")

# =========================
# 5) 主程式（維持）
# =========================
if __name__ == "__main__":
    print(f"🚀 Flask Server 正在啟動中... Port={FLASK_PORT}")

    if NGROK_AUTHTOKEN:
        os.environ["NGROK_AUTHTOKEN"] = NGROK_AUTHTOKEN
    try:
        tunnel = ngrok.connect(FLASK_PORT)
        public_url = tunnel.public_url
        print(f"✅ ngrok 公網 URL: {public_url}")
        print("➡️  ESP32 下載：")
        print(f"   {public_url}/public/meta.json")
        print(f"   {public_url}/public/voice.wav")
        print(f"   {public_url}/public/voice.mp3")
        print(f"   {public_url}/public/message.txt")
        print("➡️  上傳音訊（你端）：POST", f"{public_url}/esp32/audio")
    except Exception as e:
        print("⚠️ ngrok 啟動失敗或無安裝:", e)

    app.run(host="0.0.0.0", port=FLASK_PORT)
