# discord_notifier.py
import os
import requests

DISCORD_WEBHOOK_URL = os.getenv("DISCORD_WEBHOOK_URL") or "https://discord.com/api/webhooks/1426355089144287264/AQv4M3lP7OfUAqpKEHuiw5Z4Mp9VLEknO-DSTL882KBNbOCCEkleNrqE8nmBYjKFkDCX"

def push_discord(message: str):
    """將訊息推送到 Discord 頻道"""
    if not DISCORD_WEBHOOK_URL:
        print("⚠️ Discord Webhook URL 未設定")
        return
    try:
        data = {"content": message}
        r = requests.post(DISCORD_WEBHOOK_URL, json=data, timeout=5)
        if r.status_code == 204:
            print("✅ 成功推送訊息到 Discord")
        else:
            print(f"❌ 推送失敗: {r.status_code} {r.text}")
    except Exception as e:
        print(f"❌ 發送例外: {e}")
