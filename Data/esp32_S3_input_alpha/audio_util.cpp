#include "audio_util.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include "mbedtls/base64.h"
#include <esp_heap_caps.h>

// ---------------- Wi-Fi（強韌版：掃描 + 重試） ----------------
bool connectWiFi(const char* ssid, const char* password) {
  WiFi.persistent(false);
  WiFi.setSleep(false);
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true, true);
  delay(100);

  Serial.println("🔎 Scanning Wi-Fi...");
  int n = WiFi.scanNetworks(false, true);
  bool found=false; int32_t rssi=0; int ch=0; String enc="?";
  for (int i=0;i<n;++i) {
    if (WiFi.SSID(i) == ssid) {
      found=true; rssi=WiFi.RSSI(i); ch=WiFi.channel(i);
      enc = (WiFi.encryptionType(i)==WIFI_AUTH_OPEN) ? "open" : "secured";
      break;
    }
  }
  if (!found) { Serial.println("❌ SSID not found（可能是 5GHz/熱點休眠/距離過遠）"); return false; }
  Serial.printf("📶 Found '%s'  RSSI=%d dBm  CH=%d  (%s)\n", ssid, (int)rssi, ch, enc.c_str());

  WiFi.setHostname("esp32s3-mic");
  WiFi.setAutoReconnect(true);

  const int ROUNDS=3;
  for (int round=1; round<=ROUNDS; ++round) {
    Serial.printf("🔗 Wi-Fi connect (try %d/%d)...\n", round, ROUNDS);
    WiFi.begin(ssid, password);

    unsigned long t0=millis();
    while (WiFi.status()!=WL_CONNECTED && millis()-t0<8000) { delay(300); Serial.print('.'); }
    Serial.println();

    if (WiFi.status()==WL_CONNECTED) {
      Serial.print("✅ Wi-Fi OK, IP: "); Serial.println(WiFi.localIP());
      return true;
    }
    wl_status_t st=WiFi.status();
    Serial.printf("⚠️  connect failed, status=%d  (6=WRONG_PASSWORD,1=NO_SSID_AVAIL,4=CONNECT_FAILED)\n", st);
    WiFi.disconnect(true, true);
    delay(500);
  }
  Serial.println("❌ Wi-Fi 連線失敗（多次重試）。");
  return false;
}

// ---------------- I2S (mic) ----------------
void i2s_init_mic() {
  i2s_config_t i2s_config = {
    .mode                 = (i2s_mode_t)(I2S_MODE_MASTER | I2S_MODE_RX),
    .sample_rate          = SAMPLE_RATE,
    .bits_per_sample      = I2S_BITS_PER_SAMPLE_16BIT,
    .channel_format       = I2S_CHANNEL_FMT_ONLY_LEFT,
    .communication_format = (i2s_comm_format_t)(I2S_COMM_FORMAT_I2S | I2S_COMM_FORMAT_I2S_MSB),
    .intr_alloc_flags     = ESP_INTR_FLAG_LEVEL1,
    .dma_buf_count        = 8,
    .dma_buf_len          = 256,
    .use_apll             = false,
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(4, 4, 0)
    .tx_desc_auto_clear   = false,
    .fixed_mclk           = 0,
#endif
  };
  i2s_pin_config_t pin_config = {
    .bck_io_num   = I2S_PIN_BCLK,
    .ws_io_num    = I2S_PIN_WS,
    .data_out_num = I2S_PIN_NO_CHANGE,
    .data_in_num  = I2S_PIN_DATA
  };
  i2s_driver_install(I2S_NUM_0, &i2s_config, 0, NULL);
  i2s_set_pin(I2S_NUM_0, &pin_config);
  i2s_set_clk(I2S_NUM_0, SAMPLE_RATE, I2S_BITS_PER_SAMPLE_16BIT, I2S_CHANNEL_MONO);
  i2s_zero_dma_buffer(I2S_NUM_0);
}

// ---------------- WAV header ----------------
void write_wav_header(uint8_t* p, size_t pcmBytes, int sampleRate, int bitsPerSample, int channels) {
  uint32_t chunkSize   = 36 + pcmBytes;
  uint32_t byteRate    = sampleRate * channels * (bitsPerSample/8);
  uint16_t blockAlign  = channels * (bitsPerSample/8);

  p[0]='R'; p[1]='I'; p[2]='F'; p[3]='F';
  *(uint32_t*)&p[4]  = chunkSize;
  p[8]='W'; p[9]='A'; p[10]='V'; p[11]='E';
  p[12]='f'; p[13]='m'; p[14]='t'; p[15]=' ';
  *(uint32_t*)&p[16] = 16;
  *(uint16_t*)&p[20] = 1;
  *(uint16_t*)&p[22] = (uint16_t)channels;
  *(uint32_t*)&p[24] = (uint32_t)sampleRate;
  *(uint32_t*)&p[28] = byteRate;
  *(uint16_t*)&p[32] = blockAlign;
  *(uint16_t*)&p[34] = (uint16_t)bitsPerSample;
  p[36]='d'; p[37]='a'; p[38]='t'; p[39]='a';
  *(uint32_t*)&p[40] = (uint32_t)pcmBytes;
}

// ---------------- 分塊錄音池（優先 PSRAM） ----------------
struct Chunk { uint8_t* data; size_t used; Chunk* next; };
static Chunk* g_head=nullptr; static Chunk* g_tail=nullptr;
static size_t g_chunks=0; static size_t g_total=0;

static Chunk* new_chunk() {
  if (g_chunks >= MAX_CHUNKS) return nullptr;

  Chunk* c=(Chunk*)malloc(sizeof(Chunk));
  if(!c) return nullptr;

  // 先嘗試 PSRAM，再退回內部 RAM
  c->data = (uint8_t*)heap_caps_malloc(CHUNK_BYTES, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!c->data) {
    c->data = (uint8_t*)heap_caps_malloc(CHUNK_BYTES, MALLOC_CAP_8BIT);
  }
  if (!c->data) { free(c); return nullptr; }

  c->used=0; c->next=nullptr;
  if(!g_head) g_head=c; else g_tail->next=c;
  g_tail=c; g_chunks++;
  return c;
}

bool   chunk_pool_begin(){
  // 先清空殘留
  chunk_pool_end(true);
  bool ok = (new_chunk()!=nullptr);
  if (ok) {
    Serial.printf("Heap free: %u, PSRAM free: %u, largest 8bit: %u\n",
                  (unsigned)ESP.getFreeHeap(),
                  (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                  (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_8BIT));
  }
  return ok;
}

size_t chunk_pool_append(const uint8_t* data, size_t len){
  size_t off=0;
  while(off<len){
    if(!g_tail){ if(!new_chunk()) break; }
    size_t room = CHUNK_BYTES - g_tail->used;
    if(room==0){ if(!new_chunk()) break; room = CHUNK_BYTES; }
    size_t n = (len-off<room)?(len-off):room;
    memcpy(g_tail->data + g_tail->used, data + off, n);
    g_tail->used += n; off += n; g_total += n;
    if(g_total >= MAX_PCM_BYTES) break;
  }
  return off;
}

void   chunk_pool_end(bool free_all){
  if(!free_all) return;
  Chunk* p=g_head;
  while(p){ Chunk* n=p->next; if(p->data) free(p->data); free(p); p=n; }
  g_head=g_tail=nullptr; g_total=0; g_chunks=0;
}

// ---------------- URL & base64 串流 ----------------
static bool parse_url(const char* url, bool& https, String& host, uint16_t& port, String& path){
  if(!url) return false;
  String u(url); https=u.startsWith("https://"); bool http=u.startsWith("http://");
  if(!https && !http) return false;
  int scheme_len = https?8:7;
  int slash = u.indexOf('/', scheme_len);
  String hostport = (slash<0)? u.substring(scheme_len) : u.substring(scheme_len, slash);
  path = (slash<0)? "/" : u.substring(slash);
  int colon = hostport.indexOf(':');
  if(colon>=0){ host=hostport.substring(0,colon); port=(uint16_t)hostport.substring(colon+1).toInt(); }
  else { host=hostport; port = https?443:80; }
  return host.length()>0;
}

// 跨 chunk base64 串流（維持 3bytes 對齊；邊送邊 free）
static bool write_base64_stream_from_buffers(WiFiClient& client,
                                             const uint8_t* header, size_t header_len,
                                             Chunk* head){
  const size_t OUT_MAX = 4 * ((CHUNK_BYTES + 2) / 3) + 8;
  unsigned char outbuf[OUT_MAX];
  uint8_t carry[2]; size_t carry_len=0;

  auto feed_block = [&](const uint8_t* buf, size_t len)->bool{
    size_t off=0;
    while(off<len){
      size_t n = len - off;
      if(n > CHUNK_BYTES) n = CHUNK_BYTES;
      if(off + n < len) n = (n/3)*3;

      uint8_t tmp[CHUNK_BYTES+2]; size_t tlen=0;
      if(carry_len){ memcpy(tmp, carry, carry_len); tlen+=carry_len; }
      memcpy(tmp + tlen, buf + off, n); tlen += n;

      size_t main_n = (tlen/3)*3;
      if(main_n){
        size_t out_len=0;
        if(mbedtls_base64_encode(outbuf, sizeof(outbuf), &out_len, tmp, main_n)!=0) return false;
        if(client.write(outbuf, out_len)!=(int)out_len) return false;
      }
      carry_len = tlen - main_n;
      if(carry_len) memcpy(carry, tmp + main_n, carry_len);

      off += n;
    }
    return true;
  };

  if(header && header_len){ if(!feed_block(header, header_len)) return false; }
  for(Chunk* c=head; c; c=c->next){
    if(c->used==0) continue;
    if(!feed_block(c->data, c->used)) return false;
    free(c->data); c->data=nullptr; // 送完即釋放以降低峰值 RAM
  }
  if(carry_len){
    size_t out_len=0;
    if(mbedtls_base64_encode(outbuf, sizeof(outbuf), &out_len, carry, carry_len)!=0) return false;
    if(client.write(outbuf, out_len)!=(int)out_len) return false;
  }
  return true;
}

// 串流上傳（header + 分塊），邊送邊釋放
bool upload_audio_json_stream_chunks(const char* url,
                                     const char* apiKey,
                                     const uint8_t* header, size_t header_len,
                                     size_t total_pcm_bytes){
  if(!url || !apiKey) return false;

  bool isHttps=false; String host, path; uint16_t port=0;
  if(!parse_url(url, isHttps, host, port, path)) { Serial.println("URL parse failed"); return false; }

  // Content-Length = {"audio":" + base64(wav) + "}
  size_t wav_len = header_len + total_pcm_bytes;
  size_t b64_len = 4 * ((wav_len + 2) / 3);
  const char* pfx = "{\"audio\":\"";
  const char* sfx = "\"}";
  size_t content_len = strlen(pfx) + b64_len + strlen(sfx);

  std::unique_ptr<WiFiClient> clientPtr;
  if(isHttps){ auto* sc=new WiFiClientSecure(); sc->setInsecure(); clientPtr.reset(sc); }
  else       { clientPtr.reset(new WiFiClient()); }
  WiFiClient& client = *clientPtr;

  // DNS + 重試
  IPAddress ip;
  if(!WiFi.hostByName(host.c_str(), ip)){ Serial.printf("DNS lookup failed for %s\n", host.c_str()); return false; }
  Serial.printf("Resolved %s -> %s\n", host.c_str(), ip.toString().c_str());
  const int MAX_TRY=3;
  bool connected=false;
  for(int k=1;k<=MAX_TRY && !connected;++k){
    Serial.printf("Connecting to %s:%u (try %d/%d)...\n", host.c_str(), port, k, MAX_TRY);
    if(client.connect(host.c_str(), port)) connected=true;
    else delay(500);
  }
  if(!connected){ Serial.println("connect() failed after retries"); return false; }

  // HTTP/1.1 請求
  String req;
  req  = "POST " + path + " HTTP/1.1\r\n";
  req += "Host: " + host + "\r\n";
  req += "Content-Type: application/json\r\n";
  req += "X-API-KEY: " + String(apiKey) + "\r\n";
  req += "Connection: close\r\n";
  req += "Content-Length: " + String((unsigned)content_len) + "\r\n\r\n";
  if(client.print(req)!=(int)req.length()){ client.stop(); return false; }

  if(client.print(pfx)!=(int)strlen(pfx)){ client.stop(); return false; }
  if(!write_base64_stream_from_buffers(client, header, header_len, g_head)){ client.stop(); return false; }
  if(client.print(sfx)!=(int)strlen(sfx)){ client.stop(); return false; }

  // 回應
  uint32_t t0=millis();
  while(!client.available() && millis()-t0<8000) delay(10);
  if(!client.available()){ client.stop(); return false; }

  String status = client.readStringUntil('\n'); Serial.print(status);
  bool ok = status.startsWith("HTTP/1.1 200") || status.startsWith("HTTP/1.1 201");
  while(client.available()){ String line=client.readStringUntil('\n'); Serial.print(line); }
  client.stop();
  return ok;
}
