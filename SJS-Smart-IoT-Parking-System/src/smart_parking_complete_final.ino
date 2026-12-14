#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>
#include <SPI.h>
#include <MFRC522.h>
#include <DHT.h>

#include "secrets.h"
WebServer server(80);

Servo gateServo;
int centerPos = 100;
int entryPos  = 146;
int exitPos   = 45;

int entryIR = 14;
int exitIR  = 27;
int P1 = 32, P2 = 33, N1 = 25, N2 = 26;

DHT dht(4, DHT11);
int flamePin = 15;
MFRC522 rfid(5, 22);

bool card1State = false, card2State = false, rfidLock = false;
bool slotActive[4] = {false, false, false, false};
unsigned long slotStart[4] = {0, 0, 0, 0};
float slotTime[4] = {0, 0, 0, 0};
float slotAmount[4] = {0, 0, 0, 0};
String message = "SYSTEM READY";
bool entryLock = false, exitLock = false;
int selectedSlot = -1;

bool exitIRDetected = false;
bool emergencyMode = false;
String emergencyMsg = "";

static bool bootComplete = false;
unsigned long bootTime = 0;

String getUID() {
  if (!rfid.PICC_IsNewCardPresent()) return "";
  if (!rfid.PICC_ReadCardSerial()) return "";
  String uid = "";
  for (byte i = 0; i < rfid.uid.size; i++) {
    if (rfid.uid.uidByte[i] < 0x10) uid += "0";
    uid += String(rfid.uid.uidByte[i], HEX);
  }
  uid.toUpperCase();
  Serial.println("RFID: " + uid);
  rfid.PICC_HaltA();
  return uid;
}

void smoothMove(int fromPos, int toPos) {
  int stepDelay = 15;
  int stepSize  = 2;
  if (fromPos < toPos) {
    for (int pos = fromPos; pos <= toPos; pos += stepSize) {
      gateServo.write(pos);
      delay(stepDelay);
    }
  } else {
    for (int pos = fromPos; pos >= toPos; pos -= stepSize) {
      gateServo.write(pos);
      delay(stepDelay);
    }
  }
  gateServo.write(toPos);
}

void openEntry() {
  smoothMove(centerPos, entryPos);
  delay(800);
  smoothMove(entryPos, centerPos);
}

void openExit() {
  smoothMove(centerPos, exitPos);
  delay(800);
  smoothMove(exitPos, centerPos);
}

void keepExitOpen() {
  gateServo.write(exitPos);
}

void handleConfirm() {
  if (emergencyMode) {
    server.send(200, "text/plain", "Emergency Mode Active");
    return;
  }
  if (selectedSlot == 2) {
    openExit();
    message = "N1 Paid - Exit Open";
    slotAmount[2] = 0;
    selectedSlot = -1;
  } else if (selectedSlot == 3) {
    openExit();
    message = "N2 Paid - Exit Open";
    slotAmount[3] = 0;
    selectedSlot = -1;
  }
  server.send(200, "text/plain", "OK");
}

void handleSlotSelect() {
  if (!server.hasArg("slot")) {
    server.send(400, "text/plain", "Error");
    return;
  }
  selectedSlot = server.arg("slot").toInt();
  server.send(200, "text/plain", "OK");
}

void handleReset() {
  emergencyMode = false;
  emergencyMsg = "";
  message = "SYSTEM RESET";
  gateServo.write(centerPos);
  server.send(200, "text/plain", "Reset OK");
}

void handleData() {
  float temp = dht.readTemperature();
  float hum  = dht.readHumidity();
  if (isnan(temp)) temp = 0;
  if (isnan(hum))  hum  = 0;

  bool flameDetected = digitalRead(flamePin) == LOW;
  bool tempHigh = temp > 35;

  if (flameDetected && !emergencyMode) {
    emergencyMode = true;
    emergencyMsg = "FIRE DETECTED - EMERGENCY!";
    keepExitOpen();
    message = emergencyMsg;
  }

  if (tempHigh && !emergencyMode) {
    emergencyMode = true;
    emergencyMsg = "TEMPERATURE CRITICAL - " + String((int)temp) + "C";
    keepExitOpen();
    message = emergencyMsg;
  }

  String json = "{";
  json += "\"temp\":"           + String(temp)                              + ",";
  json += "\"hum\":"            + String(hum)                               + ",";
  json += "\"flame\":\""        + String(flameDetected ? "FIRE" : "SAFE")  + "\",";
  json += "\"msg\":\""          + message                                   + "\",";
  json += "\"selected\":"       + String(selectedSlot)                      + ",";
  json += "\"emergency\":"      + String(emergencyMode ? "1" : "0")         + ",";
  json += "\"emergencyMsg\":\"" + emergencyMsg                              + "\",";
  json += "\"exitDetected\":"   + String(exitIRDetected ? "1" : "0")        + ",";
  json += "\"p1\":\""           + String(digitalRead(P1)==LOW?"BUSY":"FREE") + "\",";
  json += "\"p2\":\""           + String(digitalRead(P2)==LOW?"BUSY":"FREE") + "\",";
  json += "\"n1\":\""           + String(digitalRead(N1)==LOW?"BUSY":"FREE") + "\",";
  json += "\"n2\":\""           + String(digitalRead(N2)==LOW?"BUSY":"FREE") + "\",";
  json += "\"a2\":"             + String((int)slotAmount[2])                + ",";
  json += "\"a3\":"             + String((int)slotAmount[3]);
  json += "}";
  server.send(200, "application/json", json);
}

String getHTML() {
return R"rawliteral(
<!DOCTYPE html>
<html>
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Smart Parking</title>
<style>
* { margin: 0; padding: 0; box-sizing: border-box; }
body { background: linear-gradient(135deg, #667eea 0%, #764ba2 100%); color: white; font-family: Arial; padding: 10px; }
.container { max-width: 480px; margin: 0 auto; }
h1 { text-align: center; font-size: 22px; margin: 12px 0; }
.stats { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin-bottom: 12px; }
.stat { background: rgba(255,255,255,0.1); padding: 10px; border-radius: 8px; text-align: center; }
.stat-label { font-size: 10px; opacity: 0.8; }
.stat-val { font-size: 18px; font-weight: bold; margin-top: 3px; }
.msg { background: rgba(255,215,0,0.2); border: 2px solid #ffd700; border-radius: 8px; padding: 10px; margin: 10px 0; color: #ffd700; text-align: center; min-height: 35px; display: flex; align-items: center; justify-content: center; font-size: 13px; }
.emergency-popup { display: none; position: fixed; top: 0; left: 0; right: 0; bottom: 0; background: rgba(0,0,0,0.85); z-index: 999; justify-content: center; align-items: center; }
.emergency-popup.show { display: flex; }
.emergency-box { background: linear-gradient(135deg, #ef4444, #b91c1c); border-radius: 15px; padding: 30px; text-align: center; max-width: 380px; margin: 20px; }
.emergency-box h2 { font-size: 22px; margin-bottom: 12px; animation: blink 0.5s infinite; }
.emergency-box p { font-size: 14px; margin-bottom: 20px; }
.reset-btn { background: #ffd700; color: #000; border: none; padding: 14px 35px; border-radius: 8px; font-size: 15px; font-weight: bold; cursor: pointer; }
@keyframes blink { 0%,50%{opacity:1} 51%,100%{opacity:0.3} }
.slots { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin: 8px 0 12px; }
.slot { padding: 12px; border-radius: 8px; text-align: center; cursor: pointer; color: white; font-weight: bold; border: 2px solid transparent; transition: 0.2s; }
.busy { background: linear-gradient(135deg, #ef4444, #b91c1c); }
.free { background: linear-gradient(135deg, #10b981, #059669); }
.slot.selected { border-color: #ffd700; box-shadow: 0 0 10px #ffd700; }
.slot-name { font-size: 15px; margin-bottom: 3px; }
.slot-status { font-size: 11px; opacity: 0.9; }
.exit-alert { background: rgba(255,100,100,0.3); border: 2px solid #ff6464; border-radius: 8px; padding: 10px; margin: 10px 0; color: #ff9999; text-align: center; display: none; font-size: 13px; }
.exit-alert.show { display: block; }
.amount-box { background: rgba(255,215,0,0.2); border: 2px solid #ffd700; border-radius: 8px; padding: 10px; margin: 10px 0; color: #ffd700; text-align: center; display: none; }
.amount-box.show { display: block; }
.btn-group { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; margin: 10px 0; }
.btn { background: linear-gradient(135deg, #3b82f6, #1e40af); color: white; border: none; padding: 11px; border-radius: 6px; cursor: pointer; font-weight: bold; font-size: 12px; }
.btn:active { transform: scale(0.95); }
.sec-label { font-size: 12px; margin: 8px 0 4px; opacity: 0.85; }
</style>
</head>
<body>

<div class="emergency-popup" id="emergencyPopup">
  <div class="emergency-box">
    <h2 id="emergencyTitle">EMERGENCY!</h2>
    <p id="emergencyText">System in emergency mode</p>
    <button class="reset-btn" onclick="resetSystem()">RESET SYSTEM</button>
  </div>
</div>

<div class="container">
  <h1>🅿️ SMART PARKING</h1>

  <div class="stats">
    <div class="stat"><div class="stat-label">Temp</div><div class="stat-val" id="temp">--°C</div></div>
    <div class="stat"><div class="stat-label">Humidity</div><div class="stat-val" id="hum">--%</div></div>
    <div class="stat"><div class="stat-label">Fire</div><div class="stat-val" id="fire">SAFE</div></div>
    <div class="stat"><div class="stat-label">Selected</div><div class="stat-val" id="sel">--</div></div>
  </div>

  <div class="msg" id="msg">SYSTEM READY</div>
  <div class="exit-alert" id="exitAlert">🚗 Car at Exit — Select slot & Pay</div>

  <div class="sec-label">⭐ Premium Slots (Subscription)</div>
  <div class="slots" id="premium"></div>

  <div class="sec-label">🚘 Normal Slots (₹10/min)</div>
  <div class="slots" id="normal"></div>

  <div class="amount-box" id="amountBox">
    <div style="font-size:11px">Amount to Pay</div>
    <div style="font-size:20px;font-weight:bold;margin:5px 0" id="amount">Rs 0</div>
  </div>

  <div class="btn-group">
    <button class="btn" onclick="openSelectedGate()">🚪 OPEN GATE</button>
    <button class="btn" onclick="clearSelect()">❌ CANCEL</button>
  </div>
</div>

<script>
let dataStore = {};

async function update() {
  try {
    let r = await fetch('/data');
    let d = await r.json();
    dataStore = d;

    document.getElementById('temp').textContent = d.temp.toFixed(0) + '°C';
    document.getElementById('hum').textContent  = d.hum.toFixed(0)  + '%';
    document.getElementById('fire').textContent = d.flame;
    document.getElementById('msg').textContent  = d.msg;

    if (d.emergency == 1) {
      document.getElementById('emergencyTitle').textContent = 'EMERGENCY!';
      document.getElementById('emergencyText').textContent  = d.emergencyMsg;
      document.getElementById('emergencyPopup').classList.add('show');
    } else {
      document.getElementById('emergencyPopup').classList.remove('show');
    }

    document.getElementById('exitAlert').className =
      'exit-alert' + (d.exitDetected == 1 ? ' show' : '');

    document.getElementById('sel').textContent =
      d.selected == 2 ? 'N1' : d.selected == 3 ? 'N2' : '--';

    let pHTML = '';
    ['p1','p2'].forEach((k,i) => {
      let cls = d[k]=='BUSY' ? 'busy' : 'free';
      pHTML += `<div class="slot ${cls}"><div class="slot-name">P${i+1}</div><div class="slot-status">${d[k]}</div></div>`;
    });
    document.getElementById('premium').innerHTML = pHTML;

    let nHTML = '';
    ['n1','n2'].forEach((k,i) => {
      let cls = d[k]=='BUSY' ? 'busy' : 'free';
      let sel = d.selected == (i+2) ? 'selected' : '';
      nHTML += `<div class="slot ${cls} ${sel}" onclick="selectSlot(${i+2})"><div class="slot-name">N${i+1}</div><div class="slot-status">${d[k]}</div></div>`;
    });
    document.getElementById('normal').innerHTML = nHTML;

    if (d.selected == 2) {
      document.getElementById('amount').textContent = 'Rs ' + d.a2;
      document.getElementById('amountBox').classList.add('show');
    } else if (d.selected == 3) {
      document.getElementById('amount').textContent = 'Rs ' + d.a3;
      document.getElementById('amountBox').classList.add('show');
    } else {
      document.getElementById('amountBox').classList.remove('show');
    }
  } catch(e) {}
}

function selectSlot(n)      { fetch('/slot?slot=' + n); }
function clearSelect()      { selectSlot(-1); document.getElementById('amountBox').classList.remove('show'); }
function openSelectedGate() { fetch('/confirm'); document.getElementById('msg').textContent = 'Opening gate...'; }
function resetSystem()      { fetch('/reset'); document.getElementById('emergencyPopup').classList.remove('show'); }

setInterval(update, 500);
update();
</script>
</body>
</html>
)rawliteral";
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  pinMode(entryIR,  INPUT_PULLUP);
  pinMode(exitIR,   INPUT_PULLUP);
  pinMode(P1,       INPUT_PULLUP);
  pinMode(P2,       INPUT_PULLUP);
  pinMode(N1,       INPUT_PULLUP);
  pinMode(N2,       INPUT_PULLUP);
  pinMode(flamePin, INPUT);

  dht.begin();
  gateServo.attach(13);
  delay(500);
  gateServo.write(centerPos);
  delay(2000);

  SPI.begin(18, 19, 23, 5);
  rfid.PCD_Init();

  WiFi.softAP(ssid, password);
  Serial.println("IP: 192.168.4.1");

  server.on("/",        []() { server.send(200, "text/html", getHTML()); });
  server.on("/data",    handleData);
  server.on("/confirm", handleConfirm);
  server.on("/slot",    handleSlotSelect);
  server.on("/reset",   handleReset);
  server.begin();

  bootTime = millis();
}

void loop() {
  server.handleClient();

  if (!bootComplete) {
    if (millis() - bootTime > 3000) {
      bootComplete = true;
      Serial.println("Boot complete");
    } else {
      delay(100);
      return;
    }
  }

  if (emergencyMode) {
    keepExitOpen();
    delay(100);
    return;
  }

  int slotPins[4] = {P1, P2, N1, N2};
  for (int i = 0; i < 4; i++) {
    if (digitalRead(slotPins[i]) == LOW && !slotActive[i]) {
      slotActive[i] = true;
      slotStart[i]  = millis();
    }
    if (digitalRead(slotPins[i]) == HIGH && slotActive[i]) {
      slotActive[i] = false;
      slotTime[i]   = (millis() - slotStart[i]) / 60000.0;
      slotAmount[i] = slotTime[i] * 10.0;
      if (i == 0) message = "P1 - Rs " + String((int)slotAmount[0]) + " Added To Subscription";
      if (i == 1) message = "P2 - Rs " + String((int)slotAmount[1]) + " Added To Subscription";
    }
  }

  String uid = getUID();
  if (uid == "843B2107" && !rfidLock) {
    if (!card1State) { openEntry(); card1State = true;  message = "P1 Card - Entry Open"; }
    else             { openExit();  card1State = false; message = "P1 Card - Exit Open";  }
    rfidLock = true;
  }
  else if (uid == "5905C906" && !rfidLock) {
    if (!card2State) { openEntry(); card2State = true;  message = "P2 Card - Entry Open"; }
    else             { openExit();  card2State = false; message = "P2 Card - Exit Open";  }
    rfidLock = true;
  }
  if (uid == "") rfidLock = false;

  if (digitalRead(entryIR) == HIGH && !entryLock) {
    entryLock = true;
    delay(200);
    openEntry();
    message = "Car Entering";
  }
  if (digitalRead(entryIR) == LOW) entryLock = false;

  if (digitalRead(exitIR) == LOW && !exitLock) {
    exitLock = true;
    exitIRDetected = true;
    message = "Car At Exit - Select & Pay";
  }
  if (digitalRead(exitIR) == HIGH) {
    exitLock = false;
    exitIRDetected = false;
  }

  delay(100);
}