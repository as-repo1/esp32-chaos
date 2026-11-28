html = """<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>NanoDeck OS Web Interface</title>
<style>
@import url('https://fonts.googleapis.com/css2?family=Inter:wght@300;400;500;600;700&family=JetBrains+Mono:wght@400;600&display=swap');

:root {
  --bg: #09090b; --surface: #18181b; --surface2: #27272a;
  --primary: #3b82f6; --secondary: #10b981; --accent: #f59e0b;
  --text: #f4f4f5; --dim: #a1a1aa; --border: #3f3f46;
  --glow: rgba(59, 130, 246, 0.2); --rad: 12px;
}
[data-theme="nature"] { --bg:#052e16; --surface:#064e3b; --surface2:#065f46; --primary:#34d399; --secondary:#fcd34d; --text:#ecfdf5; --dim:#6ee7b7; --border:#047857; }
[data-theme="cyber"] { --bg:#000; --surface:#111; --surface2:#222; --primary:#ff00ff; --secondary:#00ffff; --accent:#ffe000; --text:#fff; --dim:#7878a0; --border:rgba(255,0,255,0.2); }
[data-theme="light"] { --bg:#f4f4f5; --surface:#ffffff; --surface2:#e4e4e7; --primary:#2563eb; --secondary:#059669; --text:#18181b; --dim:#52525b; --border:#d4d4d8; }

* { box-sizing: border-box; margin: 0; padding: 0; font-family: 'Inter', sans-serif; }
body { background: var(--bg); color: var(--text); min-height: 100vh; display: flex; transition: background 0.3s; }
.mono { font-family: 'JetBrains Mono', monospace; }

/* Sidebar Navigation */
nav { width: 260px; background: var(--surface); border-right: 1px solid var(--border); padding: 24px; display: flex; flex-direction: column; gap: 8px; position: sticky; top: 0; height: 100vh; overflow-y: auto;}
.brand { font-size: 1.25rem; font-weight: 700; margin-bottom: 24px; color: var(--text); display: flex; align-items: center; gap: 10px; }
.brand-dot { width: 10px; height: 10px; border-radius: 50%; background: #ef4444; box-shadow: 0 0 10px #ef4444; transition: all 0.3s; }
.brand-dot.connected { background: var(--secondary); box-shadow: 0 0 10px var(--secondary); }
.nav-btn { padding: 12px 16px; border-radius: 8px; font-weight: 500; font-size: 0.95rem; color: var(--dim); cursor: pointer; display: flex; align-items: center; gap: 12px; transition: all 0.2s; border: none; background: transparent; text-align: left; }
.nav-btn:hover { background: var(--surface2); color: var(--text); }
.nav-btn.active { background: var(--primary); color: #fff; box-shadow: 0 4px 15px var(--glow); }

/* Main Content */
main { flex: 1; padding: 32px; max-width: 1200px; overflow-y: auto; }
.section { display: none; animation: fade 0.3s ease; }
.section.active { display: block; }
@keyframes fade { from { opacity: 0; transform: translateY(5px); } to { opacity: 1; transform: translateY(0); } }

h1 { font-size: 1.8rem; font-weight: 600; margin-bottom: 24px; }
h2 { font-size: 1.1rem; font-weight: 600; margin-bottom: 16px; color: var(--dim); }

.grid-3 { display: grid; grid-template-columns: repeat(auto-fit, minmax(300px, 1fr)); gap: 16px; margin-bottom: 24px; }
.grid-2 { display: grid; grid-template-columns: repeat(auto-fit, minmax(400px, 1fr)); gap: 16px; margin-bottom: 24px; }
@media (max-width: 800px) { body { flex-direction: column; } nav { width: 100%; height: auto; padding: 16px; border-right: none; border-bottom: 1px solid var(--border); flex-direction: row; flex-wrap: wrap; } main { padding: 16px; } }

.card { background: var(--surface); border: 1px solid var(--border); border-radius: var(--rad); padding: 24px; transition: border 0.2s; }
.card:hover { border-color: var(--primary); }
.card-label { font-size: 0.8rem; text-transform: uppercase; letter-spacing: 1px; color: var(--dim); margin-bottom: 8px; font-weight: 600;}
.card-val { font-size: 2.2rem; font-weight: 700; color: var(--text); display: flex; align-items: baseline; gap: 4px;}
.card-unit { font-size: 1rem; color: var(--dim); font-weight: 500;}

/* Progress bar */
.bar-wrap { margin-top: 14px; }
.bar-title { display: flex; justify-content: space-between; font-size: 0.85rem; color: var(--dim); margin-bottom: 6px; }
.bar-track { height: 6px; background: var(--surface2); border-radius: 3px; overflow: hidden; }
.bar-fill { height: 100%; background: var(--primary); transition: width 0.3s; }

/* Forms & UI */
.form-group { margin-bottom: 16px; }
label { display: block; font-size: 0.85rem; font-weight: 500; color: var(--dim); margin-bottom: 6px; }
input[type=text], input[type=password], input[type=number], select, textarea { width: 100%; padding: 10px 14px; background: var(--surface2); border: 1px solid var(--border); border-radius: 8px; color: var(--text); font-family: inherit; font-size: 0.95rem; transition: border 0.2s; }
input:focus, select:focus, textarea:focus { outline: none; border-color: var(--primary); }
input[type=range] { width: 100%; accent-color: var(--primary); }
textarea { resize: vertical; min-height: 100px; }

.btn { display: inline-flex; align-items: center; justify-content: center; gap: 8px; padding: 10px 20px; background: var(--surface2); color: var(--text); border: 1px solid var(--border); border-radius: 8px; font-weight: 500; cursor: pointer; transition: all 0.2s; font-size: 0.95rem; }
.btn:hover { background: var(--border); }
.btn-primary { background: var(--primary); color: #fff; border: none; box-shadow: 0 4px 15px var(--glow); }
.btn-primary:hover { filter: brightness(1.15); transform: translateY(-1px); }

/* Switches (App Manager) */
.switch-list { display: grid; grid-template-columns: repeat(auto-fit, minmax(140px, 1fr)); gap: 12px; }
.switch-item { display: flex; align-items: center; gap: 8px; padding: 12px; background: var(--surface2); border-radius: 8px; border: 1px solid transparent; cursor: pointer; }
.switch-item:hover { border-color: var(--border); }
.switch-item input { width: 18px; height: 18px; accent-color: var(--primary); }

/* Media / Macro Grid */
.btn-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(100px, 1fr)); gap: 12px; }
.grid-btn { background: var(--surface2); border: 1px solid var(--border); border-radius: var(--rad); padding: 16px; text-align: center; cursor: pointer; transition: all 0.2s; color: var(--text); }
.grid-btn:hover { border-color: var(--primary); color: var(--primary); transform: translateY(-2px); }
.grid-btn i { font-size: 1.5rem; display: block; margin-bottom: 8px; font-style: normal; }

/* Toast */
#toast { position: fixed; bottom: 24px; right: 24px; background: var(--surface); border: 1px solid var(--primary); padding: 16px 24px; border-radius: 8px; font-weight: 500; box-shadow: 0 10px 30px rgba(0,0,0,0.5); transform: translateY(100px); opacity: 0; transition: all 0.3s; z-index: 1000; }
#toast.show { transform: translateY(0); opacity: 1; }

.flex-row { display: flex; gap: 12px; }
.flex-1 { flex: 1; }
</style>
<script src="https://cdnjs.cloudflare.com/ajax/libs/qrcodejs/1.0.0/qrcode.min.js"></script>
</head>
<body data-theme="cyber">

<nav>
  <div class="brand"><div class="brand-dot" id="wsDot"></div> NanoDeck OS</div>
  <button class="nav-btn active" onclick="nav('dash')">📊 Dashboard</button>
  <button class="nav-btn" onclick="nav('settings')">⚙️ Settings</button>
  <button class="nav-btn" onclick="nav('apps')">📱 App Manager</button>
  <button class="nav-btn" onclick="nav('notepad')">📝 Notepad & Quotes</button>
  <button class="nav-btn" onclick="nav('share')">🔗 QR & Share</button>
</nav>

<main>
  <!-- DASHBOARD -->
  <div id="sec-dash" class="section active">
    <h1>Dashboard</h1>
    <div class="grid-3">
      <div class="card">
        <div class="card-label">Temperature</div>
        <div class="card-val mono"><span id="v-temp">--.-</span><span class="card-unit">°C</span></div>
      </div>
      <div class="card">
        <div class="card-label">Humidity</div>
        <div class="card-val mono"><span id="v-humid">--</span><span class="card-unit">%</span></div>
      </div>
      <div class="card">
        <div class="card-label">Pressure</div>
        <div class="card-val mono"><span id="v-press">----</span><span class="card-unit">hPa</span></div>
      </div>
    </div>
    
    <div class="grid-2">
      <div class="card">
        <div class="card-label">System Resources</div>
        <div class="bar-wrap">
          <div class="bar-title"><span>CPU Usage</span><span class="mono" id="v-cpu">--%</span></div>
          <div class="bar-track"><div class="bar-fill" id="b-cpu"></div></div>
        </div>
        <div class="bar-wrap">
          <div class="bar-title"><span>RAM (Heap)</span><span class="mono" id="v-ram">--%</span></div>
          <div class="bar-track"><div class="bar-fill" id="b-ram"></div></div>
        </div>
        <div class="bar-wrap">
          <div class="bar-title"><span>Storage (SPIFFS)</span><span class="mono" id="v-disk">--%</span></div>
          <div class="bar-track"><div class="bar-fill" id="b-disk"></div></div>
        </div>
      </div>
      <div class="card">
        <div class="card-label">Media & Controls</div>
        <div class="btn-grid" style="grid-template-columns: repeat(3, 1fr);">
          <div class="grid-btn" onclick="api('prev')"><i>⏮</i> Prev</div>
          <div class="grid-btn" onclick="api('play')"><i>⏯</i> Play</div>
          <div class="grid-btn" onclick="api('next')"><i>⏭</i> Next</div>
          <div class="grid-btn" onclick="api('vol_dn')"><i>🔉</i> Vol -</div>
          <div class="grid-btn" onclick="api('mute')"><i>🔇</i> Mute</div>
          <div class="grid-btn" onclick="api('vol_up')"><i>🔊</i> Vol +</div>
        </div>
      </div>
    </div>
  </div>

  <!-- SETTINGS -->
  <div id="sec-settings" class="section">
    <h1>Configuration</h1>
    <div class="grid-2">
      <div class="card">
        <h2>WiFi Network</h2>
        <div class="form-group">
          <label>SSID</label>
          <input type="text" id="cfg-ssid">
        </div>
        <div class="form-group">
          <label>Password</label>
          <input type="password" id="cfg-pass" placeholder="Leave blank to keep unchanged">
        </div>
      </div>
      <div class="card">
        <h2>UI Preferences</h2>
        <div class="form-group">
          <label>Theme</label>
          <select id="cfg-theme" onchange="document.body.dataset.theme = ['cyber','light','cyber','cyber','cyber','cyber','nature','cyber'][this.value] || 'cyber'">
            <option value="0">Cyberpunk</option>
            <option value="1">Nord</option>
            <option value="2">Gruvbox</option>
            <option value="3">Dracula</option>
            <option value="4">Monokai</option>
            <option value="5">Solarized</option>
            <option value="6">Matrix</option>
            <option value="7">Amber CRT</option>
          </select>
        </div>
        <div class="form-group">
          <label>Brightness (0-255)</label>
          <input type="range" id="cfg-bright" min="10" max="255">
        </div>
      </div>
      <div class="card">
        <h2>Pomodoro Settings</h2>
        <div class="flex-row">
          <div class="form-group flex-1">
            <label>Work Time (min)</label>
            <input type="number" id="cfg-pwork">
          </div>
          <div class="form-group flex-1">
            <label>Break Time (min)</label>
            <input type="number" id="cfg-pbreak">
          </div>
        </div>
      </div>
      <div class="card" style="display:flex; align-items:center; justify-content:center;">
        <button class="btn btn-primary" onclick="saveConfig()" style="width:100%; padding: 16px; font-size: 1.1rem;">💾 Save All Changes</button>
      </div>
    </div>
  </div>

  <!-- APP MANAGER -->
  <div id="sec-apps" class="section">
    <h1>App Manager</h1>
    <p style="margin-bottom: 24px; color: var(--dim);">Enable or disable apps to save RAM and CPU cycles on the ESP32.</p>
    <div class="card">
      <div class="switch-list" id="app-list">
        <!-- populated by JS -->
      </div>
    </div>
  </div>

  <!-- NOTEPAD & QUOTES -->
  <div id="sec-notepad" class="section">
    <h1>Notepad & Quotes</h1>
    <div class="grid-2">
      <div class="card">
        <h2>Notepad File Upload</h2>
        <p style="color:var(--dim); font-size:0.85rem; margin-bottom:16px;">Upload a .txt file to read on the ESP32 TFT screen.</p>
        <form id="uploadForm" enctype="multipart/form-data">
          <div class="form-group">
            <input type="file" id="noteFile" name="file" accept=".txt">
          </div>
          <button type="button" class="btn btn-primary" onclick="uploadNote()">Upload to Device</button>
        </form>
      </div>
      <div class="card">
        <h2>Custom Quotes</h2>
        <p style="color:var(--dim); font-size:0.85rem; margin-bottom:16px;">Enter quotes separated by blank lines.</p>
        <textarea id="cfg-quotes" placeholder="Done is better than perfect.\n\nKeep building."></textarea>
        <button class="btn btn-primary" style="margin-top:12px; width:100%;" onclick="saveQuotes()">Save Quotes</button>
      </div>
    </div>
  </div>

  <!-- SHARE -->
  <div id="sec-share" class="section">
    <h1>Share & Info</h1>
    <div class="card" style="text-align: center; padding: 40px;">
      <h2>Local Network QR</h2>
      <p style="color:var(--dim); margin-bottom: 24px;">Scan to open this Web UI on another device.</p>
      <div id="qrcode" style="display:inline-block; padding:16px; background:#fff; border-radius:12px;"></div>
      <div style="margin-top: 16px; font-family: monospace; color: var(--primary); font-size: 1.2rem;" id="qr-url"></div>
      
      <div style="margin-top: 40px; padding-top: 24px; border-top: 1px solid var(--border);">
        <a href="https://github.com/the-chaos-genius/nanoDeck-esp32" target="_blank" class="btn">
          <svg height="20" width="20" viewBox="0 0 16 16" fill="currentColor"><path d="M8 0C3.58 0 0 3.58 0 8c0 3.54 2.29 6.53 5.47 7.59.4.07.55-.17.55-.38 0-.19-.01-.82-.01-1.49-2.01.37-2.53-.49-2.69-.94-.09-.23-.48-.94-.82-1.13-.28-.15-.68-.52-.01-.53.63-.01 1.08.58 1.23.82.72 1.21 1.87.87 2.33.66.07-.52.28-.87.51-1.07-1.78-.2-3.64-.89-3.64-3.95 0-.87.31-1.59.82-2.15-.08-.2-.36-1.02.08-2.12 0 0 .67-.21 2.2.82.64-.18 1.32-.27 2-.27.68 0 1.36.09 2 .27 1.53-1.04 2.2-.82 2.2-.82.44 1.1.16 1.92.08 2.12.51.56.82 1.27.82 2.15 0 3.07-1.87 3.75-3.65 3.95.29.25.54.73.54 1.48 0 1.07-.01 1.93-.01 2.2 0 .21.15.46.55.38A8.013 8.013 0 0016 8c0-4.42-3.58-8-8-8z"></path></svg>
          View Source on GitHub
        </a>
      </div>
    </div>
  </div>
</main>

<div id="toast"></div>

<script>
const APPS = ["Clock", "Weather", "Graph", "Network", "System", "Settings", "Pomodoro", "Tasks", "Alarm", "Media", "Visualizer", "Macros", "Quotes", "GPIO Bus"];

function nav(id) {
  document.querySelectorAll('.section').forEach(e => e.classList.remove('active'));
  document.querySelectorAll('.nav-btn').forEach(e => e.classList.remove('active'));
  document.getElementById('sec-' + id).classList.add('active');
  event.currentTarget.classList.add('active');
  if(id === 'share') genQR();
}

function toast(msg) {
  const t = document.getElementById('toast');
  t.innerText = msg; t.classList.add('show');
  setTimeout(() => t.classList.remove('show'), 3000);
}

function api(act) { fetch('/api/control?action=' + act, {method:'POST'}).then(() => toast('Command sent!')); }

let config = {};
function loadCfg() {
  fetch('/api/config').then(r => r.json()).then(d => {
    config = d;
    document.getElementById('cfg-ssid').value = d.ssid || '';
    document.getElementById('cfg-theme').value = d.theme || 0;
    document.getElementById('cfg-bright').value = d.brightness || 128;
    document.getElementById('cfg-pwork').value = d.pomWork || 25;
    document.getElementById('cfg-pbreak').value = d.pomBreak || 5;
    
    // App manager
    let html = '';
    let mask = d.appMask !== undefined ? d.appMask : 0x3FFF;
    for(let i=0; i<14; i++) {
      let chk = (mask & (1<<i)) ? 'checked' : '';
      html += `<label class="switch-item"><input type="checkbox" id="app-chk-${i}" ${chk}> ${APPS[i]}</label>`;
    }
    document.getElementById('app-list').innerHTML = html;
  });
  
  fetch('/api/quotes').then(r => r.text()).then(t => {
    document.getElementById('cfg-quotes').value = t;
  }).catch(e=>{});
}
loadCfg();

function saveConfig() {
  let mask = 0;
  for(let i=0; i<14; i++) {
    if(document.getElementById('app-chk-'+i).checked) mask |= (1<<i);
  }
  let p = {
    ssid: document.getElementById('cfg-ssid').value,
    theme: parseInt(document.getElementById('cfg-theme').value),
    brightness: parseInt(document.getElementById('cfg-bright').value),
    pomWork: parseInt(document.getElementById('cfg-pwork').value),
    pomBreak: parseInt(document.getElementById('cfg-pbreak').value),
    appMask: mask
  };
  let pass = document.getElementById('cfg-pass').value;
  if(pass) p.password = pass;

  fetch('/api/config', { method:'POST', body: JSON.stringify(p) }).then(r => toast('Settings Saved!'));
}

function saveQuotes() {
  let q = document.getElementById('cfg-quotes').value;
  fetch('/api/quotes', { method:'POST', body: q }).then(r => toast('Quotes Saved!'));
}

function uploadNote() {
  let file = document.getElementById('noteFile').files[0];
  if(!file) return toast("Select a .txt file first");
  let fd = new FormData(); fd.append("file", file, "/note.txt");
  fetch('/api/upload', { method:'POST', body: fd }).then(r => {
    if(r.ok) toast('Note Uploaded! View on ESP32.');
    else toast('Upload failed.');
  });
}

function genQR() {
  if(window.qrDone) return;
  const u = location.href;
  document.getElementById('qr-url').innerText = u;
  if(typeof QRCode !== 'undefined') {
    new QRCode(document.getElementById("qrcode"), { text: u, width: 200, height: 200, colorDark: "#000", colorLight: "#fff", correctLevel: QRCode.CorrectLevel.H });
    window.qrDone = true;
  }
}

// WebSocket
function connectWS() {
  let ws = new WebSocket('ws://' + location.host + '/ws');
  ws.onopen = () => document.getElementById('wsDot').classList.add('connected');
  ws.onclose = () => { document.getElementById('wsDot').classList.remove('connected'); setTimeout(connectWS, 2000); };
  ws.onmessage = e => {
    let d = JSON.parse(e.data);
    if(d.temp !== undefined) document.getElementById('v-temp').innerText = d.temp.toFixed(1);
    if(d.humidity !== undefined) document.getElementById('v-humid').innerText = Math.round(d.humidity);
    if(d.pressure !== undefined) document.getElementById('v-press').innerText = Math.round(d.pressure);
    
    if(d.cpu !== undefined) { document.getElementById('v-cpu').innerText = Math.round(d.cpu)+'%'; document.getElementById('b-cpu').style.width = d.cpu+'%'; }
    if(d.ram !== undefined) { document.getElementById('v-ram').innerText = Math.round(d.ram)+'%'; document.getElementById('b-ram').style.width = d.ram+'%'; }
    if(d.disk !== undefined) { document.getElementById('v-disk').innerText = Math.round(d.disk)+'%'; document.getElementById('b-disk').style.width = d.disk+'%'; }
  };
}
connectWS();
</script>
</body>
</html>"""
with open('data/www/index.html', 'w') as f:
    f.write(html)
