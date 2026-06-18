#include <Arduino.h>
#include <WiFi.h>
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEScan.h>
#include <BLEAdvertisedDevice.h>
#include <BLEClient.h>

/// =====================================================
/// ================= WIFI SETTINGS =====================
/// =====================================================
const char* ssid = "KurtTyler";
const char* password = "Pandemaca0";

WiFiServer server(80);

/// =====================================================
/// ================= BLE SETTINGS =======================
/// =====================================================
#define SERVICE_UUID        "12345678-1234-1234-1234-123456789012"
#define CHARACTERISTIC_UUID "87654321-4321-4321-4321-210987654321"

static BLEUUID serviceUUID(SERVICE_UUID);
static BLEUUID charUUID(CHARACTERISTIC_UUID);

static boolean doConnect = false;
static boolean connected = false;
static boolean doScan = false;

static BLERemoteCharacteristic* pRemoteCharacteristic;
static BLEAdvertisedDevice* myDevice;

class MyClientCallback : public BLEClientCallbacks {
  void onConnect(BLEClient* pclient) {
    Serial.println("[BLE] Successfully connected to Robot Controller");
    connected = true;
  }

  void onDisconnect(BLEClient* pclient) {
    Serial.println("[BLE] Disconnected from Robot Controller - will reconnect...");
    connected = false;
    doScan = true;
  }
};

class MyAdvertisedDeviceCallbacks : public BLEAdvertisedDeviceCallbacks {
  void onResult(BLEAdvertisedDevice advertisedDevice) {
    if (advertisedDevice.getName() == "Robot-Arm-Controller") {
      Serial.print("[BLE Scan] Found Robot-Arm-Controller: ");
      Serial.println(advertisedDevice.getAddress().toString().c_str());
      myDevice = new BLEAdvertisedDevice(advertisedDevice);
      doConnect = true;
      doScan = false;
    }
  }
};

bool connectToServer() {
  BLEClient* pClient = BLEDevice::createClient();
  pClient->setClientCallbacks(new MyClientCallback());

  pClient->connect(myDevice);
  Serial.println("[BLE] Connected to BLE Server");

  // Get reference to the service
  BLERemoteService* pRemoteService = pClient->getService(serviceUUID);
  if (pRemoteService == nullptr) {
    Serial.print("[BLE Error] Failed to find service UUID: ");
    Serial.println(SERVICE_UUID);
    pClient->disconnect();
    return false;
  }

  // Get reference to the characteristic
  pRemoteCharacteristic = pRemoteService->getCharacteristic(charUUID);
  if (pRemoteCharacteristic == nullptr) {
    Serial.print("[BLE Error] Failed to find characteristic UUID: ");
    Serial.println(CHARACTERISTIC_UUID);
    pClient->disconnect();
    return false;
  }

  Serial.println("[BLE] Successfully found characteristic - ready to send commands");
  connected = true;
  return true;
}

void sendBLECommand(String command) {
  if (connected && pRemoteCharacteristic != nullptr) {
    pRemoteCharacteristic->writeValue(command.c_str());
    Serial.print("[BLE Send] ");
    Serial.println(command);
  } else {
    Serial.println("[BLE Error] Not connected to Robot Controller");
  }
}

/// =====================================================
/// ================= EMBEDDED HTML UI ==================
/// =====================================================
const char HTML_PAGE[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>Robot Arm Control</title>
<style>
  *{box-sizing:border-box;margin:0;padding:0}
  body{font-family:sans-serif;background:#f0f2f5;color:#1a1a1a;padding:16px}
  h1{font-size:18px;font-weight:600;margin-bottom:16px;color:#111}
  .card{background:#fff;border:1px solid #e0e0e0;border-radius:12px;padding:16px;margin-bottom:14px}
  .card-title{font-size:11px;font-weight:600;color:#888;text-transform:uppercase;letter-spacing:.06em;margin-bottom:12px}
  .axis-row{display:flex;align-items:center;gap:10px;margin-bottom:10px}
  .axis-row:last-of-type{margin-bottom:0}
  .axis-label{font-size:13px;font-weight:600;color:#555;width:14px}
  .axis-row input[type=range]{flex:1}
  .axis-row input[type=number]{width:62px;padding:5px 7px;border:1px solid #ddd;border-radius:7px;font-size:13px;text-align:center;background:#f9f9f9}
  .btn-row{display:flex;gap:8px;flex-wrap:wrap;margin-top:12px}
  button{padding:8px 14px;border-radius:8px;border:1px solid #ddd;background:#fff;font-size:13px;cursor:pointer;display:inline-flex;align-items:center;gap:5px;transition:background .15s}
  button:hover{background:#f0f0f0}
  button:active{transform:scale(.97)}
  .btn-send{background:#1a56db;color:#fff;border-color:#1a56db}
  .btn-send:hover{background:#1648c0}
  .btn-pick{background:#dc2626;color:#fff;border-color:#dc2626;width:100%;justify-content:center;margin-top:8px}
  .btn-pick:hover{background:#b91c1c}
  .btn-ok{background:#16a34a;color:#fff;border-color:#16a34a}
  .btn-ok:hover{background:#15803d}
  .grid2{display:grid;grid-template-columns:1fr 1fr;gap:8px}
  .log{background:#f8f8f8;border:1px solid #e8e8e8;border-radius:8px;padding:10px;font-family:monospace;font-size:12px;max-height:120px;overflow-y:auto;display:flex;flex-direction:column;gap:3px}
  .log-ok{color:#16a34a}
  .log-err{color:#dc2626}
  .log-info{color:#555}
  .rotate-row{display:flex;align-items:center;gap:10px}
  .rotate-row input[type=range]{flex:1}
  .rotate-row input[type=number]{width:62px;padding:5px 7px;border:1px solid #ddd;border-radius:7px;font-size:13px;text-align:center;background:#f9f9f9}
  .log-header{display:flex;justify-content:space-between;align-items:center;margin-bottom:8px}
  .btn-clear{padding:3px 10px;font-size:11px;border:1px solid #ddd;border-radius:6px;background:#fff;cursor:pointer}
  .status-row{display:flex;align-items:center;gap:12px}
  .status-indicator{display:flex;align-items:center;gap:6px;font-size:12px;color:#888}
  .status-dot{width:10px;height:10px;border-radius:50%;background:#aaa;transition:background 0.3s}
  .status-connected .status-dot{background:#16a34a}
  .status-disconnected .status-dot{background:#dc2626}
  .divider{width:1px;height:20px;background:#ddd}
</style>
</head>
<body>
<div style="display:flex;align-items:center;justify-content:space-between;margin-bottom:16px">
  <h1 style="margin-bottom:0">&#129302; Robot Arm Control</h1>
  <div class="status-row">
    <div id="statusDot" style="width:10px;height:10px;border-radius:50%;background:#aaa"></div>
    <span id="statusTxt" style="font-size:12px;color:#888">Idle</span>
    <div class="divider"></div>
    <div id="bleStatus" class="status-indicator status-disconnected">
      <div class="status-dot"></div>
      <span id="bleStatusTxt">BLE Off</span>
    </div>
  </div>
</div>

<!-- Move XYZ -->
<div class="card">
  <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:12px">
    <div class="card-title" style="margin-bottom:0">Move — X / Y / Z</div>
    <span id="xyzDisplay" style="font-size:12px;font-family:monospace;color:#1a56db;background:#eff6ff;padding:3px 8px;border-radius:6px">X:0  Y:0  Z:0</span>
  </div>
  <div class="axis-row">
    <span class="axis-label">X</span>
    <input type="range" id="xS" min="-200" max="200" value="0" step="1" oninput="onAxisChange('x',this.value)">
    <input type="number" id="xN" value="0" min="-200" max="200" oninput="onAxisNumChange('x',this.value)">
  </div>
  <div class="axis-row">
    <span class="axis-label">Y</span>
    <input type="range" id="yS" min="-200" max="200" value="0" step="1" oninput="onAxisChange('y',this.value)">
    <input type="number" id="yN" value="0" min="-200" max="200" oninput="onAxisNumChange('y',this.value)">
  </div>
  <div class="axis-row">
    <span class="axis-label">Z</span>
    <input type="range" id="zS" min="-200" max="200" value="0" step="1" oninput="onAxisChange('z',this.value)">
    <input type="number" id="zN" value="0" min="-200" max="200" oninput="onAxisNumChange('z',this.value)">
  </div>
  <div class="btn-row">
    <button onclick="resetXYZ()">&#8635; Reset to 0</button>
  </div>
</div>

<!-- Rotation Servo -->
<div class="card">
  <div style="display:flex;justify-content:space-between;align-items:center;margin-bottom:12px">
    <div class="card-title" style="margin-bottom:0">Rotation Servo</div>
    <span id="rotDisplay" style="font-size:12px;font-family:monospace;color:#1a56db;background:#eff6ff;padding:3px 8px;border-radius:6px">22 deg</span>
  </div>
  <div class="rotate-row">
    <input type="range" id="rotS" min="0" max="180" value="22" step="1" oninput="onRotChange(this.value)">
    <input type="number" id="rotN" value="22" min="0" max="180" oninput="onRotNumChange(this.value)">
    <span style="font-size:13px;color:#888">deg</span>
  </div>
  <div class="btn-row" style="margin-top:10px">
    <button onclick="qr(22)">22&deg;</button>
    <button onclick="qr(60)">60&deg;</button>
    <button onclick="qr(90)">90&deg;</button>
    <button onclick="qr(120)">120&deg;</button>
  </div>
</div>

<!-- Basic Commands -->
<div class="card">
  <div class="card-title">Basic Commands</div>
  <div class="grid2">
    <button onclick="cmd('HOME')">&#8962; HOME</button>
    <button onclick="cmd('HOLD')">&#9995; HOLD</button>
    <button class="btn-ok" onclick="cmd('RELEASE')">&#128275; RELEASE</button>
    <button onclick="cmd('SETZERO')">&#9678; SETZERO</button>
  </div>
  <button class="btn-pick" onclick="cmd('PICK')">&#9654; Run PICK Program</button>
</div>

<!-- Log -->
<div class="card">
  <div class="log-header">
    <div class="card-title" style="margin-bottom:0">Command Log</div>
    <button class="btn-clear" onclick="clearLog()">Clear</button>
  </div>
  <div class="log" id="logBox"><div class="log-info">-- ready --</div></div>
</div>

<script>
var moveThrottle = null;
var rotThrottle = null;

function log(msg, type) {
  var b = document.getElementById('logBox');
  var d = document.createElement('div');
  d.className = type === 'ok' ? 'log-ok' : type === 'err' ? 'log-err' : 'log-info';
  var t = new Date().toLocaleTimeString('en-US',{hour12:false});
  d.textContent = '[' + t + '] ' + msg;
  b.appendChild(d);
  b.scrollTop = b.scrollHeight;
  if (b.children.length === 2 && b.children[0].textContent.includes('ready')) b.children[0].remove();
}

function clearLog() {
  document.getElementById('logBox').innerHTML = '<div class="log-info">-- cleared --</div>';
}

function setStatus(state) {
  var dot = document.getElementById('statusDot');
  var txt = document.getElementById('statusTxt');
  if (state === 'sending') { dot.style.background='#f59e0b'; txt.textContent='Sending...'; }
  else if (state === 'ok')  { dot.style.background='#16a34a'; txt.textContent='OK'; }
  else if (state === 'err') { dot.style.background='#dc2626'; txt.textContent='Error'; }
  else                      { dot.style.background='#aaa';    txt.textContent='Idle'; }
}

function updateBLEStatus(status) {
  var statusEl = document.getElementById('bleStatus');
  var statusTxt = document.getElementById('bleStatusTxt');
  if (status === 'connected') {
    statusEl.className = 'status-indicator status-connected';
    statusTxt.textContent = 'BLE Connected';
  } else {
    statusEl.className = 'status-indicator status-disconnected';
    statusTxt.textContent = 'BLE Disconnected';
  }
}

function sendCmd(url, label, silent) {
  if (!silent) log('-> ' + label);
  setStatus('sending');
  var x = new XMLHttpRequest();
  x.open('GET', url, true);
  x.timeout = 2000;
  x.onload = function() { setStatus('ok'); if (!silent) log('<- OK', 'ok'); };
  x.onerror = function() { setStatus('err'); log('No response', 'err'); };
  x.ontimeout = function() { setStatus('err'); log('Timeout', 'err'); };
  x.send();
}

/* ---- XYZ sliders ---- */
function onAxisChange(ax, val) {
  console.log("🎚️ Slider changed - Axis:" + ax + " Value:" + val);
  document.getElementById(ax+'N').value = val;
  console.log("   Set " + ax + "N input to: " + val);
  scheduleMoveThrottle();
}
function onAxisNumChange(ax, val) {
  console.log("🔢 Number changed - Axis:" + ax + " Value:" + val);
  document.getElementById(ax+'S').value = val;
  console.log("   Set " + ax + "S slider to: " + val);
  scheduleMoveThrottle();
}
function scheduleMoveThrottle() {
  clearTimeout(moveThrottle);
  moveThrottle = setTimeout(function() { sendMoveRT(); }, 100);
}
function sendMoveRT() {
  var x = parseInt(document.getElementById('xN').value) || 0;
  var y = parseInt(document.getElementById('yN').value) || 0;
  var z = parseInt(document.getElementById('zN').value) || 0;
  
  console.log("📡 Sending MOVE - X:" + x + " Y:" + y + " Z:" + z);
  console.log("   Z input element value: " + document.getElementById('zN').value);
  
  sendCmd('/MOVE?X=' + x + '&Y=' + y + '&Z=' + z, 'MOVE X:'+x+' Y:'+y+' Z:'+z, true);
  document.getElementById('xyzDisplay').textContent = 'X:'+x+'  Y:'+y+'  Z:'+z;
}

/* ---- Rotation slider ---- */
function onRotChange(val) {
  document.getElementById('rotN').value = val;
  scheduleRotThrottle();
}
function onRotNumChange(val) {
  document.getElementById('rotS').value = val;
  scheduleRotThrottle();
}
function scheduleRotThrottle() {
  clearTimeout(rotThrottle);
  rotThrottle = setTimeout(function() { sendRotateRT(); }, 100);
}
function sendRotateRT() {
  var a = parseInt(document.getElementById('rotN').value);
  sendCmd('/ROTATE:' + a, 'ROTATE:'+a, true);
  document.getElementById('rotDisplay').textContent = a + ' deg';
}

function qr(a) {
  document.getElementById('rotS').value = a;
  document.getElementById('rotN').value = a;
  sendRotateRT();
}

function resetXYZ() {
  ['x','y','z'].forEach(function(ax) {
    document.getElementById(ax+'S').value = 0;
    document.getElementById(ax+'N').value = 0;
  });
  document.getElementById('xyzDisplay').textContent = 'X:0  Y:0  Z:0';
  sendMoveRT();
  log('X/Y/Z reset to 0', 'info');
}

function cmd(c) { 
  sendCmd('/' + c, c, false); 
}

// Poll BLE status every 2 seconds
setInterval(function() {
  var x = new XMLHttpRequest();
  x.open('GET', '/status', true);
  x.onload = function() {
    try {
      var data = JSON.parse(x.responseText);
      updateBLEStatus(data.ble_connected ? 'connected' : 'disconnected');
    } catch(e) {}
  };
  x.send();
}, 2000);
</script>
</body>
</html>
)rawliteral";

/// =====================================================
void setup() {

  Serial.begin(115200);
  delay(100);
  Serial.println("\n\n========== ESP32 #2 - Web UI Host + BLE Client ==========");

  // WiFi setup
  WiFi.begin(ssid, password);
  Serial.print("[WiFi] Connecting to WiFi");
  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    Serial.print(".");
    attempts++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\n[WiFi] Connected!");
    Serial.print("[WiFi] IP Address: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\n[WiFi Error] Connection failed");
  }

  server.begin();
  Serial.println("[WiFi] HTTP Server started on port 80");

  // BLE setup
  Serial.println("[BLE] Starting BLE client...");
  BLEDevice::init("");

  BLEScan* pBLEScan = BLEDevice::getScan();
  pBLEScan->setAdvertisedDeviceCallbacks(new MyAdvertisedDeviceCallbacks());
  pBLEScan->setInterval(1349);
  pBLEScan->setWindow(449);
  pBLEScan->setActiveScan(true);
  pBLEScan->start(5, false);

  Serial.println("[BLE] Scan started - looking for Robot-Arm-Controller...");
  Serial.println("========== Setup Complete ==========\n");
}

/// =====================================================
void loop() {

  // Handle BLE connection
  if (doConnect == true) {
    if (connectToServer()) {
      Serial.println("[BLE] Connected and ready to send commands");
    } else {
      Serial.println("[BLE Error] Connection failed");
    }
    doConnect = false;
  }

  // Reconnect if disconnected
  if (connected == false && doScan == true) {
    BLEDevice::getScan()->start(5, false);
  }

  // Handle HTTP requests
  WiFiClient client = server.available();
  if (!client) return;

  unsigned long timeout = millis();
  while (!client.available()) {
    if (millis() - timeout > 500) {
      client.stop();
      return;
    }
    delay(1);
  }

  String request = client.readStringUntil('\r');
  client.flush();

  Serial.print("[HTTP] Request: ");
  Serial.println(request);

  // ===== Serve UI page
  if (request.indexOf("GET / ") != -1 || request.indexOf("GET /index") != -1) {
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: text/html");
    client.println("Connection: close");
    client.println();
    client.print(FPSTR(HTML_PAGE));
  }

  // ===== Handle status request (for BLE indicator)
  else if (request.indexOf("GET /status") != -1) {
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: application/json");
    client.println("Connection: close");
    client.println();
    if (connected) {
      client.println("{\"ble_connected\": true}");
    } else {
      client.println("{\"ble_connected\": false}");
    }
  }

  // ===== Forward all robot commands via BLE
  else if (request.indexOf("GET /") != -1) {
    // Extract the command part from the HTTP request
    int cmdStart = request.indexOf("GET /") + 5;
    int cmdEnd = request.indexOf(" ", cmdStart);
    String command = "/" + request.substring(cmdStart, cmdEnd);

    // Send via BLE
    sendBLECommand(command);

    // Send HTTP response
    client.println("HTTP/1.1 200 OK");
    client.println("Content-Type: text/plain");
    client.println("Connection: close");
    client.println();
    client.println("OK");
  }

  else {
    client.println("HTTP/1.1 404 Not Found");
    client.println("Connection: close");
    client.println();
  }
}
