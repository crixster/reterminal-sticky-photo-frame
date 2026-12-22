#include <Arduino.h>
#include <Seeed_GFX.h>
#include <WiFi.h>
#include <WebServer.h>
#include <DNSServer.h>
#include <FS.h>
#include <SD.h>
#include <SPI.h>
#include <esp_sleep.h>
#include <esp_system.h>
#include <driver/gpio.h>
#include <bus/Bus_SPI.h>

// reTerminal Sticky, Seeed_GFX2. No QRCode library required.
constexpr int W = 800, H = 480;
constexpr size_t PHOTO_BYTES = 48000;
constexpr int PWR_HOLD = 45, PWR_LOCK = 46, WAKE = 4;
constexpr int EPD_EN = 47, TOUCH_EN = 42, TOUCH_RST = 41, MIC_EN = 38, BUZZER = 48;
constexpr unsigned long IDLE_MS = 300000, ACTION_MS = 2000;
const char* SSID = "Sticky-Display";
const char* PHOTO = "/photo.bin";
const char* TEMP = "/upload.tmp";
const byte DNS_PORT = 53;

Seeed_GFX display(Seeed_Product::reTerminal_Sticky);
WebServer server(80);
DNSServer dnsServer;
uint8_t* imageData = nullptr;
bool sdReady = false;
File uploadFile;
size_t uploaded = 0;
bool uploadStarted = false, uploadFailed = false, uploadComplete = false, pending = false;
unsigned long lastActivity = 0, actionAt = 0;

// Persists across ESP32 deep sleep.
RTC_DATA_ATTR bool sleptWithPhoto = false;

// Debounced AI/OK button: short press while awake requests sleep.
int lastButtonRaw = HIGH;
int stableButton = HIGH;
unsigned long buttonChangedAt = 0;
constexpr unsigned long BUTTON_DEBOUNCE_MS = 45;

const uint8_t QR_WIFI[] PROGMEM = {
  0xFE,0xF7,0x72,0x3F,0xC1,0x48,0x89,0x10,0x6E,0x91,0x11,0xEB,0xB7,0x43,0x33,0xD5,
  0xDB,0xA9,0x99,0xE2,0xEC,0x17,0x77,0x45,0x07,0xFA,0xAA,0xAA,0xFE,0x01,0x88,0x86,
  0x00,0xE6,0xDD,0xD9,0x79,0xF0,0x84,0x47,0xF1,0xFB,0xFB,0xBB,0xD1,0x68,0x07,0x77,
  0x44,0xA1,0x2E,0x66,0x2A,0xB6,0xC5,0x33,0x3E,0xA1,0x69,0xC4,0x4F,0x9A,0x7A,0x48,
  0x85,0xD1,0x0F,0xDD,0xDB,0xA0,0xC0,0xE4,0x47,0x71,0x29,0xC3,0xBA,0xC9,0x35,0x93,
  0x77,0x50,0xA1,0xAC,0x66,0x6A,0x53,0x4C,0x33,0x29,0xB3,0x2D,0xC4,0x45,0x12,0x71,
  0x88,0x88,0x8B,0xC6,0x1D,0xDC,0xFC,0x80,0x54,0x44,0xC7,0xBF,0x93,0xBB,0xAA,0x30,
  0x57,0x77,0x71,0x8B,0xA2,0x66,0x7F,0x9D,0xD2,0x33,0x3E,0xC6,0xEA,0xC4,0x45,0x3F,
  0x05,0xC8,0x89,0x28,0xFE,0xBD,0xDC,0x9C,0x80
};
constexpr int QR_WIFI_SIZE = 33;

const char PAGE[] PROGMEM = R"STICKYPAGE(<!doctype html><html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1"><meta name="theme-color" content="#1769e0"><meta name="description" content="Offline photo converter for reTerminal Sticky"><title>Sticky Photo</title><style>:root{font-family:system-ui,sans-serif;color-scheme:light dark}*{box-sizing:border-box}body{margin:0;background:#eef2f8;color:#202936}main{max-width:640px;margin:auto;padding:18px}.card{background:white;border-radius:20px;padding:22px;box-shadow:0 4px 22px #0001}h1{margin:0 0 6px;font-size:1.7rem}p{line-height:1.5;color:#526070}label{display:block;font-weight:650;margin-top:16px}input,select,button{font:inherit;width:100%;padding:12px;margin-top:8px;border-radius:10px;border:1px solid #aab6c6}input[type="checkbox"]{width:auto;margin-top:0;margin-right:8px;transform:scale(1.15)}.check-row{display:flex;align-items:center;margin-top:16px;font-weight:650;cursor:pointer}button{border:0;background:#1769e0;color:white;font-weight:700;cursor:pointer}button.secondary{background:#334155}button:disabled{opacity:.5;cursor:default}canvas{display:block;width:100%;aspect-ratio:5/3;border:1px solid #aab6c6;border-radius:10px;background:white;image-rendering:pixelated}progress{width:100%;height:20px;margin-top:12px}#status{min-height:2.5em}small{color:#64748b}a{color:#1769e0}@media(prefers-color-scheme:dark){body{background:#101827;color:#e8eef8}.card{background:#1c293b}p,small{color:#b6c5d8}input,select{background:#162236;color:white}a{color:#8bbcff}}</style></head><body><main><div class="card"><h1>Sticky Photo</h1><p>Convert pictures offline for your 800 × 480 reTerminal Sticky.</p><button id="install" hidden>Install app</button><label for="photo">Choose photo</label><input id="photo" type="file" accept="image/*"><label for="fit">Image fit</label><select id="fit"><option value="cover">Fill and crop</option><option value="contain">Fit entire image</option></select><label for="mode">Processing</label><select id="mode"><option value="threshold">Black and white (strong cutoff)</option><option value="dither">Floyd-Steinberg dither</option></select><label for="darkness">Darkness: <span id="darknessValue">0</span></label><input id="darkness" type="range" min="-100" max="100" value="0"><label for="threshold">Threshold: <span id="thresholdValue">128</span></label><input id="threshold" type="range" min="1" max="254" value="128"><label class="check-row" for="alternateBw"><input id="alternateBw" type="checkbox">Alternate B&amp;W (swap black &amp; white)</label><button id="resetAdjustments" type="button" class="secondary">Reset Adjustments</button><h2>Preview</h2><canvas id="preview" width="800" height="480"></canvas><button id="download" class="secondary" disabled>Save .bin (48,000 bytes)</button><label for="ip">Sticky address</label><input id="ip" value="192.168.4.1" inputmode="decimal" spellcheck="false"><button id="send" disabled>Send to Sticky</button><progress id="progress" value="0" max="100"></progress><div id="pct">0%</div><button id="sleep" class="secondary">Sleep Now</button><p id="status" role="status" aria-live="polite">Choose an image to begin.</p><small>Connect your phone to Sticky-Display and tap "Use network as is" if prompted, then open <a href="http://192.168.4.1">http://192.168.4.1</a>.</small></div></main><script src="/app.js" defer></script></body></html>)STICKYPAGE";
const char SCRIPT[] PROGMEM = R"STICKYJS(const $=id=>document.getElementById(id);let source=null,bitmap=null,busy=false,installPrompt=null;const c=$('preview'),ctx=c.getContext('2d',{willReadFrequently:true});function status(s){$('status').textContent=s}function controls(){for(const id of ['photo','fit','mode','darkness','threshold','alternateBw','resetAdjustments'])$(id).disabled=busy;$('download').disabled=busy||!bitmap;$('send').disabled=busy||!bitmap;$('sleep').disabled=busy}function convert(){if(!source||busy)return;bitmap=null;controls();ctx.fillStyle='#fff';ctx.fillRect(0,0,800,480);const iw=source.naturalWidth,ih=source.naturalHeight;if(!iw||!ih){status('Invalid image');return}const scale=$('fit').value==='cover'?Math.max(800/iw,480/ih):Math.min(800/iw,480/ih);const w=iw*scale,h=ih*scale;ctx.drawImage(source,(800-w)/2,(480-h)/2,w,h);let frame;try{frame=ctx.getImageData(0,0,800,480)}catch(e){status('Unable to process this image');return}const p=frame.data,g=new Float32Array(384000),darkness=Number($('darkness').value);for(let i=0;i<g.length;i++){let j=i*4;let lum=p[j]*.299+p[j+1]*.587+p[j+2]*.114-darkness;g[i]=lum<0?0:lum>255?255:lum}const threshold=Number($('threshold').value),altBw=$('alternateBw').checked;bitmap=new Uint8Array(48000);for(let y=0;y<480;y++)for(let x=0;x<800;x++){const i=y*800+x,old=g[i],v=old<threshold?0:255,err=old-v;const outV=altBw?(v===0?255:0):v;if(outV===0)bitmap[i>>3]|=128>>(i&7);let j=i*4;p[j]=p[j+1]=p[j+2]=outV;p[j+3]=255;if($('mode').value==='dither'){if(x<799)g[i+1]+=err*7/16;if(y<479){if(x>0)g[i+799]+=err*3/16;g[i+800]+=err*5/16;if(x<799)g[i+801]+=err/16}}}ctx.putImageData(frame,0,0);status('Ready: 48,000 bytes');controls()}$('photo').addEventListener('change',()=>{const f=$('photo').files[0];if(!f)return;bitmap=null;controls();const url=URL.createObjectURL(f),im=new Image();im.onload=()=>{source=im;convert();URL.revokeObjectURL(url)};im.onerror=()=>{status('Could not read image');URL.revokeObjectURL(url)};im.src=url});for(const id of ['fit','mode','alternateBw'])$(id).addEventListener('change',convert);$('darkness').addEventListener('input',()=>{$('darknessValue').textContent=$('darkness').value;convert()});$('threshold').addEventListener('input',()=>{$('thresholdValue').textContent=$('threshold').value;convert()});$('resetAdjustments').addEventListener('click',()=>{$('darkness').value='0';$('darknessValue').textContent='0';$('threshold').value='128';$('thresholdValue').textContent='128';$('alternateBw').checked=false;convert()});$('download').addEventListener('click',()=>{if(!bitmap)return;const u=URL.createObjectURL(new Blob([bitmap],{type:'application/octet-stream'}));const a=document.createElement('a');a.href=u;a.download='sticky_photo.bin';a.click();setTimeout(()=>URL.revokeObjectURL(u),1000)});function base(){const ip=$('ip').value.trim();if(!/^192\.168\.4\.1$/.test(ip)&&!/^\d{1,3}(\.\d{1,3}){3}$/.test(ip))throw Error('Enter a numeric IPv4 address');if(ip.split('.').some(n=>Number(n)>255))throw Error('Invalid IP address');return 'http://'+ip}function post(path,data){return new Promise((resolve,reject)=>{let xhr=new XMLHttpRequest();xhr.open('POST',base()+path,true);xhr.timeout=60000;xhr.upload.onprogress=e=>{if(e.lengthComputable){let pct=Math.round(e.loaded/e.total*100);$('progress').value=pct;$('pct').textContent=pct+'% sent'}};xhr.onload=()=>xhr.status===200?resolve(xhr.responseText):reject(Error('HTTP '+xhr.status+': '+xhr.responseText));xhr.onerror=()=>reject(Error('Connection blocked or unavailable. Try the Sticky-hosted webpage.'));xhr.ontimeout=()=>reject(Error('Connection timed out'));xhr.send(data)})}$('send').addEventListener('click',async()=>{if(!bitmap||busy)return;busy=true;controls();$('progress').value=0;$('pct').textContent='0%';status('Uploading...');try{let f=new FormData();f.append('image',new Blob([bitmap],{type:'application/octet-stream'}),'photo.bin');await post('/upload',f);status('Upload accepted. Sticky is refreshing and entering deep sleep.')}catch(e){status(e.message)}finally{busy=false;controls()}});$('sleep').addEventListener('click',async()=>{if(busy)return;busy=true;controls();status('Requesting sleep...');try{await post('/sleep',null);status('Sleep requested. Sticky will restore the saved photo.')}catch(e){status(e.message)}finally{busy=false;controls()}});window.addEventListener('beforeinstallprompt',e=>{e.preventDefault();installPrompt=e;$('install').hidden=false});$('install').addEventListener('click',async()=>{if(!installPrompt)return;installPrompt.prompt();await installPrompt.userChoice;installPrompt=null;$('install').hidden=true});controls();)STICKYJS";

void releaseHolds() {
  gpio_deep_sleep_hold_dis();
  const int pins[] = {PWR_HOLD, PWR_LOCK, EPD_EN, TOUCH_EN, TOUCH_RST, MIC_EN, BUZZER, WAKE};
  for (int pin : pins) gpio_hold_dis((gpio_num_t)pin);
}

void keepPower() {
  pinMode(PWR_HOLD, OUTPUT);
  pinMode(PWR_LOCK, OUTPUT);
  digitalWrite(PWR_HOLD, HIGH);
  digitalWrite(PWR_LOCK, HIGH);
}

void holdPin(int pin, int level) {
  gpio_hold_dis((gpio_num_t)pin);
  pinMode(pin, OUTPUT);
  digitalWrite(pin, level);
  gpio_hold_en((gpio_num_t)pin);
}

bool refresh() {
  Serial1.println("[EPD] refresh() start...");
  Serial1.flush();
  GfxResult r = display.refresh();
  Serial1.printf("[EPD] refresh() done: ok=%d msg=%s\n",
                 r.ok() ? 1 : 0, r.message ? r.message : "");
  Serial1.flush();
  return r.ok();
}

void qrDraw(const uint8_t* bits, int size, int x, int y, int scale) {
  // Four-module quiet zone around QR for reliable scanning.
  display.fillRect(x - 4 * scale, y - 4 * scale, (size + 8) * scale, (size + 8) * scale, TFT_WHITE);
  for (int row = 0; row < size; row++) {
    for (int col = 0; col < size; col++) {
      int index = row * size + col;
      if (pgm_read_byte(bits + (index >> 3)) & (0x80 >> (index & 7))) {
        display.fillRect(x + col * scale, y + row * scale, scale, scale, TFT_BLACK);
      }
    }
  }
}

bool showQR() {
  display.fillScreen(TFT_WHITE);
  display.setTextColor(TFT_BLACK, TFT_WHITE);
  display.setTextSize(3);
  display.setCursor(135, 22);
  display.print("Sticky Photo Frame");

  qrDraw(QR_WIFI, QR_WIFI_SIZE, 130, 115, 7);

  display.setTextSize(2);
  display.setCursor(415, 120);
  display.print("Scan to join Wi-Fi:");
  display.setCursor(415, 152);
  display.print("SSID: Sticky-Display");
  display.setCursor(415, 184);
  display.print("Tap 'Use network as is'");
  display.setCursor(415, 235);
  display.print("Upload page:");
  display.setCursor(415, 267);
  display.print("http://192.168.4.1");

  display.setCursor(130, 425);
  display.print("Choose photo, upload, or press AI/OK to sleep");
  return refresh();
}

bool mountCard() {
  // display.begin() has already powered the SD slot and started the SPI bus
  pinMode(11, INPUT_PULLUP);
  delay(100);
  if (digitalRead(11) == HIGH) {
    Serial1.println("[SD] No card detected");
    return false;
  }
  Bus_SPI& bus = static_cast<Bus_SPI&>(display.panel().driver().bus());
  SPIClass* spi = bus.spiInstance();
  if (!spi || !SD.begin(8, *spi, 4000000)) {
    Serial1.println("[SD] Mount failed: use FAT32 MBR card");
    return false;
  }
  Serial1.printf("[SD] Ready: %llu MB\n", SD.cardSize() / 1048576ULL);
  return true;
}

bool loadPhoto() {
  if (!sdReady || !imageData) return false;
  File f = SD.open(PHOTO, "r");
  if (!f) return false;
  if (f.size() != PHOTO_BYTES) {
    f.close();
    return false;
  }
  size_t n = f.read(imageData, PHOTO_BYTES);
  f.close();
  return n == PHOTO_BYTES;
}

bool showPhoto() {
  if (!imageData) return false;
  display.fillScreen(TFT_WHITE);
  for (int y = 0; y < H; y++) {
    for (int xb = 0; xb < W / 8; xb++) {
      uint8_t b = imageData[y * 100 + xb];
      if (!b) continue;
      for (int bit = 0; bit < 8; bit++) {
        if (b & (0x80 >> bit)) {
          display.drawPixel(xb * 8 + bit, y, TFT_BLACK);
        }
      }
    }
  }
  return refresh();
}

void goSleep() {
  // Remember if a saved photo exists so waking from sleep can redraw it.
  sleptWithPhoto = loadPhoto();

  dnsServer.stop();
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);

  pinMode(WAKE, INPUT_PULLUP);
  while (digitalRead(WAKE) == LOW) delay(10);
  delay(30);

  holdPin(PWR_HOLD, HIGH);
  holdPin(PWR_LOCK, HIGH);
  holdPin(EPD_EN, LOW);
  holdPin(TOUCH_EN, LOW);
  holdPin(TOUCH_RST, LOW);
  holdPin(MIC_EN, LOW);
  holdPin(BUZZER, LOW);

  pinMode(WAKE, INPUT_PULLUP);
  gpio_hold_en((gpio_num_t)WAKE);
  esp_sleep_enable_ext1_wakeup_io(1ULL << WAKE, ESP_EXT1_WAKEUP_ANY_LOW);
  gpio_deep_sleep_hold_en();

  Serial1.println("Deep sleep. Press AI/OK to wake.");
  Serial1.flush();
  delay(50);
  esp_deep_sleep_start();
}

void scheduleSleep() {
  pending = true;
  actionAt = millis() + ACTION_MS;
}

void handleUpload() {
  HTTPUpload& u = server.upload();
  lastActivity = millis();
  if (u.status == UPLOAD_FILE_START) {
    if (!sdReady) {
      uploadFailed = true;
      uploadStarted = false;
      return;
    }
    uploaded = 0;
    uploadFailed = false;
    uploadComplete = false;
    uploadStarted = true;
    SD.remove(TEMP);
    uploadFile = SD.open(TEMP, "w");
    if (!uploadFile) uploadFailed = true;
  } else if (u.status == UPLOAD_FILE_WRITE) {
    if (uploadFailed) return;
    if (u.currentSize > PHOTO_BYTES - uploaded) {
      uploadFailed = true;
      return;
    }
    size_t n = uploadFile.write(u.buf, u.currentSize);
    uploaded += n;
    if (n != u.currentSize) uploadFailed = true;
  } else if (u.status == UPLOAD_FILE_END) {
    if (uploadFile) uploadFile.close();
    if (uploaded != PHOTO_BYTES) uploadFailed = true;
    if (uploadFailed) {
      SD.remove(TEMP);
      return;
    }
    File f = SD.open(TEMP, "r");
    if (!f || f.size() != PHOTO_BYTES) {
      if (f) f.close();
      uploadFailed = true;
      SD.remove(TEMP);
      return;
    }
    size_t n = f.read(imageData, PHOTO_BYTES);
    f.close();
    if (n != PHOTO_BYTES) {
      uploadFailed = true;
      SD.remove(TEMP);
      return;
    }
    // Retain old image as a backup until the new image is installed.
    SD.remove("/photo.bak");
    if (SD.exists(PHOTO) && !SD.rename(PHOTO, "/photo.bak")) {
      uploadFailed = true;
      SD.remove(TEMP);
      return;
    }
    if (!SD.rename(TEMP, PHOTO)) {
      if (SD.exists("/photo.bak")) SD.rename("/photo.bak", PHOTO);
      uploadFailed = true;
      return;
    }
    SD.remove("/photo.bak");
    uploadComplete = true;
  } else if (u.status == UPLOAD_FILE_ABORTED) {
    if (uploadFile) uploadFile.close();
    SD.remove(TEMP);
    uploadFailed = true;
  }
}

void redirectToUploadPage() {
  lastActivity = millis();
  server.sendHeader("Location", "http://192.168.4.1/", true);
  server.send(302, "text/plain", "Redirecting to Sticky upload page...");
}

void routes() {
  server.on("/", HTTP_GET, []() {
    lastActivity = millis();
    server.send_P(200, "text/html", PAGE);
  });
  server.on("/app.js", HTTP_GET, []() {
    lastActivity = millis();
    server.send_P(200, "application/javascript", SCRIPT);
  });
  server.on("/upload", HTTP_POST, []() {
    if (!sdReady) {
      server.send(503, "text/plain", "Insert FAT32 microSD and restart");
      return;
    }
    if (pending || !uploadStarted || uploadFailed || !uploadComplete) {
      server.send(400, "text/plain", "Invalid or incomplete upload");
      return;
    }
    uploadStarted = false;
    uploadComplete = false;
    server.send(200, "text/plain", "Upload received");
    scheduleSleep();
  }, handleUpload);
  server.on("/sleep", HTTP_POST, []() {
    if (pending) {
      server.send(409, "text/plain", "Already sleeping");
      return;
    }
    if (uploadStarted && !uploadComplete && !uploadFailed) {
      server.send(409, "text/plain", "Upload in progress");
      return;
    }
    server.send(200, "text/plain", "Sleep scheduled");
    scheduleSleep();
  });

  // Captive portal & general fallback -> redirect connected device to the upload page.
  server.on("/generate_204", HTTP_ANY, redirectToUploadPage);
  server.on("/hotspot-detect.html", HTTP_ANY, redirectToUploadPage);
  server.on("/fwlink", HTTP_ANY, redirectToUploadPage);
  server.on("/connecttest.txt", HTTP_ANY, redirectToUploadPage);
  server.onNotFound(redirectToUploadPage);

  server.begin();
}

void onWiFiEvent(WiFiEvent_t event, WiFiEventInfo_t info) {
  if (event == ARDUINO_EVENT_WIFI_AP_STACONNECTED) {
    const uint8_t* mac = info.wifi_ap_staconnected.mac;
    Serial1.printf("[WIFI] Device connected: %02X:%02X:%02X:%02X:%02X:%02X (AID %d)\n",
                   mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
                   info.wifi_ap_staconnected.aid);
    lastActivity = millis();
  } else if (event == ARDUINO_EVENT_WIFI_AP_STAIPASSIGNED) {
    IPAddress ip(info.wifi_ap_staipassigned.ip.addr);
    Serial1.printf("[WIFI] Device assigned IP: %s\n", ip.toString().c_str());
  } else if (event == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) {
    const uint8_t* mac = info.wifi_ap_stadisconnected.mac;
    Serial1.printf("[WIFI] Device disconnected: %02X:%02X:%02X:%02X:%02X:%02X\n",
                   mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  }
}

void setup() {
  releaseHolds();
  keepPower();
  Serial1.begin(115200, SERIAL_8N1, 44, 43);
  delay(300);
  Serial1.println("[BOOT] reTerminal Sticky Photo Frame");
  Serial1.printf("[BOOT] Reset reason: %d, Wakeup cause: %d\n",
                 (int)esp_reset_reason(), (int)esp_sleep_get_wakeup_cause());

  pinMode(WAKE, INPUT_PULLUP);
  lastButtonRaw = digitalRead(WAKE);
  stableButton = lastButtonRaw;
  buttonChangedAt = millis();

  imageData = (uint8_t*)ps_malloc(PHOTO_BYTES);
  if (!imageData) imageData = (uint8_t*)malloc(PHOTO_BYTES);
  if (!imageData) {
    Serial1.println("[FATAL] No image memory");
    while (true) delay(1000);
  }

  Serial1.println("[DISPLAY] Calling begin()...");
  if (!display.begin()) {
    Serial1.println("[FATAL] display.begin() failed. Check Seeed_GFX2 and Sticky board profile.");
    while (true) delay(1000);
  }
  Serial1.println("[DISPLAY] begin() OK");

  Serial1.println("[SD] Mounting microSD...");
  sdReady = mountCard();
  if (!sdReady) Serial1.println("[SD] No storage; web server still available");

  const bool wokeFromSleep = (esp_sleep_get_wakeup_cause() != ESP_SLEEP_WAKEUP_UNDEFINED);
  if (wokeFromSleep && sleptWithPhoto && loadPhoto()) {
    Serial1.println("[WAKE] Restoring photo from before sleep...");
    if (!showPhoto()) {
      Serial1.println("[WAKE] Photo refresh failed; falling back to QR");
      showQR();
    }
  } else {
    sleptWithPhoto = false;
    Serial1.println("[BOOT] Showing QR code...");
    if (!showQR()) {
      Serial1.println("[DISPLAY] QR refresh FAILED");
    }
  }

  WiFi.onEvent(onWiFiEvent);
  Serial1.println("[WIFI] Starting open access point...");
  WiFi.mode(WIFI_AP);
  const IPAddress apIP(192, 168, 4, 1);
  WiFi.softAPConfig(apIP, apIP, IPAddress(255, 255, 255, 0));
  if (!WiFi.softAP(SSID)) {
    Serial1.println("[FATAL] Wi-Fi failed");
    while (true) delay(1000);
  }
  Serial1.printf("[WIFI] AP ready: %s\n", WiFi.softAPIP().toString().c_str());

  dnsServer.start(DNS_PORT, "*", apIP);
  routes();
  lastActivity = millis();
  Serial1.println("[READY] Sticky-Display / http://192.168.4.1");
}

void loop() {
  dnsServer.processNextRequest();
  server.handleClient();

  // AI/OK (GPIO4) can both request sleep while awake and wake from deep sleep.
  const int raw = digitalRead(WAKE);
  if (raw != lastButtonRaw) {
    lastButtonRaw = raw;
    buttonChangedAt = millis();
  }
  if (millis() - buttonChangedAt >= BUTTON_DEBOUNCE_MS && raw != stableButton) {
    stableButton = raw;
    if (stableButton == LOW && !pending) {
      Serial1.println("[BUTTON] AI/OK pressed: sleep requested");
      scheduleSleep();
    }
  }

  if (pending && (int32_t)(millis() - actionAt) >= 0) {
    pending = false;
    if (loadPhoto() && !showPhoto()) {
      lastActivity = millis();
      return;
    }
    goSleep();
  }

  if (!pending && millis() - lastActivity > IDLE_MS) {
    if (loadPhoto() && !showPhoto()) {
      lastActivity = millis();
      return;
    }
    goSleep();
  }

  delay(2);
}
