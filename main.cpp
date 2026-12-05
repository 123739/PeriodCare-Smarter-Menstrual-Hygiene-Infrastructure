/*
 * PadBox + Smart Dustbin on one ESP32 (PlatformIO / VS Code)  -- v2
 *
 * ---------------- PIN MAP (no overlaps) ----------------
 * HX711 load cell amp:
 *   DT  -> GPIO21,  SCK -> GPIO19,  VCC -> 3V3,  GND -> GND
 *   E+ E- A+ A- are the LOAD CELL terminals on the HX711 board
 *   (they do not go to the ESP32).
 *
 * Dustbin:
 *   Trash sensor  TRIG -> GPIO26, ECHO -> GPIO27 (via 1k/2k divider)
 *   Person sensor TRIG -> GPIO32, ECHO -> GPIO33 (via 1k/2k divider)
 *   Servo signal  -> GPIO18 (servo power from a separate 5V supply, common GND)
 *
 * Everything (pads, weight, bin fill, distances, lid, calibration) is on the
 * dashboard: http://<ip shown in Serial Monitor>  or  http://padbox.local
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WebServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>
#include "HX711.h"

// ---------- USER SETTINGS ----------
const char* WIFI_SSID = "RadheShyam";
const char* WIFI_PASS = "RadheShyam2";

// HX711 pins
#define HX711_DOUT 21
#define HX711_SCK  19

// Dustbin pins
#define TRIG_PIN     26
#define ECHO_PIN     27
#define PERSON_TRIG  32
#define PERSON_ECHO  33
#define SERVO_PIN    18

#define DEBUG_RAW false          // true = print raw counts in Serial Monitor
const float SMOOTHING   = 0.85;  // 0.7 = fast/noisy, 0.9 = slow/steady
const float COUNT_BAND  = 0.65;  // how far past halfway before the count changes
const int   SAMPLES_PER_READING = 8;

// Servo
const int OPEN_ANGLE  = 0;
const int CLOSE_ANGLE = 180;

// Timing (fixed)
const unsigned long SETTLE_TIME     = 700;   // servo reaches closed position, then is switched off
const unsigned long REOPEN_DELAY    = 1000;  // wait after closing before it can open again
const unsigned long PERSON_INTERVAL = 100;
const unsigned long STATUS_INTERVAL = 1000;
const int           CONFIRM_READINGS = 2;
// -----------------------------------

HX711 scale;
WebServer server(80);
Preferences prefs;
Servo servo;

// ---------- PADBOX STATE ----------
// Default for a 5 kg load cell (roughly 400-450 counts per gram with the HX711
// powered from 3.3V). Calibrate from the dashboard to get the exact value.
float calFactor = 430.0;
float padWeight = 8.5;    // grams per pad
int   capacity  = 20;     // pads when full

float weightG = 0;
float lastRaw = 0;        // net counts of the latest reading (for checking the signal)
int   padCount = 0;
float sampleSum = 0;
int   sampleN = 0;

// ---------- DUSTBIN SETTINGS (changeable from dashboard, saved in flash) ----------
float emptyDist  = 25.0;   // trash sensor distance when bin is empty (cm)
float fullDist   = 5.0;    // trash sensor distance when bin is full (cm)
float detectDist = 20.0;   // person detected within this distance (cm)
float openSec    = 3.0;    // lid stays open this many seconds

// ---------- DUSTBIN STATE ----------
enum LidState { LID_CLOSED, LID_OPEN };
LidState lidState = LID_CLOSED;

unsigned long lastPersonCheck = 0;
unsigned long lastStatus      = 0;
unsigned long openedAt        = 0;
unsigned long closedAt        = 0;
unsigned long servoMoveTime   = 0;
unsigned long lidOpenings     = 0;
bool  servoSettling = false;
int   detectCount   = 0;
float binDistance    = -1;
float binFill        = 0;
float personDistance = -1;

bool wifiAnnounced = false;

// Always compare against a fresh millis() so the subtraction can never wrap
unsigned long elapsed(unsigned long since) {
  return millis() - since;
}

// ---------- DASHBOARD PAGE ----------
const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html><html><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>PadBox + Dustbin</title>
<style>
 body{font-family:system-ui,sans-serif;background:#f4f5f7;margin:0;padding:16px;color:#222}
 .wrap{max-width:560px;margin:auto}
 .card{background:#fff;border-radius:14px;padding:18px;margin-bottom:14px;box-shadow:0 1px 4px #0001}
 .big{font-size:72px;font-weight:700;text-align:center;line-height:1}
 .sub{text-align:center;color:#777;margin-top:6px}
 .bar{height:14px;background:#e6e8ec;border-radius:7px;overflow:hidden;margin-top:14px}
 .fill{height:100%;width:0;background:#2e9e5b;transition:width .4s,background .4s}
 .status{text-align:center;margin-top:10px;font-weight:600}
 button{padding:10px 14px;border:0;border-radius:8px;background:#2f6fed;color:#fff;font-size:15px;margin:4px 4px 0 0}
 button.alt{background:#555}
 input{padding:8px;border:1px solid #ccc;border-radius:8px;width:90px;font-size:15px}
 label{display:inline-block;margin:6px 8px 0 0;font-size:14px}
 canvas{width:100%;height:120px}
 h3{margin:0 0 10px}
 .tag{display:inline-block;padding:2px 10px;border-radius:10px;color:#fff;font-size:13px;vertical-align:middle}
</style></head><body><div class="wrap">

 <div class="card">
  <h3>Pads</h3>
  <div class="big" id="count">--</div>
  <div class="sub">pads in box &middot; <span id="weight">--</span> g</div>
  <div class="sub" style="font-size:13px">signal <span id="raw">--</span> counts &middot; factor <span id="factor">--</span></div>
  <div class="bar"><div class="fill" id="fill"></div></div>
  <div class="status" id="status"></div>
 </div>

 <div class="card">
  <h3>Dustbin</h3>
  <div class="big" id="binfill">--</div>
  <div class="sub">full &middot; trash sensor <span id="bindist">--</span></div>
  <div class="bar"><div class="fill" id="binbar"></div></div>
  <div class="status" id="binstatus"></div>
  <div class="sub" style="margin-top:12px">
   Lid <span class="tag" id="lid" style="background:#888">--</span>
   &middot; person <span id="person">--</span>
   &middot; opened <span id="opens">0</span>&times;
  </div>
 </div>

 <div class="card">
  <h3>History</h3>
  <div class="sub" style="text-align:left;margin:0 0 4px">Pads</div>
  <canvas id="chartPad" width="520" height="120"></canvas>
  <div class="sub" style="text-align:left;margin:10px 0 4px">Bin fill %</div>
  <canvas id="chartBin" width="520" height="120"></canvas>
 </div>

 <div class="card">
  <h3>Pad setup</h3>
  <button onclick="tare()">Tare (empty box)</button>
  <div style="margin-top:12px">
   <label>Known weight (g) <input id="cal" type="number" value="500"></label>
   <button class="alt" onclick="calibrate()">Calibrate</button>
  </div>
  <div style="margin-top:12px">
   <label>Pad weight (g) <input id="pad" type="number" step="0.1"></label>
   <label>Capacity <input id="cap" type="number"></label>
   <button class="alt" onclick="saveCfg()">Save</button>
  </div>
  <div class="sub" id="msg"></div>
 </div>

 <div class="card">
  <h3>Dustbin setup</h3>
  <button onclick="binCal('empty')">Set EMPTY now</button>
  <button onclick="binCal('full')">Set FULL now</button>
  <div class="sub" style="text-align:left;font-size:13px;margin-top:8px">
   Empty the bin and press Set EMPTY; fill it to the full mark and press Set FULL.
  </div>
  <div style="margin-top:12px">
   <label>Empty (cm) <input id="be" type="number" step="0.1"></label>
   <label>Full (cm) <input id="bf" type="number" step="0.1"></label>
   <label>Person range (cm) <input id="bd" type="number" step="0.5"></label>
   <label>Lid open time (s) <input id="bo" type="number" step="0.5"></label>
   <button class="alt" onclick="saveBin()">Save</button>
  </div>
  <div class="sub" id="msg2"></div>
 </div>

</div>
<script>
let hPad=[],hBin=[],cfgLoaded=false,low=5;
const $=id=>document.getElementById(id);
async function poll(){
 try{
  const d=await (await fetch('/data')).json();

  $('count').textContent=d.count;
  $('weight').textContent=d.weight.toFixed(1);
  $('raw').textContent=Math.round(d.raw);
  $('factor').textContent=d.factor.toFixed(1);
  const pct=Math.max(0,Math.min(100,100*d.count/d.capacity));
  $('fill').style.width=pct+'%';
  const f=$('fill'),s=$('status');
  if(d.count<=low){f.style.background='#d33';s.textContent='LOW STOCK - refill needed';s.style.color='#d33'}
  else if(pct<40){f.style.background='#e69a00';s.textContent='Getting low';s.style.color='#e69a00'}
  else{f.style.background='#2e9e5b';s.textContent='Stock OK';s.style.color='#2e9e5b'}

  const ok=d.binDistance>=0;
  $('binfill').textContent=ok?d.binFill.toFixed(0)+'%':'--';
  $('bindist').textContent=ok?d.binDistance.toFixed(1)+' cm':'no reading';
  const bb=$('binbar'),bs=$('binstatus');
  bb.style.width=Math.max(0,Math.min(100,d.binFill))+'%';
  if(!ok){bb.style.background='#888';bs.textContent='Trash sensor: no valid reading';bs.style.color='#888'}
  else if(d.binFill>=80){bb.style.background='#d33';bs.textContent='BIN NEEDS SERVICING';bs.style.color='#d33'}
  else if(d.binFill>=50){bb.style.background='#e69a00';bs.textContent='Filling up';bs.style.color='#e69a00'}
  else{bb.style.background='#2e9e5b';bs.textContent='Bin OK';bs.style.color='#2e9e5b'}
  const lid=$('lid');
  lid.textContent=d.lid.toUpperCase();
  lid.style.background=d.lid==='open'?'#2f6fed':'#888';
  $('person').textContent=d.person>=0?d.person.toFixed(1)+' cm':'no reading';
  $('opens').textContent=d.openings;

  if(!cfgLoaded){
   $('pad').value=d.padWeight;$('cap').value=d.capacity;
   $('be').value=d.emptyDist;$('bf').value=d.fullDist;
   $('bd').value=d.detectDist;$('bo').value=d.openSec;
   cfgLoaded=true;
  }
  hPad.push(d.count);if(hPad.length>120)hPad.shift();
  hBin.push(ok?d.binFill:0);if(hBin.length>120)hBin.shift();
  draw('chartPad',hPad,Math.max(10,...hPad),'#2f6fed');
  draw('chartBin',hBin,100,'#2e9e5b');
 }catch(e){$('status').textContent='Disconnected'}
}
function draw(id,arr,max,color){
 const c=$(id),x=c.getContext('2d');x.clearRect(0,0,c.width,c.height);
 if(arr.length<2)return;
 const w=c.width,h=c.height;
 x.strokeStyle=color;x.lineWidth=2;x.beginPath();
 arr.forEach((v,i)=>{const px=i*w/(arr.length-1),py=h-6-(v/max)*(h-12);i?x.lineTo(px,py):x.moveTo(px,py)});
 x.stroke();
}
async function act(url,el){
 $(el).textContent='Working... keep still';
 const r=await fetch(url);$(el).textContent=await r.text();
}
function tare(){act('/tare','msg')}
function calibrate(){act('/calibrate?grams='+$('cal').value,'msg')}
function saveCfg(){act('/settings?pad='+$('pad').value+'&cap='+$('cap').value,'msg');cfgLoaded=false}
function binCal(m){act('/bincal?mode='+m,'msg2');cfgLoaded=false}
function saveBin(){act('/binsettings?empty='+$('be').value+'&full='+$('bf').value+'&det='+$('bd').value+'&open='+$('bo').value,'msg2');cfgLoaded=false}
setInterval(poll,1000);poll();
</script></body></html>
)rawliteral";

// ---------- SERVO HELPERS ----------
void servoOn() {
  if (!servo.attached()) {
    servo.setPeriodHertz(50);
    servo.attach(SERVO_PIN, 500, 2400);
  }
}

void servoOff() {
  if (servo.attached()) {
    servo.detach();
  }
}

void openLid() {
  Serial.println(">>> PERSON DETECTED -> OPENING LID");
  servoOn();
  servo.write(OPEN_ANGLE);
  lidState = LID_OPEN;
  openedAt = millis();
  servoSettling = false;
  lidOpenings++;
}

void closeLid() {
  Serial.println(">>> LID CLOSING");
  servoOn();                       // make sure the servo is powered before the close command
  servo.write(CLOSE_ANGLE);
  lidState = LID_CLOSED;
  closedAt = millis();
  servoMoveTime = closedAt;
  servoSettling = true;            // servo is switched off after SETTLE_TIME so it stops humming
  detectCount = 0;
}

// ---------- DISTANCE ----------
float measureDistance(int trigPin, int echoPin) {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(3);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long duration = pulseIn(echoPin, HIGH, 30000);
  if (duration == 0) {
    return -1;
  }
  return duration * 0.0343 / 2.0;
}

float measureAverage(int trigPin, int echoPin, int samples) {
  float sum = 0;
  int valid = 0;
  for (int i = 0; i < samples; i++) {
    float d = measureDistance(trigPin, echoPin);
    if (d >= 0) {
      sum += d;
      valid++;
    }
    delay(30);
  }
  if (valid == 0) {
    return -1;
  }
  return sum / valid;
}

// ---------- DUSTBIN UPDATE (non-blocking) ----------
void updateDustbin() {

  // Auto close: checked first, with a fresh clock reading
  if (lidState == LID_OPEN && elapsed(openedAt) >= (unsigned long)(openSec * 1000.0)) {
    closeLid();
  }

  // Switch servo off once the lid is closed and settled (stops the humming)
  if (servoSettling && elapsed(servoMoveTime) >= SETTLE_TIME) {
    servoOff();
    servoSettling = false;
  }

  // Person detection (only acts while the lid is closed)
  if (elapsed(lastPersonCheck) >= PERSON_INTERVAL) {
    lastPersonCheck = millis();
    personDistance = measureDistance(PERSON_TRIG, PERSON_ECHO);
    bool personPresent = (personDistance > 0 && personDistance <= detectDist);

    if (lidState == LID_CLOSED && elapsed(closedAt) >= REOPEN_DELAY) {
      if (personPresent) {
        detectCount++;
        if (detectCount >= CONFIRM_READINGS) {
          openLid();
        }
      } else {
        detectCount = 0;
      }
    }
  }

  // Trash level + status line, once per second
  if (elapsed(lastStatus) >= STATUS_INTERVAL) {
    lastStatus = millis();

    delay(40);   // keep the two ultrasonic pings apart
    binDistance = measureAverage(TRIG_PIN, ECHO_PIN, 3);

    if (binDistance >= 0) {
      binFill = (emptyDist - binDistance) / (emptyDist - fullDist) * 100.0;
      binFill = constrain(binFill, 0.0, 100.0);
    }

    Serial.print("Bin: ");
    if (binDistance >= 0) {
      Serial.print(binDistance, 1);
      Serial.print(" cm, ");
      Serial.print(binFill, 0);
      Serial.print("% full");
    } else {
      Serial.print("no valid reading");
    }
    Serial.print(" | Person: ");
    if (personDistance >= 0) {
      Serial.print(personDistance, 1);
      Serial.print(" cm");
    } else {
      Serial.print("no valid reading");
    }
    Serial.print(" | Lid: ");
    Serial.print(lidState == LID_OPEN ? "OPEN" : "CLOSED");
    Serial.print(" | Pads: ");
    Serial.print(padCount);
    Serial.print(" (");
    Serial.print(weightG, 1);
    Serial.println(" g)");

    if (binDistance >= 0 && binFill >= 80.0) {
      Serial.println("ALERT: BIN NEEDS SERVICING!");
    }
  }
}

// ---------- PADBOX UPDATE (non-blocking) ----------
void updateScale() {
  if (!scale.is_ready()) return;

  sampleSum += scale.get_units(1);
  sampleN++;
  if (sampleN < SAMPLES_PER_READING) return;

  float w = sampleSum / sampleN;
  sampleSum = 0;
  sampleN = 0;

  lastRaw = w * calFactor;
  if (DEBUG_RAW) Serial.println(lastRaw);
  if (w < 0) w = 0;

  weightG = SMOOTHING * weightG + (1.0 - SMOOTHING) * w;

  // only change the count when clearly past halfway to the next pad
  float exact = weightG / padWeight;
  if (fabs(exact - padCount) > COUNT_BAND) padCount = (int)round(exact);
}

// ---------- HANDLERS ----------
void handleData() {
  JsonDocument doc;
  doc["weight"] = weightG;
  doc["raw"] = lastRaw;
  doc["count"] = padCount;
  doc["padWeight"] = padWeight;
  doc["capacity"] = capacity;
  doc["factor"] = calFactor;
  doc["binDistance"] = binDistance;
  doc["binFill"] = binFill;
  doc["person"] = personDistance;
  doc["lid"] = (lidState == LID_OPEN) ? "open" : "closed";
  doc["openings"] = lidOpenings;
  doc["emptyDist"] = emptyDist;
  doc["fullDist"] = fullDist;
  doc["detectDist"] = detectDist;
  doc["openSec"] = openSec;
  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

void handleTare() {
  delay(1500);                 // let the platform settle after the button press
  scale.tare(30);
  weightG = 0;
  lastRaw = 0;
  padCount = 0;
  sampleSum = 0;
  sampleN = 0;
  server.send(200, "text/plain", "Tare done. Box is now zero.");
}

void handleCalibrate() {
  float grams = server.arg("grams").toFloat();
  if (grams <= 0) { server.send(400, "text/plain", "Enter a valid weight."); return; }

  delay(3000);                 // wait for the weight to settle before measuring
  scale.set_scale(1.0);
  float raw = scale.get_value(40);
  float newFactor = raw / grams;

  sampleSum = 0;
  sampleN = 0;

  if (fabs(newFactor) < 1.0) {       // reject a bad calibration, keep the old one
    scale.set_scale(calFactor);
    server.send(400, "text/plain",
      "Signal too small (" + String(raw, 0) + " counts). Is the weight on the platform and the box tared empty?");
    return;
  }

  calFactor = newFactor;
  scale.set_scale(calFactor);
  prefs.putFloat("factor5kg", calFactor);
  server.send(200, "text/plain",
    "Calibrated. Factor = " + String(calFactor, 2) + " (raw " + String(raw, 0) + ")");
}

void handleSettings() {
  float p = server.arg("pad").toFloat();
  int c = server.arg("cap").toInt();
  if (p > 0) { padWeight = p; prefs.putFloat("pad", p); }
  if (c > 0) { capacity = c;  prefs.putInt("cap", c); }
  server.send(200, "text/plain", "Saved.");
}

void handleBinCal() {
  String mode = server.arg("mode");
  if (binDistance < 0) {
    server.send(400, "text/plain", "No valid trash sensor reading right now. Check its wiring.");
    return;
  }
  if (mode == "empty") {
    emptyDist = binDistance;
    prefs.putFloat("binE", emptyDist);
    server.send(200, "text/plain", "Empty distance set to " + String(emptyDist, 1) + " cm.");
  } else if (mode == "full") {
    fullDist = binDistance;
    prefs.putFloat("binF", fullDist);
    server.send(200, "text/plain", "Full distance set to " + String(fullDist, 1) + " cm.");
  } else {
    server.send(400, "text/plain", "Unknown mode.");
  }
}

void handleBinSettings() {
  float e = server.arg("empty").toFloat();
  float f = server.arg("full").toFloat();
  float d = server.arg("det").toFloat();
  float o = server.arg("open").toFloat();

  if (e <= 0 || f <= 0 || e <= f) {
    server.send(400, "text/plain", "Empty distance must be larger than full distance.");
    return;
  }
  if (d <= 0 || o <= 0) {
    server.send(400, "text/plain", "Person range and open time must be above zero.");
    return;
  }
  emptyDist = e;  prefs.putFloat("binE", e);
  fullDist = f;   prefs.putFloat("binF", f);
  detectDist = d; prefs.putFloat("binDet", d);
  openSec = o;    prefs.putFloat("binOpen", o);
  server.send(200, "text/plain", "Dustbin settings saved.");
}

// ---------- WIFI WATCH (dustbin keeps working even without WiFi) ----------
void checkWiFi() {
  if (WiFi.status() == WL_CONNECTED && !wifiAnnounced) {
    wifiAnnounced = true;
    Serial.print("Dashboard: http://");
    Serial.println(WiFi.localIP());
    if (MDNS.begin("padbox")) Serial.println("Also: http://padbox.local");
  } else if (WiFi.status() != WL_CONNECTED) {
    wifiAnnounced = false;
  }
}

// ---------- SETUP / LOOP ----------
void setup() {
  Serial.begin(115200);

  // Dustbin pins
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(PERSON_TRIG, OUTPUT);
  pinMode(PERSON_ECHO, INPUT);
  digitalWrite(TRIG_PIN, LOW);
  digitalWrite(PERSON_TRIG, LOW);

  // Close the lid, then switch the servo off
  ESP32PWM::allocateTimer(0);
  servoOn();
  servo.write(CLOSE_ANGLE);
  delay(SETTLE_TIME);
  servoOff();

  // Saved settings. The load cell factor uses a new key ("factor5kg"), so the
  // old calibration from the previous load cell is ignored.
  prefs.begin("padbox", false);
  calFactor  = prefs.getFloat("factor5kg", calFactor);
  padWeight  = prefs.getFloat("pad", padWeight);
  capacity   = prefs.getInt("cap", capacity);
  emptyDist  = prefs.getFloat("binE", emptyDist);
  fullDist   = prefs.getFloat("binF", fullDist);
  detectDist = prefs.getFloat("binDet", detectDist);
  openSec    = prefs.getFloat("binOpen", openSec);

  scale.begin(HX711_DOUT, HX711_SCK);
  scale.set_scale(calFactor);
  Serial.println("Place EMPTY box on platform...");
  delay(3000);
  scale.tare(30);

  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting");
  unsigned long wifiStart = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - wifiStart < 20000) {
    delay(400);
    Serial.print(".");
  }
  Serial.println();
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi not connected yet. Dustbin keeps running; it will keep trying.");
  }

  server.on("/", []() { server.send_P(200, "text/html", INDEX_HTML); });
  server.on("/data", handleData);
  server.on("/tare", handleTare);
  server.on("/calibrate", handleCalibrate);
  server.on("/settings", handleSettings);
  server.on("/bincal", handleBinCal);
  server.on("/binsettings", handleBinSettings);
  server.begin();

  Serial.println("SMART DUSTBIN + PADBOX STARTED");
}

void loop() {
  server.handleClient();
  checkWiFi();
  updateScale();
  updateDustbin();
}