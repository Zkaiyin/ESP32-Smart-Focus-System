
#include <WiFi.h>
#include <WebServer.h>
#include <esp_now.h>
#include <esp_wifi.h>

// ==================== GPIO ====================

const int RED_LED = 5;
const int GREEN_LED = 6;
const int BUZZER = 7;

// ==================== Wi-Fi ====================

const char* AP_NAME = "ESP32-Focus";
const char* AP_PASSWORD = "Focus1234";

const int WIFI_CHANNEL = 1;

WebServer server(80);

// ==================== ESP-NOW ====================

uint8_t receiverMAC[] = {
  0xA0, 0x85, 0xE3, 0xE6, 0x88, 0xFC
};

struct StatePacket {
  uint8_t mode;
};

bool espNowReady = false;

unsigned long lastSend = 0;

const unsigned long SEND_INTERVAL = 250;

// ==================== Timer ====================

enum Mode { IDLE, FOCUS, REST };

Mode mode = IDLE;

bool running = false;
bool alerting = false;

unsigned long focusMs = 1500000UL;
unsigned long restMs = 300000UL;
unsigned long remainingMs = 1500000UL;

unsigned long lastTick = 0;
unsigned long alertStart = 0;

unsigned int rounds = 0;

// ==================== Web Page ====================

const char PAGE[] PROGMEM = R"HTML(
<!DOCTYPE html>
<html lang="zh-Hant">

<head>

<meta charset="UTF-8">

<meta name="viewport"
content="width=device-width, initial-scale=1">

<title>智慧專注計時器</title>

<style>

* {
  box-sizing: border-box;
}

body {
  margin: 0;
  background: #eef2f6;
  color: #172635;
  font-family: system-ui, sans-serif;
}

main {
  max-width: 480px;
  margin: 20px auto;
  padding: 16px;
}

h1 {
  text-align: center;
  font-size: 26px;
}

.panel {
  background: white;
  border-radius: 18px;
  padding: 24px;
  margin-bottom: 16px;
  box-shadow: 0 4px 20px #1830400d;
}

#phase {
  text-align: center;
  font-size: 18px;
  font-weight: bold;
  color: #456;
}

#time {
  font-size: clamp(36px, 12vw, 60px);
  font-weight: bold;
  text-align: center;
  margin: 12px 0;
  font-variant-numeric: tabular-nums;
}

.track {
  height: 8px;
  background: #e5eaf0;
  border-radius: 8px;
  overflow: hidden;
}

#bar {
  height: 100%;
  width: 0%;
  background: #397d73;
  transition: width .2s;
}

.lights {
  display: flex;
  justify-content: center;
  gap: 24px;
  margin-top: 20px;
}

.dot {
  display: inline-block;
  width: 14px;
  height: 14px;
  border-radius: 50%;
  background: #c6ccd3;
  margin-right: 5px;
}

#red.on {
  background: #dc3636;
  box-shadow: 0 0 10px #dc363666;
}

#green.on {
  background: #189754;
  box-shadow: 0 0 10px #18975466;
}

.counter {
  text-align: center;
  margin-top: 20px;
}

.timeLabel {
  font-size: 17px;
  font-weight: bold;
  margin: 15px 0 10px;
}

.fields {
  display: grid;
  grid-template-columns: repeat(3, minmax(0, 1fr));
  gap: 10px;
}

.field {
  text-align: center;
}

.unit {
  display: block;
  margin-top: 7px;
  font-size: 14px;
  color: #607080;
}

input {
  width: 100%;
  min-width: 0;
  padding: 12px 4px;
  border: 1px solid #c9d2dc;
  border-radius: 10px;
  font-size: 22px;
  text-align: center;
}

button {
  padding: 14px;
  border: 1px solid #c9d2dc;
  border-radius: 10px;
  background: white;
  color: #167d70;
  font-size: 16px;
  cursor: pointer;
  touch-action: manipulation;
}

button.primary {
  background: #397d73;
  color: white;
}

button:disabled {
  opacity: 0.35;
}

.presets {
  display: grid;
  gap: 10px;
  margin-top: 20px;
}

.buttons {
  display: grid;
  grid-template-columns: 1fr 1fr;
  gap: 12px;
  margin-top: 16px;
}

#message {
  text-align: center;
  font-size: 14px;
  margin-top: 16px;
  color: #397d73;
  min-height: 20px;
}

.hint {
  font-size: 12px;
  color: #718096;
  text-align: center;
  margin-top: 14px;
}

.version {
  text-align: center;
  font-size: 12px;
  color: #94a3b8;
}

</style>

</head>

<body>

<main>

<h1>智慧專注計時器</h1>

<section class="panel">

  <div id="phase">等待開始</div>

  <div id="time">00:25:00</div>

  <div class="track">
    <div id="bar"></div>
  </div>

  <div class="lights">

    <span>
      <i class="dot" id="red"></i>專注
    </span>

    <span>
      <i class="dot" id="green"></i>休息
    </span>

  </div>

  <p class="counter">
    已完成專注輪數：
    <strong id="rounds">0</strong>
  </p>

</section>

<section class="panel">

  <div class="timeLabel">專注時間</div>

  <div class="fields">

    <label class="field">
      <input id="focusHour" type="number"
      inputmode="numeric"
      min="0" max="23" step="1" value="0">
      <span class="unit">小時</span>
    </label>

    <label class="field">
      <input id="focusMinute" type="number"
      inputmode="numeric"
      min="0" max="59" step="1" value="25">
      <span class="unit">分鐘</span>
    </label>

    <label class="field">
      <input id="focusSecond" type="number"
      inputmode="numeric"
      min="0" max="59" step="1" value="0">
      <span class="unit">秒鐘</span>
    </label>

  </div>

  <div class="timeLabel">休息時間</div>

  <div class="fields">

    <label class="field">
      <input id="restHour" type="number"
      inputmode="numeric"
      min="0" max="23" step="1" value="0">
      <span class="unit">小時</span>
    </label>

    <label class="field">
      <input id="restMinute" type="number"
      inputmode="numeric"
      min="0" max="59" step="1" value="5">
      <span class="unit">分鐘</span>
    </label>

    <label class="field">
      <input id="restSecond" type="number"
      inputmode="numeric"
      min="0" max="59" step="1" value="0">
      <span class="unit">秒鐘</span>
    </label>

  </div>

  <div class="hint">
    不需要的欄位可留空或填入 0
  </div>

  <div class="presets">

    <button type="button" id="presetBtn">
      番茄鐘模式：25 分鐘 / 5 分鐘
    </button>

    <button type="button" id="demoBtn">
      快速展示：10 秒 / 5 秒
    </button>

  </div>

  <div class="buttons">

    <button type="button"
    class="primary" id="startBtn">
      開始
    </button>

    <button type="button" id="pauseBtn">
      暫停
    </button>

    <button type="button" id="resumeBtn">
      繼續
    </button>

    <button type="button" id="resetBtn">
      重置
    </button>

  </div>

  <div id="message"></div>

</section>

<div class="version">
  Dual ESP32 Smart Focus Timer V5
</div>

</main>

<script>

const el = id => document.getElementById(id);

let sending = false;
let version = 0;
let currentMode = 'idle';

const inputIds = [
  'focusHour',
  'focusMinute',
  'focusSecond',
  'restHour',
  'restMinute',
  'restSecond'
];

// Format time

function formatTime(seconds) {

  seconds = Math.max(0, Math.floor(seconds));

  const hh = String(
    Math.floor(seconds / 3600)
  ).padStart(2, '0');

  const mm = String(
    Math.floor((seconds % 3600) / 60)
  ).padStart(2, '0');

  const ss = String(
    seconds % 60
  ).padStart(2, '0');

  return hh + ':' + mm + ':' + ss;
}

// Read input

function readValue(id) {

  const field = el(id);

  if (field.validity.badInput) {
    return NaN;
  }

  const value = field.value.trim();

  if (value === '') {
    return 0;
  }

  return Number(value);
}

function readDuration(prefix) {

  const h = readValue(prefix + 'Hour');
  const m = readValue(prefix + 'Minute');
  const s = readValue(prefix + 'Second');

  if (
    !Number.isInteger(h) ||
    !Number.isInteger(m) ||
    !Number.isInteger(s)
  ) {
    return null;
  }

  if (
    h < 0 || h > 23 ||
    m < 0 || m > 59 ||
    s < 0 || s > 59
  ) {
    return null;
  }

  return h * 3600 + m * 60 + s;
}

function getDurations() {

  const focus = readDuration('focus');
  const rest = readDuration('rest');

  if (
    focus === null ||
    rest === null ||
    focus <= 0 ||
    rest <= 0
  ) {
    return null;
  }

  return { focus, rest };
}

// Preview

function previewTime() {

  if (currentMode !== 'idle') {
    return;
  }

  const focus = readDuration('focus');

  el('time').textContent =
    focus === null
    ? '--:--:--'
    : formatTime(focus);

  el('bar').style.width = '0%';
}

// Presets

function setPreset(fh, fm, fs, rh, rm, rs) {

  el('focusHour').value = fh;
  el('focusMinute').value = fm;
  el('focusSecond').value = fs;

  el('restHour').value = rh;
  el('restMinute').value = rm;
  el('restSecond').value = rs;

  previewTime();
}

// Render status

function render(s) {

  currentMode = s.mode;

  const seconds =
    Math.ceil(s.remaining / 1000);

  if (s.mode === 'idle') {

    el('phase').textContent = '等待開始';

    previewTime();

  } else {

    el('time').textContent =
      formatTime(seconds);

    if (s.alerting) {

      el('phase').textContent = '時間到！';

    } else if (s.mode === 'focus') {

      el('phase').textContent =
        s.running ? '專注中' : '專注已暫停';

    } else {

      el('phase').textContent =
        s.running ? '休息中' : '休息已暫停';
    }
  }

  el('red').classList.toggle(
    'on', s.mode === 'focus'
  );

  el('green').classList.toggle(
    'on', s.mode === 'rest'
  );

  el('rounds').textContent = s.rounds;

  let progress = s.total > 0
    ? (1 - s.remaining / s.total) * 100
    : 0;

  if (s.mode === 'idle') {
    progress = 0;
  }

  progress = Math.max(
    0, Math.min(100, progress)
  );

  el('bar').style.width = progress + '%';

  el('startBtn').disabled =
    s.mode !== 'idle';

  el('pauseBtn').disabled =
    !s.running || s.alerting;

  el('resumeBtn').disabled =
    s.mode === 'idle' ||
    s.running ||
    s.alerting;

  const locked = s.mode !== 'idle';

  inputIds.forEach(id => {
    el(id).disabled = locked;
  });

  el('presetBtn').disabled = locked;
  el('demoBtn').disabled = locked;
}

// Send command

async function sendAction(action, params = '') {

  if (sending) {
    return;
  }

  sending = true;
  version++;

  try {

    const url =
      '/control?action=' + action +
      params + '&t=' + Date.now();

    const response = await fetch(url, {
      method: 'GET',
      cache: 'no-store'
    });

    if (!response.ok) {
      throw new Error('Request failed');
    }

    const data = await response.json();

    render(data);

    const messages = {
      start: '已開始計時',
      pause: '已暫停計時',
      resume: '已繼續計時',
      reset: '已重置計時器'
    };

    el('message').textContent =
      messages[action];

  } catch (error) {

    el('message').textContent =
      '操作失敗，請確認 Wi-Fi 連線';

  } finally {

    sending = false;
  }
}

// Refresh status

async function refreshStatus() {

  const currentVersion = version;

  if (!sending) {

    try {

      const response = await fetch(
        '/status?t=' + Date.now(),
        { cache: 'no-store' }
      );

      if (!response.ok) {
        throw new Error('Status failed');
      }

      const data = await response.json();

      if (
        !sending &&
        currentVersion === version
      ) {
        render(data);
      }

    } catch (error) {

      if (!sending) {

        el('message').textContent =
          '連線中斷，請確認 Wi-Fi';
      }
    }
  }

  setTimeout(refreshStatus, 500);
}

// Input events

inputIds.forEach(id => {

  el(id).addEventListener('input', () => {

    el('message').textContent = '';

    previewTime();
  });

  el(id).addEventListener('blur', () => {

    if (el(id).value.trim() === '') {
      el(id).value = 0;
    }

    previewTime();
  });
});

// Preset buttons

el('presetBtn').addEventListener('click', () => {

  setPreset(0, 25, 0, 0, 5, 0);

  el('message').textContent =
    '已設定番茄鐘模式';
});

el('demoBtn').addEventListener('click', () => {

  setPreset(0, 0, 10, 0, 0, 5);

  el('message').textContent =
    '已設定快速展示模式';
});

// Control buttons

el('startBtn').addEventListener('click', () => {

  const times = getDurations();

  if (!times) {

    el('message').textContent =
      '請輸入有效時間，專注與休息皆須至少 1 秒';

    return;
  }

  sendAction(
    'start',
    '&focus=' + times.focus +
    '&rest=' + times.rest
  );
});

el('pauseBtn').addEventListener('click', () => {
  sendAction('pause');
});

el('resumeBtn').addEventListener('click', () => {
  sendAction('resume');
});

el('resetBtn').addEventListener('click', () => {
  sendAction('reset');
});

previewTime();

refreshStatus();

</script>

</body>
</html>
)HTML";

// ==================== ESP-NOW Setup ====================

void setupESPNow() {

  if (esp_now_init() != ESP_OK) {

    Serial.println("ESP-NOW init failed");

    return;
  }

  esp_now_peer_info_t peerInfo = {};

  memcpy(
    peerInfo.peer_addr,
    receiverMAC,
    6
  );

  peerInfo.channel = WIFI_CHANNEL;
  peerInfo.ifidx = WIFI_IF_AP;
  peerInfo.encrypt = false;

  if (esp_now_add_peer(&peerInfo) != ESP_OK) {

    Serial.println("Failed to add receiver");

    return;
  }

  espNowReady = true;

  Serial.println("ESP-NOW ready");

  Serial.println(
    "Receiver: A0:85:E3:E6:88:FC"
  );
}

// ==================== Send Wireless State ====================

void sendWirelessState() {

  if (!espNowReady) {
    return;
  }

  StatePacket packet;

  packet.mode = static_cast<uint8_t>(mode);

  esp_err_t result = esp_now_send(
    receiverMAC,
    reinterpret_cast<uint8_t*>(&packet),
    sizeof(packet)
  );

  if (result != ESP_OK) {

    Serial.println("ESP-NOW send error");
  }
}

// ==================== Periodic Synchronization ====================

void updateWireless() {

  static int lastMode = -1;

  unsigned long now = millis();

  int currentMode = static_cast<int>(mode);

  if (
    currentMode != lastMode ||
    now - lastSend >= SEND_INTERVAL
  ) {

    lastSend = now;
    lastMode = currentMode;

    sendWirelessState();
  }
}

// ==================== LED Control ====================

void updateLights() {

  digitalWrite(
    RED_LED,
    mode == FOCUS ? HIGH : LOW
  );

  digitalWrite(
    GREEN_LED,
    mode == REST ? HIGH : LOW
  );
}

// ==================== Reset Timer ====================

void resetTimer() {

  running = false;
  alerting = false;

  mode = IDLE;

  remainingMs = focusMs;

  rounds = 0;

  digitalWrite(BUZZER, HIGH);

  updateLights();

  Serial.println("Timer reset");
}

// ==================== Start Timer ====================

void startTimer() {

  mode = FOCUS;

  running = true;
  alerting = false;

  remainingMs = focusMs;

  lastTick = millis();

  rounds = 0;

  digitalWrite(BUZZER, HIGH);

  updateLights();

  Serial.println("Focus started");
}

// ==================== Update Timer ====================

void updateTimer() {

  unsigned long now = millis();

  if (alerting) {

    unsigned long elapsed =
      now - alertStart;

    if (elapsed >= 1200) {

      digitalWrite(BUZZER, HIGH);

      alerting = false;

      if (mode == FOCUS) {

        mode = REST;

        remainingMs = restMs;

        Serial.println("Break started");

      } else {

        mode = FOCUS;

        remainingMs = focusMs;

        Serial.println("Focus started");
      }

      running = true;

      lastTick = now;

      updateLights();

    } else {

      bool beepOn =
        elapsed < 300 ||
        (elapsed >= 600 && elapsed < 900);

      digitalWrite(
        BUZZER,
        beepOn ? LOW : HIGH
      );
    }

    return;
  }

  if (!running || mode == IDLE) {
    return;
  }

  unsigned long elapsed =
    now - lastTick;

  lastTick = now;

  if (elapsed >= remainingMs) {

    remainingMs = 0;

    running = false;

    alerting = true;

    alertStart = now;

    if (mode == FOCUS) {
      rounds++;
    }

    digitalWrite(BUZZER, LOW);

    Serial.println("Time up");

  } else {

    remainingMs -= elapsed;
  }
}

// ==================== Web Status ====================

void sendStatus() {

  const char* modeName =
    mode == FOCUS ? "focus" :
    mode == REST ? "rest" : "idle";

  unsigned long total =
    mode == REST ? restMs : focusMs;

  String json = "{";

  json += "\"mode\":\"";
  json += modeName;
  json += "\",";

  json += "\"remaining\":";
  json += String(remainingMs);
  json += ",";

  json += "\"total\":";
  json += String(total);
  json += ",";

  json += "\"running\":";
  json += (running ? "true" : "false");
  json += ",";

  json += "\"alerting\":";
  json += (alerting ? "true" : "false");
  json += ",";

  json += "\"rounds\":";
  json += String(rounds);

  json += "}";

  server.sendHeader(
    "Cache-Control",
    "no-store"
  );

  server.send(
    200,
    "application/json",
    json
  );
}

// ==================== Validate Duration ====================

bool validDuration(const String& value) {

  if (
    value.length() == 0 ||
    value.length() > 5
  ) {
    return false;
  }

  for (
    unsigned int i = 0;
    i < value.length();
    i++
  ) {

    if (value[i] < '0' || value[i] > '9') {
      return false;
    }
  }

  long seconds = value.toInt();

  return seconds >= 1 &&
         seconds <= 86399;
}

// ==================== Web Control ====================

void handleControl() {

  String action = server.arg("action");

  Serial.print("Command: ");
  Serial.println(action);

  updateTimer();

  if (action == "start") {

    if (mode == IDLE) {

      String fValue = server.arg("focus");
      String rValue = server.arg("rest");

      if (
        !validDuration(fValue) ||
        !validDuration(rValue)
      ) {

        server.send(
          400,
          "text/plain",
          "Invalid duration"
        );

        return;
      }

      focusMs =
        (unsigned long)fValue.toInt() * 1000UL;

      restMs =
        (unsigned long)rValue.toInt() * 1000UL;

      startTimer();
    }

  } else if (action == "pause") {

    if (mode != IDLE && !alerting) {

      running = false;

      digitalWrite(BUZZER, HIGH);

      Serial.println("Timer paused");
    }

  } else if (action == "resume") {

    if (
      mode != IDLE &&
      !running &&
      !alerting
    ) {

      lastTick = millis();

      running = true;

      Serial.println("Timer resumed");
    }

  } else if (action == "reset") {

    resetTimer();

  } else {

    server.send(
      400,
      "text/plain",
      "Unknown command"
    );

    return;
  }

  sendStatus();
}

// ==================== Setup ====================

void setup() {

  Serial.begin(115200);

  pinMode(RED_LED, OUTPUT);
  pinMode(GREEN_LED, OUTPUT);

  digitalWrite(BUZZER, HIGH);

  pinMode(BUZZER, OUTPUT);

  resetTimer();

  WiFi.mode(WIFI_AP);

  if (!WiFi.softAP(
    AP_NAME,
    AP_PASSWORD,
    WIFI_CHANNEL
  )) {

    Serial.println("Wi-Fi AP failed");

    return;
  }

  Serial.println("========================");

  Serial.println("Dual ESP32 Timer V5");

  Serial.print("Wi-Fi: ");
  Serial.println(AP_NAME);

  Serial.print("AP MAC: ");
  Serial.println(WiFi.softAPmacAddress());

  Serial.print("Open http://");
  Serial.println(WiFi.softAPIP());

  Serial.println("========================");

  setupESPNow();

  server.on("/", HTTP_GET, []() {

    server.sendHeader(
      "Cache-Control",
      "no-store"
    );

    server.send(
      200,
      "text/html; charset=utf-8",
      PAGE
    );
  });

  server.on("/status", HTTP_GET, []() {

    updateTimer();

    sendStatus();
  });

  server.on(
    "/control",
    HTTP_GET,
    handleControl
  );

  server.begin();

  Serial.println("Web server ready");
}

// ==================== Main Loop ====================

void loop() {

  updateTimer();

  updateWireless();

  server.handleClient();

  delay(2);
}