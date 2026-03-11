#include <WiFi.h>
#include <WebServer.h>
#include "DHT.h"
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <ESP32Servo.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

// ---------------- CONFIG ----------------
#define DHTTYPE DHT11

#define FLAME A0
#define LIGHT A1
#define WATER A2
#define DHTPIN 2

#define FAN 4
#define SOUND 6

#define RED_LED 13
#define WHITE_LED 7

#define RED_SWITCH 3
#define GREEN_SWITCH 5

#define SERVO_DOOR 9
#define SERVO_WINDOW 10


// ---------------- OBJECTS ----------------
DHT dht(DHTPIN, DHTTYPE);
LiquidCrystal_I2C lcd(0x27, 16, 2);
WebServer server(80);
Servo window;
Servo door;

// ---------------- WIFI ----------------
const char* ssid     = "AnaOglinda";
const char* password = "87654321";

// ---------------- STATE ----------------
bool fan_on = false;
bool red_led_on = false;
bool white_led_on = false;
bool window_on = false;
bool door_on = false;

bool manual_control_fan = false;
bool manual_control_white_led = false;
bool manual_control_red_led = false;
bool manual_control_window = false;
bool manual_control_door = false;

float temp = NAN;
float hum  = NAN;
unsigned long lastDHT = 0;
unsigned long lastRead = 0;
const int interval = 2000; // Read every 2 sec

String currentLCDLine0 = "";
String currentLCDLine1 = "";
unsigned long lastLCDUpdate = 0;

int water_level = analogRead(WATER);
int light_level = analogRead(LIGHT);
int flame_level = analogRead(FLAME);
int sound_state = digitalRead(SOUND);
unsigned long lastSensorRead = 0;

const String correctPassword = "GGRG";
String enteredPassword = "";
bool lastGreen = HIGH;
bool lastRed   = HIGH;

// -------------------------------- WEB --------------------------------

void handleRoot() {
  server.setContentLength(CONTENT_LENGTH_UNKNOWN);
  server.send(200, "text/html", "");

  server.sendContent(R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<title>Smart Home</title>
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<style>
body { font-family: Arial; margin:10px; background:#fff; color:#000; transition: background 0.3s, color 0.3s; }
body.dark-mode { background:#121212; color:#eee; }

.tab { overflow:hidden; border-bottom:1px solid #ccc; }
.tab button {
  background:#eee; border:none; padding:10px 20px; cursor:pointer; transition:0.3s;
}
.tab button.active { background:#ccc; }

body.dark-mode .tab button { background:#333; color:#eee; }
body.dark-mode .tab button.active { background:#555; }

.tabcontent { display:none; padding-top:20px; opacity:0; transition: opacity 0.3s ease; }
.tabcontent.show { display:block; opacity:1; }

button { margin:5px; padding:10px; min-width:80px; }

.status { font-weight:bold; }
.status.on { color:green; }
.status.off { color:red; }

/* Button colors */
button.active-auto { background-color: #2196F3 !important; color: white; }   /* Blue */
button.active-on { background-color: #4CAF50 !important; color: white; } /* Green */
button.active-off { background-color: #f44336 !important; color: white; }  /* Red */

.switch {
  position: relative;
  display: inline-block;
  width: 50px;
  height: 24px;
  vertical-align: middle;
}
.switch input { display:none; }
.slider {
  position: absolute;
  cursor: pointer;
  top:0; left:0; right:0; bottom:0;
  background-color:#ccc;
  transition:0.4s;
  border-radius: 24px;
}
.slider:before {
  position:absolute;
  content:"";
  height:18px;
  width:18px;
  left:3px;
  bottom:3px;
  background-color:white;
  transition:0.4s;
  border-radius:50%;
}
input:checked + .slider { background-color:#2196F3; }
input:checked + .slider:before { transform: translateX(26px); }

.card {
  background: #f5f5f5;
  border-radius: 8px;
  padding: 15px;
  margin: 10px 0;
  box-shadow: 0 2px 4px rgba(0,0,0,0.1);
}
body.dark-mode .card { background: #1e1e1e; }

</style>
</head>
<body>

<h2>🏠 Smart Home Control</h2>

<div class="tab">
  <button class="tablinks" onclick="openTab(event,'dashboard')" id="defaultOpen">Dashboard</button>
  <button class="tablinks" onclick="openTab(event,'devices')">Device Control</button>
  <button class="tablinks" onclick="openTab(event,'logs')">Sensor Readings</button>
  <button class="tablinks" onclick="openTab(event,'settings')">Settings</button>
</div>

<div id="dashboard" class="tabcontent">
  <div class="card">
    <h3>💡 Lights</h3>
    <p>Inside light (Red): <span id="red" class="status">--</span></p>
    <p>Outside light (White): <span id="white" class="status">--</span></p>
  </div>

  <div class="card">
    <h3>🌡️ Environment</h3>
    <p>Temperature: <span id="temp">--</span> °C</p>
    <p>Humidity: <span id="hum">--</span> %</p>
  </div>

  <div class="card">
    <h3>💨 Ventilation</h3>
    <p>Fan: <span id="fan" class="status">--</span></p>
  </div>

  <div class="card">
    <h3>🔒 Security</h3>
    <p>Window: <span id="window" class="status">--</span></p>
    <p>Entrance door: <span id="door" class="status">--</span></p>
  </div>
</div>

<div id="devices" class="tabcontent">
  <div class="card">
    <h3>💡 Inside light (Red)</h3>
    <button onclick="sendCmd('/red_led_on')">ON</button>
    <button onclick="sendCmd('/red_led_off')">OFF</button>
    <button onclick="sendCmd('/red_led_auto')">AUTO</button>
  </div>

  <div class="card">
    <h3>💡 Outside light (White)</h3>
    <button onclick="sendCmd('/white_led_on')">ON</button>
    <button onclick="sendCmd('/white_led_off')">OFF</button>
    <button onclick="sendCmd('/auto_white_led')">AUTO</button>
  </div>

  <div class="card">
    <h3>💨 Fan Control</h3>
    <button onclick="sendCmd('/fan_on')">ON</button>
    <button onclick="sendCmd('/fan_off')">OFF</button>
    <button onclick="sendCmd('/auto_fan')">AUTO</button>
  </div>

  <div class="card">
    <h3>🪟 Window</h3>
    <button onclick="sendCmd('/window_on')">OPEN</button>
    <button onclick="sendCmd('/window_off')">CLOSE</button>
    <button onclick="sendCmd('/auto_window')">AUTO</button>
  </div>

  <div class="card">
    <h3>🚪 Door</h3>
    <button onclick="sendCmd('/door_on')">UNLOCK</button>
    <button onclick="sendCmd('/door_off')">LOCK</button>
    <button onclick="sendCmd('/door_lock')">AUTO</button>
  </div>
</div>

<div id="logs" class="tabcontent">
  <div class="card">
    <h3>📊 Sensor Readings</h3>
    <p>Light Level: <span id="light_log">--</span></p>
    <p>Water Level: <span id="water_log">--</span></p>
    <p>Flame Level: <span id="flame_log">--</span></p>
    <p><small>Last updated: <span id="log_time">--</span></small></p>
  </div>
</div>

<div id="settings" class="tabcontent">
  <div class="card">
    <h3>🌙 Dark Mode</h3>
    <label class="switch">
      <input type="checkbox" id="darkToggle">
      <span class="slider"></span>
    </label>
    <span id="darkStatus">OFF</span>
  </div>
</div>

<script>
function openTab(evt, name){
  const tabcontent = document.getElementsByClassName("tabcontent");
  for(let i=0; i<tabcontent.length; i++){
    tabcontent[i].classList.remove("show");
  }
  const tablinks = document.getElementsByClassName("tablinks");
  for(let i=0; i<tablinks.length; i++){
    tablinks[i].classList.remove("active");
  }
  document.getElementById(name).classList.add("show");
  evt.currentTarget.classList.add("active");
  localStorage.setItem("lastTab", name);
}

function sendCmd(url){ 
  fetch(url)
    .then(response => {
      if(response.ok) fetchStatus();
    })
    .catch(err => console.error('Command failed:', err));
}

function fetchStatus(){
  fetch('/status')
    .then(r=>r.json())
    .then(d=>{
      document.getElementById('temp').innerText = d.temp;
      document.getElementById('hum').innerText  = d.hum;

      updateStatus('fan', d.fan);
      updateStatus('red', d.red_led);
      updateStatus('white', d.white_led);
      updateStatus('window', d.window);
      updateStatus('door', d.door);

      //Update button colors
      updateButtonColors('fan', d.fan, d.fan_auto);
      updateButtonColors('red_led', d.red_led, d.red_led_auto);
      updateButtonColors('white_led', d.white_led, d.white_led_auto);
      updateButtonColors('window', d.window, d.window_auto);
      updateButtonColors('door', d.door, d.door_lock);

      // Update sensor logs
      document.getElementById('water_log').innerText = d.water;
      document.getElementById('light_log').innerText = d.light;
      document.getElementById('flame_log').innerText = d.flame;
      document.getElementById('log_time').innerText = new Date().toLocaleTimeString();
    })
    .catch(err => console.error('Status fetch failed:', err));
}

function updateStatus(id, state) {
  const el = document.getElementById(id);
  el.innerText = state ? "ON" : "OFF";
  el.className = "status " + (state ? "on" : "off");
}

// Dark Mode Toggle
const darkToggle = document.getElementById("darkToggle");
const darkStatus = document.getElementById("darkStatus");

darkToggle.addEventListener("change", ()=>{
  document.body.classList.toggle("dark-mode", darkToggle.checked);
  darkStatus.innerText = darkToggle.checked ? "ON" : "OFF";
  localStorage.setItem("darkMode", darkToggle.checked ? "on" : "off");
});

document.addEventListener("DOMContentLoaded", function(){
    // Restore dark mode
    if(localStorage.getItem("darkMode")==="on"){
        darkToggle.checked = true;
        darkStatus.innerText = "ON";
        document.body.classList.add("dark-mode");
    } else {
        darkStatus.innerText = "OFF";
    }

    // Restore last tab
    let lastTab = localStorage.getItem("lastTab") || "dashboard";
    let tabBtn = document.querySelector(".tablinks[onclick*='"+lastTab+"']");
    if(tabBtn) openTab({currentTarget: tabBtn}, lastTab);

    fetchStatus();
    setInterval(fetchStatus, 2000);
});

function updateButtonColors(device, isOn, isAuto) {
  const buttons = document.querySelectorAll("button");
  buttons.forEach(btn => {
    const cmd = btn.getAttribute("onclick");
    if(!cmd || !cmd.includes(device)) return;

    btn.classList.remove("active-auto", "active-on", "active-off");

    if(isAuto && (cmd.includes('auto') || cmd.includes('door_lock'))) {
        btn.classList.add("active-auto");
    } else if(!isAuto) {
        // Dacă e pe manual: ON (Unlock) = Albastru, OFF (Lock) = Roșu
        if(isOn && (cmd.includes('_on') || cmd.includes('unlock'))) {
            btn.classList.add("active-on");
        } else if(!isOn && (cmd.includes('_off') || cmd.includes('door_off'))) {
            btn.classList.add("active-off");
        }
    }
  });
}

</script>

</body>
</html>
)rawliteral");
}

void handleStatus() {
  String json = "{";
    json += "\"temp\":" + String(temp,1) + ",";
    json += "\"hum\":" + String(hum,1) + ",";
    json += "\"fan\":" + String(fan_on ? "true" : "false") + ",";
    json += "\"fan_auto\":" + String(!manual_control_fan ? "true" : "false") + ","; // ADAUGAT
    json += "\"red_led\":" + String(red_led_on ? "true" : "false") + ",";
    json += "\"red_led_auto\":" + String(!manual_control_red_led ? "true" : "false") + ","; // ADAUGAT
    json += "\"white_led\":" + String(white_led_on ? "true" : "false") + ",";
    json += "\"white_led_auto\":" + String(!manual_control_white_led ? "true" : "false") + ","; // ADAUGAT
    json += "\"window\":" + String(window_on ? "true" : "false") + ",";
    json += "\"window_auto\":" + String(!manual_control_window ? "true" : "false") + ","; // ADAUGAT
    json += "\"door\":" + String(door_on ? "true" : "false") + ",";
    json += "\"water\":" + String(water_level) + ",";
    json += "\"door_lock\":" + String(!manual_control_door ? "true" : "false") + ","; // ADAUGAT
    json += "\"light\":" + String(light_level) + ",";
    json += "\"flame\":" + String(flame_level);
    json += "}";
  server.send(200, "application/json", json);
}

// ---------------- BUTTON HANDLRES ----------------
void handleFanOn() {
  manual_control_fan = true;
  analogWrite(FAN, 120);
  fan_on = true;
  server.send(200);
}

void handleFanOff() {
  manual_control_fan = true;
  analogWrite(FAN, 0);
  fan_on = false;
  server.send(200);
}

void handleFanAuto() {
  manual_control_fan = false;
  server.send(200);
}

void handleRedLedOn() {
  manual_control_red_led = true;
  digitalWrite(RED_LED, HIGH);
  red_led_on = true;
  server.send(200);
}

void handleRedLedOff() {
  manual_control_red_led = true;
  digitalWrite(RED_LED, LOW);
  red_led_on = false;
  server.send(200);
}

void handleRedLedAuto() {
  manual_control_red_led = false;
  server.send(200);
}

void handleWhiteLedOn() {
  manual_control_white_led = true;
  digitalWrite(WHITE_LED, HIGH);
  white_led_on = true;
  server.send(200);
}

void handleWhiteLedOff() {
  manual_control_white_led = true;
  digitalWrite(WHITE_LED, LOW);
  white_led_on = false;
  server.send(200);
}

void handleWhiteLedAuto() {
  manual_control_white_led = false;
  server.send(200);
}

void handleWindowOn() {
  manual_control_window = true;
  window.write(0);
  window_on = true;
  server.send(200);
}

void handleWindowOff() {
  manual_control_window = true;
  window.write(90);
  window_on = false;
  server.send(200);
}

void handleWindowAuto() {
  manual_control_window = false;
  server.send(200);
}

void handleDoorOn() {
  manual_control_door = true;
  door.write(180);
  door_on = true;
  server.send(200);
}

void handleDoorOff() {
  manual_control_door = true;
  door.write(90);
  door_on = false;
  server.send(200);
}

void handleDoorLock() {
  manual_control_door = false;
  door.write(90);
  door_on = false;
  server.send(200);
}

void setup() {
  pinMode(FAN, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  pinMode(WHITE_LED, OUTPUT);
  
  pinMode(WATER, INPUT);
  pinMode(SOUND, INPUT);

  pinMode(GREEN_SWITCH, INPUT_PULLUP);
  pinMode(RED_SWITCH, INPUT_PULLUP);

  window.attach(SERVO_WINDOW); 
  door.attach(SERVO_DOOR);
  door.write(90);

  Serial.begin(115200);
  analogSetAttenuation(ADC_11db);

  lcd.init();
  lcd.backlight();
  dht.begin();

  WiFi.begin(ssid, password);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(5000);
    Serial.print(".");
  }
  Serial.println("\nConnected! IP: " + WiFi.localIP().toString());
  Serial.println("System Ready. Enter door pass.:");

  server.on("/", handleRoot);
  server.on("/status", handleStatus);

  server.on("/fan_on", handleFanOn);
  server.on("/fan_off", handleFanOff);
  server.on("/auto_fan", handleFanAuto);

  server.on("/red_led_on", handleRedLedOn);
  server.on("/red_led_off", handleRedLedOff);
  server.on("/red_led_auto", handleRedLedAuto);

  server.on("/white_led_on", handleWhiteLedOn);
  server.on("/white_led_off", handleWhiteLedOff);
  server.on("/auto_white_led", handleWhiteLedAuto);

  server.on("/window_on", handleWindowOn);
  server.on("/window_off", handleWindowOff);
  server.on("/auto_window", handleWindowAuto);

  server.on("/door_on", handleDoorOn);
  server.on("/door_off", handleDoorOff);
  server.on("/door_lock", handleDoorLock);

  server.begin();
}

// Helper function to update LCD only when content changes
void updateLCD(String line0, String line1) {
  if (line0 != currentLCDLine0) {
    lcd.setCursor(0, 0);
    lcd.print("                "); // Clear line
    lcd.setCursor(0, 0);
    lcd.print(line0);
    currentLCDLine0 = line0;
  }
  if (line1 != currentLCDLine1) {
    lcd.setCursor(0, 1);
    lcd.print("                "); // Clear line
    lcd.setCursor(0, 1);
    lcd.print(line1);
    currentLCDLine1 = line1;
  }
}


void loop() {
  server.handleClient();

  //AUTO RED LED
  if (!manual_control_red_led) {
  if (sound_state == HIGH) {
    digitalWrite(RED_LED, HIGH);
    sendAlert("⚠️ ALERT: NOISE DETECTED!");
    red_led_on = true;
  } else {
    digitalWrite(RED_LED, LOW);
    red_led_on = false;
  }
  }
  //AUTO WHITE LED
  if (!manual_control_white_led) {
    if (light_level > 2500) {     // light_level MARE = întuneric, aprinde LED-ul
      digitalWrite(WHITE_LED, HIGH);
      white_led_on = true;
    } else {
      digitalWrite(WHITE_LED, LOW);
      white_led_on = false;
    }
  }

  if (millis() - lastDHT > 5000) {
    lastDHT = millis();
    float t = dht.readTemperature();
    float h = dht.readHumidity();
    if (!isnan(t) && !isnan(h)) {
      temp = t;
      hum  = h;
    }
  }

//AUTO FAN

  if (!manual_control_fan && !isnan(temp)) {
    if (temp > 30 || flame_level < 900) {
      analogWrite(FAN, 120);
      fan_on = true;
    } else {
      analogWrite(FAN, 0);
      fan_on = false;
    }
  } else if (manual_control_fan && !fan_on){
      if (flame_level < 900){
        sendAlert("⚠️ ALERT: FIRE DETECTED!");
        analogWrite(FAN, 120);
        fan_on = true;
      }
  }

  //AUTO WINDOW
  if (!manual_control_window){
     if (water_level >= 800){
      window.write(90);
      window_on = false;
      } else {
        window.write (0);
        window_on = true;
        }
    } else if (manual_control_window && window_on){
        if (water_level >= 800){
          sendAlert("⚠️ ALERT: RAIN DETECTED!");
          window.write(90);
          window_on = false;
      }
  }

//AUTO - PASSWORD DOOR LOCKING
  if (!manual_control_door){
    bool green = digitalRead(GREEN_SWITCH);
    bool red   = digitalRead(RED_SWITCH);

    if (green == LOW && lastGreen == HIGH) handleInput('G');
    if (red   == LOW && lastRed   == HIGH) handleInput('R');

    lastGreen = green;
    lastRed   = red;

    if (currentLCDLine0 != "Enter door pass.:") {
      updateLCD("Enter door pass.:", "");
    }
  } else {
    // Manual mode - show temperature and humidity
    if (millis() - lastLCDUpdate > 1000) {
      lastLCDUpdate = millis();
      String tempLine = "T:" + String(temp, 1) + "C H:" + String(hum, 1) + "%";
      updateLCD("Manual Mode", tempLine);
    }
  }

  
  // Read all sensors every 2 seconds
  if (millis() - lastSensorRead >= interval) {
    lastSensorRead = millis();
    water_level = analogRead(WATER);
    light_level = analogRead(LIGHT);
    flame_level = analogRead(FLAME);
    sound_state = digitalRead(SOUND);
    
    Serial.print("Water: ");
    Serial.print(water_level);
    Serial.print(" | Light: ");
    Serial.print(light_level);
    Serial.print(" | Flame: ");
    Serial.print(flame_level);
    Serial.print(" | Sound: ");
    Serial.println(sound_state);
  }
      
}

  void handleInput(char key) {
    enteredPassword += key;
    String maskLine = "";
    for(int i = 0; i < enteredPassword.length(); i++){
      maskLine += "*";
    }
    updateLCD("Enter door pass.:", maskLine);

    if (enteredPassword.length() == correctPassword.length()) {
      if (enteredPassword == correctPassword) {
        unlockDoor();
        resetInput();
        } else {
          door_on = false;
          lcd.clear();
          lcd.print("Wrong password!");
          door_on = false;
          delay(2000);
          resetInput();
        }
      }
  }

void unlockDoor() {
  lcd.clear();
  lcd.print("ACCESS GRANTED!");

  door.write(180);
  door_on = true;

  // Wait 5 seconds while door is open (status shows ON on web)
  unsigned long startTime = millis();
  while (millis() - startTime < 5000) {
    server.handleClient();  // Keep handling web requests so status updates
    delay(10);
  } 

  lcd.clear(); 
  lcd.print("Locking door...");
  delay(1000);

  door.write(90); 
  door_on = false;
}

void resetInput() {
  enteredPassword = "";
  currentLCDLine0 = "";  // LCD refresh
  currentLCDLine1 = "";
}

void sendAlert(String alert) {
  HTTPClient http;
  http.begin("http://ntfy.sh/SmartHome_Alerts");
  http.POST(alert); 
  http.end();
}

