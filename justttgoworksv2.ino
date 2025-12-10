#include <WiFi.h>
#include <WebServer.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7789.h>

// --- USER CONFIGURATION ---
const char* ssid = "Frank_Lloyd_Wrong";
const char* password = "70bananas";

bool activeLow = true; 

// --- PIN DEFINITIONS ---
const int relayPins[6] = {17, 21, 22, 25, 26, 27}; 

// Screen Pins (TTGO T-Display)
#define TFT_MOSI 19
#define TFT_SCLK 18
#define TFT_CS   5
#define TFT_DC   16
#define TFT_RST  23
#define TFT_BL   4

Adafruit_ST7789 tft = Adafruit_ST7789(TFT_CS, TFT_DC, TFT_MOSI, TFT_SCLK, TFT_RST);

WebServer server(80);

// --- STATE VARIABLES ---
unsigned long relayOffTime[6]; 
int activeDuration[6];         
bool relayState[6];            

// --- DRAW RELAY BOX (Stable Version) ---
void drawRelayBox(int relayIndex, bool isOn) {
  int r = relayIndex; 
  int col = r % 2;
  int row = r / 2;
  
  int x = 5 + (col * 65); 
  int y = 45 + (row * 52); 
  int w = 60;
  int h = 45; 
  
  uint16_t color = isOn ? ST77XX_GREEN : 0x2104; 
  uint16_t textColor = isOn ? ST77XX_BLACK : ST77XX_WHITE;

  tft.fillRoundRect(x, y, w, h, 8, color);
  tft.drawRoundRect(x, y, w, h, 8, ST77XX_WHITE);
  
  tft.setTextColor(textColor);
  tft.setTextSize(3); 
  tft.setCursor(x + 22, y + 12);
  tft.print(r + 1);
}

// --- ADVANCED SEQUENCER UI ---
const char index_html[] PROGMEM = R"rawliteral(
<!DOCTYPE HTML><html>
<head>
  <meta name="viewport" content="width=device-width, initial-scale=1">
  <title>Pro Sequencer</title>
  <style>
    body { font-family: sans-serif; background: #121212; color: #eee; margin:0; padding:10px; user-select: none; }
    h3 { color: #00ff00; margin: 0 0 10px 0; text-align: center; }
    
    /* Toolbar */
    .toolbar { display: flex; gap: 10px; margin-bottom: 10px; justify-content: center; }
    button { padding: 10px 20px; border-radius: 5px; border: none; font-weight: bold; cursor: pointer; }
    .btn-play { background: #e50914; color: white; }
    .btn-clear { background: #444; color: white; }

    /* Timeline Container */
    #timeline-wrapper { position: relative; width: 100%; overflow-x: auto; background: #222; border: 1px solid #444; height: 320px; }
    .track-label { position: absolute; left: 0; width: 30px; background: #333; z-index: 10; height: 100%; border-right: 1px solid #555; }
    .track-num { height: 50px; display: flex; align-items: center; justify-content: center; border-bottom: 1px solid #444; font-weight: bold; color: #888; }
    
    /* The Play Area */
    #canvas { position: absolute; left: 30px; top: 0; height: 100%; width: 1000px; /* 100px = 1 second */ 
              background-image: linear-gradient(90deg, #333 1px, transparent 1px); background-size: 100px 100%; }
    
    .track-row { height: 50px; border-bottom: 1px solid #444; position: relative; }
    
    /* The Event Box */
    .event { position: absolute; height: 40px; top: 5px; border-radius: 4px; cursor: move; opacity: 0.9; box-sizing: border-box; border: 1px solid rgba(255,255,255,0.3); }
    .event:hover { border: 1px solid white; z-index: 100; }
    
    /* Resize Handle */
    .resize-handle { position: absolute; right: 0; top: 0; width: 10px; height: 100%; cursor: col-resize; background: rgba(0,0,0,0.2); }
    
    /* Scrubber */
    #scrubber { position: absolute; left: 30px; top: 0; width: 2px; height: 100%; background: red; z-index: 20; display: none; pointer-events: none; }

    .help { font-size: 12px; color: #777; text-align: center; margin-top: 5px; }
  </style>
</head>
<body>
  <h3>XMAS SEQUENCER</h3>
  
  <div class="toolbar">
    <button class="btn-clear" onclick="clearAll()">CLEAR</button>
    <button class="btn-play" onclick="playSequence()">&#9658; PLAY SEQUENCE</button>
  </div>

  <div id="timeline-wrapper">
    <div class="track-label" id="labels"></div>
    <div id="canvas">
      <div id="scrubber"></div>
      </div>
  </div>
  
  <div class="help">
    Click empty space to ADD. Drag to MOVE. Drag right edge to RESIZE.<br>
    Double click block to DELETE. (Scale: 100px = 1 Second)
  </div>

  <script>
    const colors = ['#FF0000', '#00FF00', '#0000FF', '#FFFF00', '#00FFFF', '#FF00FF'];
    const canvas = document.getElementById('canvas');
    const labels = document.getElementById('labels');
    let eventIdCounter = 0;

    // --- SETUP TRACKS ---
    for(let i=0; i<6; i++) {
      // Labels
      labels.innerHTML += `<div class="track-num">${i+1}</div>`;
      // Rows
      let row = document.createElement('div');
      row.className = 'track-row';
      row.id = 'track-' + i;
      row.dataset.row = i;
      
      // Click to Add
      row.addEventListener('click', (e) => {
        if(e.target !== row) return; // Only if clicking background
        addEvent(i, e.offsetX);
      });
      
      canvas.appendChild(row);
    }

    // --- ADD EVENT ---
    function addEvent(rowIdx, xPos) {
      let row = document.getElementById('track-'+rowIdx);
      let el = document.createElement('div');
      el.className = 'event';
      el.style.backgroundColor = colors[rowIdx];
      el.style.left = xPos + 'px';
      el.style.width = '50px'; // Default 0.5s
      el.id = 'evt-' + eventIdCounter++;
      
      // Resize Handle
      let handle = document.createElement('div');
      handle.className = 'resize-handle';
      el.appendChild(handle);

      // Drag/Resize Logic
      setupInteractions(el, handle);
      
      // Delete
      el.addEventListener('dblclick', (e) => { e.stopPropagation(); el.remove(); });
      
      row.appendChild(el);
    }

    // --- INTERACTION LOGIC (Drag & Resize) ---
    function setupInteractions(el, handle) {
      let isDragging = false;
      let isResizing = false;
      let startX = 0;
      let initialLeft = 0;
      let initialWidth = 0;

      el.addEventListener('mousedown', (e) => {
        e.stopPropagation();
        if(e.target === handle) {
           isResizing = true;
           startX = e.clientX;
           initialWidth = el.offsetWidth;
        } else {
           isDragging = true;
           startX = e.clientX;
           initialLeft = el.offsetLeft;
        }
      });

      window.addEventListener('mousemove', (e) => {
        if(isResizing) {
          let dx = e.clientX - startX;
          let w = initialWidth + dx;
          if(w > 10) el.style.width = w + 'px';
        } else if(isDragging) {
          let dx = e.clientX - startX;
          let l = initialLeft + dx;
          if(l >= 0) el.style.left = l + 'px';
        };
      });

      window.addEventListener('mouseup', () => {
        isDragging = false;
        isResizing = false;
      });
      
      // Touch support (Basic)
      el.addEventListener('touchstart', (e) => {
         // Simple touch drag logic would go here, mapped to mouse events
      });
    }

    // --- PLAYBACK ENGINE ---
    function playSequence() {
      // 1. Gather Data
      let events = [];
      document.querySelectorAll('.event').forEach(el => {
        let row = el.parentElement.dataset.row;
        let startPx = el.offsetLeft;
        let widthPx = el.offsetWidth;
        
        // Convert Pixels to Milliseconds (100px = 1000ms)
        let startMs = startPx * 10; 
        let durMs = widthPx * 10;
        
        events.push({row: parseInt(row)+1, start: startMs, dur: durMs});
      });

      if(events.length === 0) return;

      // 2. Animate Scrubber
      let scrubber = document.getElementById('scrubber');
      scrubber.style.display = 'block';
      scrubber.style.left = '30px';
      scrubber.style.transition = 'none';
      
      // Find max time to animate scrubber
      let maxTime = 0;
      events.forEach(e => { if(e.start + e.dur > maxTime) maxTime = e.start + e.dur; });
      
      setTimeout(() => {
        scrubber.style.transition = `left ${maxTime}ms linear`;
        scrubber.style.left = (30 + (maxTime/10)) + 'px';
      }, 50);

      // 3. Schedule Requests
      events.forEach(e => {
        setTimeout(() => {
          trigger(e.row, e.dur);
        }, e.start);
      });
      
      // Reset Scrubber after done
      setTimeout(() => { scrubber.style.display = 'none'; }, maxTime + 500);
    }

    function trigger(relay, dur) {
      var xhr = new XMLHttpRequest();
      xhr.open("GET", "/set?r="+relay+"&s=1&d="+dur, true);
      xhr.send();
    }
    
    function clearAll() {
      document.querySelectorAll('.event').forEach(e => e.remove());
    }
  </script>
</body>
</html>
)rawliteral";

void handleRoot() {
  server.send(200, "text/html", index_html);
}

void handleSet() {
  if (server.hasArg("r")) {
    int r = server.arg("r").toInt();
    int s = server.arg("s").toInt();
    int d = server.arg("d").toInt();

    if (r >= 1 && r <= 6) {
      int idx = r - 1;
      bool pinState;
      if (s == 1) {
        // ON
        pinState = activeLow ? LOW : HIGH;
        relayState[idx] = true;
        activeDuration[idx] = d;
        if (d > 0) relayOffTime[idx] = millis() + d;
        drawRelayBox(idx, true);
      } else {
        // OFF
        pinState = activeLow ? HIGH : LOW;
        relayState[idx] = false;
        drawRelayBox(idx, false);
      }
      digitalWrite(relayPins[idx], pinState);
    }
  }
  server.send(200, "text/plain", "OK");
}

void setup() {
  Serial.begin(115200);

  // 1. Setup Pins
  for (int i=0; i<6; i++) {
    pinMode(relayPins[i], OUTPUT);
    digitalWrite(relayPins[i], activeLow ? HIGH : LOW); 
    relayState[i] = false;
  }

  // 2. Setup Screen
  pinMode(TFT_BL, OUTPUT);
  digitalWrite(TFT_BL, HIGH);
  tft.init(135, 240);
  tft.setRotation(0); 
  tft.fillScreen(ST77XX_BLACK);
  
  // Header
  tft.setTextColor(ST77XX_YELLOW);
  tft.setTextSize(2);
  tft.setCursor(45, 5); 
  tft.print("XMAS");
  tft.setCursor(25, 22); 
  tft.print("CONTROL");

  // Boxes
  for(int i=0; i<6; i++) drawRelayBox(i, false);

  // 3. WiFi
  tft.setCursor(5, 200); 
  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);
  tft.print("Connecting...");
  
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  while (WiFi.status() != WL_CONNECTED) {
    delay(200);
  }

  // 4. IP
  tft.fillRect(0, 198, 135, 40, ST77XX_BLACK); 
  tft.setTextColor(ST77XX_CYAN);
  String ip = WiFi.localIP().toString();
  if (ip.length() > 13) {
      tft.setTextSize(1); 
      tft.setCursor(15, 205);
  } else {
      tft.setTextSize(2); 
      int centerOffset = (135 - (ip.length() * 12)) / 2;
      if (centerOffset < 0) centerOffset = 0;
      tft.setCursor(centerOffset, 205);
  }
  tft.print(ip);

  server.on("/", handleRoot);
  server.on("/set", handleSet);
  server.begin();
}

void loop() {
  server.handleClient();

  // Auto-off logic
  unsigned long currentMillis = millis();
  for (int i=0; i<6; i++) {
    if (relayState[i] && activeDuration[i] > 0) {
      if (currentMillis >= relayOffTime[i]) {
        digitalWrite(relayPins[i], activeLow ? HIGH : LOW);
        relayState[i] = false;
        drawRelayBox(i, false); 
      }
    }
  }
}