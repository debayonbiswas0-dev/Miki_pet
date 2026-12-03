/*
  MIKI DESK PET V6 - ESP8266 NodeMCU
  Hardware:
    OLED SSD1306 I2C 128x64: SDA=D2, SCL=D1, address 0x3C
    Push button: D5 to GND (INPUT_PULLUP)
    Active buzzer: D6 (check your buzzer module polarity)
  Libraries:
    ESP8266 board package
    Adafruit GFX Library
    Adafruit SSD1306

  IMPORTANT:
  - Change WIFI_NAME and WIFI_PASSWORD below.
  - Phone and ESP8266 must be on the same Wi-Fi network.
  - App can use the IP printed in Serial Monitor.
*/

#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <Wire.h>
#include <time.h>
#include <stdio.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <Fonts/FreeSansOblique9pt7b.h>

// =============== WIFI ===============
const char* ssid = "YOUR_WIFI_NAME";
const char* password = "YOUR_WIFI_PASSWORD";

// =============== OLED ===============
#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64
#define OLED_RESET -1
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// =============== PINS ===============
#define BUTTON D5
#define BUZZER D6

ESP8266WebServer server(80);

// =============== PET ===============
const char* moods[] = {
  "HAPPY", "SAD", "ANGRY", "SLEEPY", "LOVE",
  "SURPRISE", "CRY", "SUSPICIOUS", "DIZZY", "COOL"
};
int mood = 0;
bool autoMode = true;
bool sleepMode = false;
unsigned long lastAuto = 0;
unsigned long lastDraw = 0;

// =============== BLINK ===============
bool blinkNow = false;
unsigned long blinkStart = 0;
unsigned long nextBlink = 0;

// =============== PHONE ===============
bool phoneConnected = false;
unsigned long lastPhoneSeen = 0;

// =============== TIME SYNC ===============
bool timeSynced = false;
bool wasConnected = false;
unsigned long lastSyncAttempt = 0;

void startTimeSync() {
  configTime(6 * 3600, 0, "pool.ntp.org", "time.google.com");
  lastSyncAttempt = millis();
  Serial.println("TIME SYNC STARTED");
}

bool getTime(struct tm &t) {
  time_t now = time(nullptr);
  if (!timeSynced) {
    if (now < 1700000000) return false;
    timeSynced = true;
    Serial.println("TIME SYNC SUCCESS!");
  }
  localtime_r(&now, &t);
  return true;
}

void checkWiFiTime() {
  bool connected = WiFi.status() == WL_CONNECTED;
  if (connected && !wasConnected) startTimeSync();
  wasConnected = connected;

  if (connected && !timeSynced &&
      millis() - lastSyncAttempt > 60000UL) {
    startTimeSync();
  }

  time_t now = time(nullptr);
  if (!timeSynced && now >= 1700000000) {
    timeSynced = true;
    Serial.println("TIME SYNC SUCCESS!");
  }
}

// =============== ALARM ===============
bool alarmEnabled = false;
bool alarmRinging = false;
int alarmHour = 7;
int alarmMinute = 0;

// Alarm runs for 1 or 2 hours, beeping for 15 seconds every 5 minutes.
int alarmSessionMinutes = 60;
unsigned long alarmStart = 0;
int lastAlarmDay = -1;

const unsigned long BEEP_DURATION = 15000UL;
const unsigned long BEEP_CYCLE = 300000UL;

void checkAlarm() {
  struct tm t;
  if (getTime(t)) {
    if (alarmEnabled && !alarmRinging &&
        t.tm_hour == alarmHour && t.tm_min == alarmMinute &&
        t.tm_yday != lastAlarmDay) {
      alarmRinging = true;
      alarmStart = millis();
      lastAlarmDay = t.tm_yday;
    }
  }

  if (!alarmRinging) {
    digitalWrite(BUZZER, LOW);
    return;
  }

  unsigned long elapsed = millis() - alarmStart;
  unsigned long sessionMs = (unsigned long)alarmSessionMinutes * 60000UL;

  if (elapsed >= sessionMs) {
    alarmRinging = false;
    alarmEnabled = false;
    digitalWrite(BUZZER, LOW);
    return;
  }

  unsigned long cyclePosition = elapsed % BEEP_CYCLE;
  digitalWrite(BUZZER, cyclePosition < BEEP_DURATION ? HIGH : LOW);
}

// =============== HELPERS ===============
void markPhoneConnected() {
  phoneConnected = true;
  lastPhoneSeen = millis();
}

void drawHeart(int x, int y) {
  display.fillCircle(x - 4, y, 5, BLACK);
  display.fillCircle(x + 4, y, 5, BLACK);
  display.fillTriangle(x - 9, y + 2, x + 9, y + 2, x, y + 13, BLACK);
}

// =============== OLED DRAW ===============
void drawEyes() {
  display.clearDisplay();
  display.setTextColor(WHITE);

  struct tm t;
  bool timeOK = getTime(t);

  if (timeOK) {
    int h = t.tm_hour % 12;
    if (h == 0) h = 12;
    char timeText[16];
    snprintf(timeText, sizeof(timeText), "%02d:%02d %s",
             h, t.tm_min, t.tm_hour >= 12 ? "PM" : "AM");
    display.setFont(&FreeSansOblique9pt7b);
    display.setCursor(0, 10);
    display.print(timeText);
    display.setFont(NULL);
  } else {
    display.setCursor(2, 10);
    display.print("SYNC...");
  }

  display.setTextSize(1);
  display.setCursor(82, 2);
  if (WiFi.status() == WL_CONNECTED) {
    if (phoneConnected && millis() - lastPhoneSeen < 10000UL)
      display.print("WiFi+PH");
    else
      display.print("WiFi");
  } else {
    display.print("OFF");
  }

  int leftX = 10, rightX = 76;
  int eyeY = blinkNow ? 29 : 14;
  int eyeH = blinkNow ? 4 : 35;

  display.fillRoundRect(leftX, eyeY, 42, eyeH, 13, WHITE);
  display.fillRoundRect(rightX, eyeY, 42, eyeH, 13, WHITE);

  if (!blinkNow) {
    int px = 0, py = 0, pr = 7;
    if (mood == 0) px = ((int)(millis() / 900 % 3) - 1) * 3;
    if (mood == 1) py = -3;
    if (mood == 2) py = 3;
    if (mood == 3) pr = 4;
    if (mood == 5) pr = 9;
    if (mood == 7) px = 5;

    display.fillCircle(leftX + 21 + px, eyeY + 17 + py, pr, BLACK);
    display.fillCircle(rightX + 21 + px, eyeY + 17 + py, pr, BLACK);

    if (mood == 2) {
      display.drawLine(10, 13, 51, 21, BLACK);
      display.drawLine(77, 21, 118, 13, BLACK);
    }
    if (mood == 1) {
      display.drawLine(10, 13, 51, 20, BLACK);
      display.drawLine(77, 20, 118, 13, BLACK);
    }
    if (mood == 4) {
      drawHeart(31, 26);
      drawHeart(97, 26);
    }
    if (mood == 6) {
      display.drawLine(32, 44, 32, 50, WHITE);
      display.drawLine(96, 44, 96, 50, WHITE);
    }
    if (mood == 8) {
      display.drawLine(25, 22, 39, 36, WHITE);
      display.drawLine(39, 22, 25, 36, WHITE);
      display.drawLine(91, 22, 105, 36, WHITE);
      display.drawLine(105, 22, 91, 36, WHITE);
    }
    if (mood == 9) {
      display.drawLine(11, 26, 50, 26, BLACK);
      display.drawLine(77, 26, 117, 26, BLACK);
    }
  }

  display.setFont(NULL);
  display.setTextSize(1);
  display.setCursor(2, 56);
  if (alarmEnabled) {
    display.printf("ALA-%02d:%02d", alarmHour, alarmMinute);
  }

  if (timeOK) {
    display.setCursor(91, 56);
    display.printf("%02d/%02d", t.tm_mday, t.tm_mon + 1);
  }
  display.display();
}

// =============== BUTTON ===============
void handleButton() {
  static bool stableState = HIGH;
  static bool previousReading = HIGH;
  static unsigned long debounceTime = 0;
  static unsigned long pressStart = 0;

  bool reading = digitalRead(BUTTON);
  if (reading != previousReading) {
    previousReading = reading;
    debounceTime = millis();
  }

  if (millis() - debounceTime > 35) {
    if (reading != stableState) {
      stableState = reading;
      if (stableState == LOW) {
        pressStart = millis();
      } else {
        unsigned long duration = millis() - pressStart;
        if (duration >= 2000) {
          sleepMode = !sleepMode;
        } else if (duration >= 1000) {
          autoMode = !autoMode;
          lastAuto = millis();
        } else {
          mood = (mood + 1) % 10;
          sleepMode = false;
          autoMode = false;
        }
      }
    }
  }
}

// =============== WEB UI ===============
const char PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head>
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>MIKI DESK PET</title>
<style>
body{margin:0;padding:15px;background:#101827;color:white;font-family:Arial;text-align:center}
.card{max-width:430px;margin:auto;background:#202e42;padding:18px;border-radius:20px}
h2{color:#8cffb5}button{background:#30445d;color:white;border:0;border-radius:10px;padding:13px 5px;margin:4px}
.grid{display:grid;grid-template-columns:1fr 1fr;gap:6px}.grid button{width:100%}
.page{display:none}.page.active{display:block}.tabs{display:grid;grid-template-columns:repeat(3,1fr)}
.tabs button{width:95%}input,select{padding:12px;border-radius:9px;border:0;margin:7px}
hr{border:1px solid #34465b}
</style></head><body><div class="card">
<h2>🐱 MIKI DESK PET</h2><p id="status">Connecting...</p>
<div class="tabs">
<button onclick="openTab('eyes')">Eyes</button><button onclick="openTab('alarm')">Alarm</button>
<button onclick="openTab('clock')">Clock</button><button onclick="openTab('settings')">Settings</button>
<button onclick="openTab('guide')">Button Guide</button><button onclick="cmd('/pet')">Wake Up</button>
</div><hr>
<div id="eyes" class="page active"><h3>Eye Expressions</h3><div class="grid">
<button onclick="setMood(0)">😊 Happy</button><button onclick="setMood(1)">😢 Sad</button>
<button onclick="setMood(2)">😠 Angry</button><button onclick="setMood(3)">😴 Sleepy</button>
<button onclick="setMood(4)">😍 Love</button><button onclick="setMood(5)">😳 Surprise</button>
<button onclick="setMood(6)">😭 Cry</button><button onclick="setMood(7)">🤨 Suspicious</button>
<button onclick="setMood(8)">😵 Dizzy</button><button onclick="setMood(9)">😎 Cool</button>
</div><button onclick="cmd('/next')">NEXT EYES</button><button onclick="cmd('/auto')">AUTO / MANUAL</button></div>
<div id="alarm" class="page"><h3>⏰ MIKI ALARM</h3><p>Alarm Time</p>
<input type="time" id="alarmTime" value="07:00"><p>Alarm Session</p>
<select id="duration"><option value="60">1 Hour</option><option value="120">2 Hours</option></select><br>
<button onclick="setAlarm()">SET ALARM</button><button onclick="cmd('/alarmoff')">TURN OFF</button>
<p id="alarmStatus">Alarm Off</p></div>
<div id="clock" class="page"><h3>🕒 DIGITAL CLOCK</h3><p>Bangladesh Time UTC+6</p><p>Clock is visible with eyes.</p></div>
<div id="settings" class="page"><h3>SETTINGS</h3><p>Brightness</p>
<input type="range" min="10" max="255" value="255" oninput="cmd('/brightness?value='+this.value)">
<br><button onclick="cmd('/sleep')">Sleep</button><button onclick="cmd('/pet')">Wake</button></div>
<div id="guide" class="page"><h3>🔘 BUTTON GUIDE</h3><p>SHORT PRESS: Next Eye</p><p>1 SECOND: Auto / Manual</p><p>2 SECOND: Sleep / Wake</p></div>
</div><script>
async function cmd(url){try{return await fetch(url)}catch(e){document.getElementById('status').innerText='Connection Error'}}
function openTab(id){document.querySelectorAll('.page').forEach(p=>p.classList.remove('active'));document.getElementById(id).classList.add('active')}
function setMood(n){cmd('/set?mood='+n)}
async function setAlarm(){let t=document.getElementById('alarmTime').value,d=document.getElementById('duration').value;if(!t)return;
let r=await cmd('/setalarm?time='+encodeURIComponent(t)+'&duration='+d);
if(r&&r.ok)document.getElementById('alarmStatus').innerText='Alarm set: '+t}
async function updateStatus(){try{let r=await fetch('/status'),d=await r.json();
document.getElementById('status').innerText=d.wifi?(d.phone?'WiFi + Phone Connected':'WiFi Connected'):'WiFi Offline';
document.getElementById('alarmStatus').innerText=d.armed?'Alarm Armed':(d.ringing?'Alarm Ringing':'Alarm Off');
}catch(e){document.getElementById('status').innerText='MIKI Offline'}}
setInterval(()=>fetch('/ping').catch(()=>{}),3000);setInterval(updateStatus,2000);updateStatus();
</script></body></html>
)rawliteral";

// =============== WEB SERVER ROUTES ===============
void setupWeb() {
  server.on("/", []() {
    markPhoneConnected();
    server.send_P(200, "text/html", PAGE);
  });

  server.on("/ping", []() {
    markPhoneConnected();
    server.send(200, "text/plain", "OK");
  });

  server.on("/set", []() {
    if (server.hasArg("mood")) {
      int n = server.arg("mood").toInt();
      if (n >= 0 && n < 10) {
        mood = n;
        autoMode = false;
        sleepMode = false;
      }
    }
    markPhoneConnected();
    server.send(200, "text/plain", "OK");
  });

  server.on("/next", []() {
    mood = (mood + 1) % 10;
    autoMode = false;
    sleepMode = false;
    markPhoneConnected();
    server.send(200, "text/plain", "OK");
  });

  server.on("/auto", []() {
    autoMode = !autoMode;
    lastAuto = millis();
    markPhoneConnected();
    server.send(200, "text/plain", "OK");
  });

  server.on("/pet", []() {
    sleepMode = false;
    markPhoneConnected();
    server.send(200, "text/plain", "OK");
  });

  server.on("/sleep", []() {
    sleepMode = true;
    markPhoneConnected();
    server.send(200, "text/plain", "OK");
  });

  server.on("/setalarm", []() {
    bool valid = false;
    if (server.hasArg("time")) {
      String s = server.arg("time");
      int h, m;
      if (sscanf(s.c_str(), "%d:%d", &h, &m) == 2 &&
          h >= 0 && h <= 23 && m >= 0 && m <= 59) {
        int d = server.hasArg("duration") ? server.arg("duration").toInt() : 60;
        if (d == 60 || d == 120) {
          alarmHour = h;
          alarmMinute = m;
          alarmSessionMinutes = d;
          alarmEnabled = true;
          alarmRinging = false;
          lastAlarmDay = -1;
          digitalWrite(BUZZER, LOW);
          valid = true;
        }
      }
    }
    markPhoneConnected();
    server.send(valid ? 200 : 400, "text/plain", valid ? "ALARM SET" : "INVALID");
  });

  server.on("/alarmoff", []() {
    alarmEnabled = false;
    alarmRinging = false;
    digitalWrite(BUZZER, LOW);
    markPhoneConnected();
    server.send(200, "text/plain", "ALARM OFF");
  });

  server.on("/brightness", []() {
    if (server.hasArg("value")) {
      int b = constrain(server.arg("value").toInt(), 10, 255);
      display.ssd1306_command(0x81);
      display.ssd1306_command(b);
    }
    markPhoneConnected();
    server.send(200, "text/plain", "OK");
  });

  server.on("/status", []() {
    markPhoneConnected();
    bool wifiOK = WiFi.status() == WL_CONNECTED;
    String j = "{";
    j += "\"wifi\":"; j += wifiOK ? "true" : "false";
    j += ",\"phone\":"; j += (phoneConnected && millis() - lastPhoneSeen < 10000UL) ? "true" : "false";
    j += ",\"armed\":"; j += alarmEnabled ? "true" : "false";
    j += ",\"alarm\":"; j += alarmRinging ? "true" : "false";
    j += ",\"timeSynced\":"; j += timeSynced ? "true" : "false";
    j += ",\"mood\":"; j += String(mood);
    j += ",\"auto\":"; j += autoMode ? "true" : "false";
    j += ",\"sleep\":"; j += sleepMode ? "true" : "false";
    j += "}";
    server.send(200, "application/json", j);
  });

  // Dedicated state endpoint for native app live preview.
  server.on("/state", []() {
    markPhoneConnected();
    String j = "{";
    j += "\"mood\":"; j += String(mood);
    j += ",\"auto\":"; j += autoMode ? "true" : "false";
    j += ",\"sleep\":"; j += sleepMode ? "true" : "false";
    j += ",\"alarmEnabled\":"; j += alarmEnabled ? "true" : "false";
    j += ",\"alarmRinging\":"; j += alarmRinging ? "true" : "false";
    j += "}";
    server.send(200, "application/json", j);
  });

  server.begin();
  Serial.println("WEB SERVER STARTED");
}

// =============== SETUP ===============
void setup() {
  Serial.begin(115200);
  pinMode(BUTTON, INPUT_PULLUP);
  pinMode(BUZZER, OUTPUT);
  digitalWrite(BUZZER, LOW);

  Wire.begin(D2, D1);
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED ERROR");
    while (true) delay(100);
  }

  display.clearDisplay();
  display.setTextColor(WHITE);
  display.setTextSize(2);
  display.setCursor(15, 25);
  display.print("MIKI PET");
  display.display();

  WiFi.mode(WIFI_STA);
  WiFi.persistent(false);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);
  Serial.println("CONNECTING WIFI");

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < 20000UL) {
    delay(300);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println();
    Serial.println("WIFI CONNECTED");
    Serial.print("MIKI IP: ");
    Serial.println(WiFi.localIP());
    startTimeSync();
    wasConnected = true;
  } else {
    Serial.println();
    Serial.println("WIFI NOT CONNECTED - retrying in loop");
  }

  setupWeb();
  randomSeed(analogRead(A0));
  nextBlink = millis() + 3000;
  lastAuto = millis();
}

// =============== LOOP ===============
void loop() {
  server.handleClient();

  static unsigned long lastWifiAttempt = 0;
  if (WiFi.status() != WL_CONNECTED && millis() - lastWifiAttempt >= 10000UL) {
    lastWifiAttempt = millis();
    WiFi.begin(ssid, password);
  }

  checkWiFiTime();

  if (phoneConnected && millis() - lastPhoneSeen >= 10000UL)
    phoneConnected = false;

  handleButton();
  checkAlarm();

  unsigned long now = millis();
  if (autoMode && !sleepMode && now - lastAuto >= 5000UL) {
    mood = (mood + 1) % 10;
    lastAuto = now;
  }

  if (!blinkNow && now >= nextBlink) {
    blinkNow = true;
    blinkStart = now;
  }
  if (blinkNow && now - blinkStart >= 130UL) {
    blinkNow = false;
    nextBlink = now + random(2000, 5000);
  }

  if (now - lastDraw >= 80UL) {
    lastDraw = now;
    drawEyes();
  }
}
