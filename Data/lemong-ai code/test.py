import requests

url = "http://127.0.0.1:5000/esp32/audio"
api_key = "lemongai"
file_path = r"C:\Users\User\Downloads\天氣.wav"

with open(file_path, "rb") as f:
    files = {"file": f}
    headers = {"X-API-KEY": api_key}
    response = requests.post(url, headers=headers, files=files)

print("狀態碼:", response.status_code)
print("伺服器回應:", response.text)
