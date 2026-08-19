#pragma once
#include <Arduino.h>

const char DASHBOARD_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>NanoDeck Dashboard</title>
<style>
/* ── Google Font ──────────────────────────────────────────────────────── */
@import url('https://fonts.googleapis.com/css2?family=Inter:wght@300;400;500;600;700&family=JetBrains+Mono:wght@400;600&display=swap');
/* ── CSS Variables / Themes ──────────────────────────────────────────── */
:root {
--bg: #0a0a14;
--surface: #14142e;
--surface2: #1e1e42;
--primary: #ff00ff;
--secondary: #00ffff;
--accent: #ffe000;
--text: #ffffff;
--dim: #7878a0;
--border: rgba(255,0,255,0.2);
--glow: 0 0 20px rgba(255,0,255,0.3);
--glow2: 0 0 20px rgba(0,255,255,0.3);
--r: 12px;
}
[data-theme="nature"] {
--bg: #050f05;
--surface: #0f230f;
--surface2: #162816;
--primary: #50c850;
--secondary: #e6b43c;
--accent: #64dc64;
--text: #f0f0dc;
--dim: #82a082;
--border: rgba(80,200,80,0.2);
--glow: 0 0 20px rgba(80,200,80,0.3);
--glow2: 0 0 20px rgba(230,180,60,0.3);
}
[data-theme="minimal"] {
--bg: #121216;
--surface: #1e1e26;
--surface2: #24242e;
--primary: #dcdcdc;
--secondary: #64b4ff;
--accent: #64b4ff;
--text: #ffffff;
--dim: #5a5a60;
--border: rgba(220,220,220,0.15);
--glow: 0 0 20px rgba(100,180,255,0.2);
--glow2: 0 0 20px rgba(100,180,255,0.2);
}
[data-theme="retro"] {
--bg: #000000;
--surface: #0f0a00;
--surface2: #180f00;
--primary: #ffa500;
--secondary: #00c800;
--accent: #ffff00;
--text: #ffa500;
--dim: #8c5a00;
--border: rgba(255,165,0,0.2);
--glow: 0 0 20px rgba(255,165,0,0.3);
--glow2: 0 0 20px rgba(0,200,0,0.3);
}
/* ── Reset & Base ─────────────────────────────────────────────────────── */
*, *::before, *::after { box-sizing: border-box; margin: 0; padding: 0; }
html { scroll-behavior: smooth; }
body {
font-family: 'Inter', sans-serif;
background: var(--bg);
color: var(--text);
min-height: 100vh;
overflow-x: hidden;
}
code, .mono { font-family: 'JetBrains Mono', monospace; }
/* ── Scrollbar ────────────────────────────────────────────────────────── */
::-webkit-scrollbar { width: 6px; }
::-webkit-scrollbar-track { background: var(--surface); }
::-webkit-scrollbar-thumb { background: var(--primary); border-radius: 3px; }
/* ── Navbar ───────────────────────────────────────────────────────────── */
nav {
display: flex; align-items: center; justify-content: space-between;
padding: 14px 24px;
background: rgba(10,10,20,0.85);
backdrop-filter: blur(20px);
border-bottom: 1px solid var(--border);
position: sticky; top: 0; z-index: 100;
}
.nav-logo {
font-size: 1.3rem; font-weight: 700; letter-spacing: -0.5px;
background: linear-gradient(135deg, var(--primary), var(--secondary));
-webkit-background-clip: text; -webkit-text-fill-color: transparent;
}
.nav-status { display: flex; align-items: center; gap: 12px; }
.status-dot {
width: 8px; height: 8px; border-radius: 50%;
background: var(--dim);
transition: background 0.4s, box-shadow 0.4s;
}
.status-dot.connected { background: var(--secondary); box-shadow: 0 0 8px var(--secondary); }
.status-text { font-size: 0.75rem; color: var(--dim); }
.theme-btns { display: flex; gap: 6px; }
.theme-btn {
width: 22px; height: 22px; border-radius: 50%; border: 2px solid transparent;
cursor: pointer; transition: transform 0.2s, border-color 0.2s;
}
.theme-btn:hover { transform: scale(1.2); }
.theme-btn.active { border-color: var(--text); }
.theme-btn[data-t="cyberpunk"] { background: linear-gradient(135deg,#ff00ff,#00ffff); }
.theme-btn[data-t="nature"]    { background: linear-gradient(135deg,#50c850,#e6b43c); }
.theme-btn[data-t="minimal"]   { background: linear-gradient(135deg,#dcdcdc,#64b4ff); }
.theme-btn[data-t="retro"]     { background: linear-gradient(135deg,#ffa500,#00c800); }
/* ── Main layout ──────────────────────────────────────────────────────── */
main { padding: 20px 24px; max-width: 1200px; margin: 0 auto; }
.grid-2 { display: grid; grid-template-columns: 1fr 1fr; gap: 16px; }
.grid-3 { display: grid; grid-template-columns: 1fr 1fr 1fr; gap: 16px; }
@media (max-width: 800px) { .grid-2, .grid-3 { grid-template-columns: 1fr; } }
/* ── Tabs ─────────────────────────────────────────────────────────────── */
.tabs { display: flex; gap: 4px; margin-bottom: 20px; flex-wrap: wrap; }
.tab {
padding: 8px 18px; border-radius: 8px; font-size: 0.85rem; font-weight: 500;
cursor: pointer; border: 1px solid var(--border);
background: var(--surface); color: var(--dim);
transition: all 0.2s;
}
.tab:hover { color: var(--text); border-color: var(--primary); }
.tab.active {
background: var(--primary); color: var(--bg);
border-color: var(--primary); box-shadow: var(--glow);
}
/* ── Cards ────────────────────────────────────────────────────────────── */
.card {
background: var(--surface);
border: 1px solid var(--border);
border-radius: var(--r);
padding: 20px;
transition: border-color 0.3s, box-shadow 0.3s;
}
.card:hover { border-color: var(--primary); box-shadow: var(--glow); }
.card-title {
font-size: 0.7rem; font-weight: 600; letter-spacing: 0.1em;
color: var(--dim); text-transform: uppercase; margin-bottom: 12px;
}
.card-value {
font-size: 2.4rem; font-weight: 700; line-height: 1;
background: linear-gradient(135deg, var(--primary), var(--secondary));
-webkit-background-clip: text; -webkit-text-fill-color: transparent;
}
.card-sub { font-size: 0.8rem; color: var(--dim); margin-top: 6px; }
/* ── Progress bars ────────────────────────────────────────────────────── */
.bar-wrap { margin-top: 10px; }
.bar-label { display: flex; justify-content: space-between; font-size: 0.75rem; color: var(--dim); margin-bottom: 4px; }
.bar-track { height: 6px; background: var(--surface2); border-radius: 3px; overflow: hidden; }
.bar-fill {
height: 100%; border-radius: 3px;
background: linear-gradient(90deg, var(--primary), var(--secondary));
transition: width 0.6s ease;
}
/* ── Chart area ───────────────────────────────────────────────────────── */
.chart-wrap { position: relative; height: 160px; margin-top: 12px; }
canvas { width: 100% !important; }
/* ── Live indicators ──────────────────────────────────────────────────── */
.pulse {
display: inline-block; width: 8px; height: 8px; border-radius: 50%;
background: var(--secondary);
box-shadow: 0 0 0 0 var(--secondary);
animation: pulse-anim 1.5s infinite;
}
@keyframes pulse-anim {
0%   { box-shadow: 0 0 0 0 rgba(0,255,255,0.6); }
70%  { box-shadow: 0 0 0 8px rgba(0,255,255,0); }
100% { box-shadow: 0 0 0 0 rgba(0,255,255,0); }
}
/* ── Sections ─────────────────────────────────────────────────────────── */
.section { display: none; }
.section.active { display: block; }
.section-title {
font-size: 1.1rem; font-weight: 600; margin-bottom: 16px;
display: flex; align-items: center; gap: 8px;
}
.section-title::before {
content: ''; display: block;
width: 3px; height: 18px; border-radius: 2px;
background: linear-gradient(var(--primary), var(--secondary));
}
/* ── Form controls ────────────────────────────────────────────────────── */
.form-group { margin-bottom: 14px; }
label { display: block; font-size: 0.75rem; color: var(--dim); margin-bottom: 5px; font-weight: 500; }
input[type=text], input[type=password], input[type=number], select {
width: 100%; padding: 9px 12px;
background: var(--surface2); border: 1px solid var(--border);
border-radius: 8px; color: var(--text); font-size: 0.875rem;
font-family: 'Inter', sans-serif;
transition: border-color 0.2s, box-shadow 0.2s;
}
input:focus, select:focus {
outline: none; border-color: var(--primary);
box-shadow: 0 0 0 3px rgba(255,0,255,0.1);
}
input[type=range] {
width: 100%; accent-color: var(--primary);
}
.btn {
display: inline-flex; align-items: center; gap: 6px;
padding: 9px 20px; border-radius: 8px;
font-size: 0.875rem; font-weight: 600; cursor: pointer;
border: none; transition: all 0.2s;
}
.btn-primary {
background: var(--primary); color: var(--bg);
box-shadow: var(--glow);
}
.btn-primary:hover { filter: brightness(1.15); transform: translateY(-1px); }
.btn-secondary {
background: transparent; color: var(--secondary);
border: 1px solid var(--secondary);
}
.btn-secondary:hover { background: rgba(0,255,255,0.1); }
.btn-danger { background: #c82020; color: white; }
.btn-danger:hover { filter: brightness(1.2); }
.btn-row { display: flex; gap: 10px; flex-wrap: wrap; margin-top: 16px; }
/* ── Task list ────────────────────────────────────────────────────────── */
.task-item {
display: flex; align-items: center; gap: 10px;
padding: 10px 14px; margin-bottom: 6px;
background: var(--surface2); border-radius: 8px;
border: 1px solid var(--border);
transition: border-color 0.2s;
}
.task-item:hover { border-color: var(--primary); }
.task-check { width: 18px; height: 18px; accent-color: var(--secondary); cursor: pointer; }
.task-text { flex: 1; font-size: 0.875rem; }
.task-text.done { text-decoration: line-through; color: var(--dim); }
.task-del { background: none; border: none; color: var(--dim); cursor: pointer; font-size: 1.1rem; transition: color 0.2s; }
.task-del:hover { color: #c82020; }
/* ── Macro grid ───────────────────────────────────────────────────────── */
.macro-grid { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }
.macro-card {
background: var(--surface2); border: 1px solid var(--border);
border-radius: 10px; padding: 14px;
transition: border-color 0.2s;
}
.macro-card:hover { border-color: var(--secondary); }
.macro-icon { font-size: 1.5rem; margin-bottom: 6px; }
.macro-name { font-size: 0.8rem; font-weight: 600; margin-bottom: 8px; }
/* ── OTA ──────────────────────────────────────────────────────────────── */
.ota-drop {
border: 2px dashed var(--border); border-radius: 10px;
padding: 40px; text-align: center; cursor: pointer;
transition: all 0.2s; color: var(--dim);
}
.ota-drop:hover, .ota-drop.dragover {
border-color: var(--primary); color: var(--text);
background: rgba(255,0,255,0.05);
}
.ota-progress { display: none; margin-top: 14px; }
/* ── Forecast badge ───────────────────────────────────────────────────── */
.forecast-badge {
display: inline-block; padding: 5px 12px; border-radius: 20px;
font-size: 0.75rem; font-weight: 600;
background: var(--surface2); border: 1px solid var(--secondary);
color: var(--secondary); margin-top: 8px;
}
/* ── Trend indicator ─────────────────────────────────────────────────── */
.trend { font-size: 1.2rem; }
.trend.up   { color: var(--secondary); }
.trend.down { color: #ff4444; }
.trend.steady { color: var(--dim); }
/* ── Toast ────────────────────────────────────────────────────────────── */
#toast {
position: fixed; bottom: 24px; right: 24px; z-index: 999;
background: var(--surface); border: 1px solid var(--secondary);
border-radius: 10px; padding: 12px 20px;
font-size: 0.875rem; box-shadow: var(--glow2);
opacity: 0; transform: translateY(10px);
transition: all 0.3s; pointer-events: none;
}
#toast.show { opacity: 1; transform: translateY(0); }
</style>
</head>
<body>
<nav>
<div class="nav-logo">⚡ NanoDeck</div>
<div class="nav-status">
<div class="status-dot" id="wsDot"></div>
<span class="status-text" id="wsStatus">Connecting...</span>
<div class="theme-btns">
<button class="theme-btn active" data-t="cyberpunk" onclick="setTheme('cyberpunk')" title="Cyberpunk"></button>
<button class="theme-btn" data-t="nature"    onclick="setTheme('nature')"    title="Nature"></button>
<button class="theme-btn" data-t="minimal"   onclick="setTheme('minimal')"   title="Minimal"></button>
<button class="theme-btn" data-t="retro"     onclick="setTheme('retro')"     title="Retro"></button>
</div>
</div>
</nav>
<main>
<div class="tabs">
<div class="tab active" onclick="switchTab('live')">📡 Live</div>
<div class="tab" onclick="switchTab('tasks')">✅ Tasks</div>
<div class="tab" onclick="switchTab('macros')">⌨️ Macros</div>
<div class="tab" onclick="switchTab('settings')">⚙️ Settings</div>
<div class="tab" onclick="switchTab('ota')">🔄 OTA</div>
</div>
<div class="section active" id="tab-live">
<div class="section-title"><span class="pulse"></span> Live Sensor Data</div>
<div class="grid-3" style="margin-bottom:16px">
<div class="card">
<div class="card-title">Temperature</div>
<div class="card-value" id="val-temp">--.-</div>
<div class="card-sub">°C</div>
<div class="bar-wrap">
<div class="bar-track"><div class="bar-fill" id="bar-temp" style="width:0%"></div></div>
</div>
</div>
<div class="card">
<div class="card-title">Humidity</div>
<div class="card-value" id="val-humid">--</div>
<div class="card-sub">%</div>
<div class="bar-wrap">
<div class="bar-track"><div class="bar-fill" id="bar-humid" style="width:0%"></div></div>
</div>
</div>
<div class="card">
<div class="card-title">Pressure</div>
<div class="card-value" id="val-press">----</div>
<div class="card-sub">hPa &nbsp;<span class="trend steady" id="trend-arrow">—</span></div>
<div class="forecast-badge" id="forecast-badge">Calculating...</div>
</div>
</div>
<div class="grid-2" style="margin-bottom:16px">
<div class="card">
<div class="card-title">CPU Usage</div>
<div class="bar-wrap">
<div class="bar-label"><span>CPU</span><span id="val-cpu">--%</span></div>
<div class="bar-track"><div class="bar-fill" id="bar-cpu" style="width:0%"></div></div>
</div>
<div class="bar-wrap">
<div class="bar-label"><span>RAM</span><span id="val-ram">--%</span></div>
<div class="bar-track"><div class="bar-fill" id="bar-ram" style="width:0%;background:linear-gradient(90deg,var(--secondary),var(--accent))"></div></div>
</div>
<div class="bar-wrap">
<div class="bar-label"><span>Disk</span><span id="val-disk">--%</span></div>
<div class="bar-track"><div class="bar-fill" id="bar-disk" style="width:0%;background:linear-gradient(90deg,var(--accent),var(--primary))"></div></div>
</div>
</div>
<div class="card">
<div class="card-title">History Chart (Temp)</div>
<div class="chart-wrap">
<canvas id="histChart"></canvas>
</div>
</div>
</div>
</div>
<div class="section" id="tab-tasks">
<div class="section-title">Task Checklist</div>
<div class="card">
<div id="task-list"></div>
<div style="display:flex;gap:8px;margin-top:12px">
<input type="text" id="new-task-input" placeholder="Add new task..." maxlength="60" style="flex:1">
<button class="btn btn-primary" onclick="addTask()">+ Add</button>
</div>
<div class="btn-row">
<button class="btn btn-secondary" onclick="saveTasks()">💾 Save to Device</button>
</div>
</div>
</div>
<div class="section" id="tab-macros">
<div class="section-title">Macro Deck</div>
<div class="card">
<div class="macro-grid" id="macro-grid"></div>
<div class="btn-row">
<button class="btn btn-primary" onclick="saveMacros()">💾 Save Macros</button>
</div>
</div>
</div>
<div class="section" id="tab-settings">
<div class="section-title">Device Settings</div>
<div class="grid-2">
<div class="card">
<div class="card-title">WiFi</div>
<div class="form-group">
<label>SSID</label>
<input type="text" id="cfg-ssid" placeholder="Your WiFi name">
</div>
<div class="form-group">
<label>Password</label>
<input type="password" id="cfg-pass" placeholder="WiFi password">
</div>
</div>
<div class="card">
<div class="card-title" style="display:flex;justify-content:space-between;align-items:center;">
<span>Local Server</span>
<label style="display:flex;align-items:center;gap:6px;cursor:pointer;font-size:13px;">
<input type="checkbox" id="cfg-server-enabled" onchange="toggleServerFields()" style="width:auto;cursor:pointer;">
<span id="server-status-badge" style="font-weight:bold;color:var(--accent);">ON</span>
</label>
</div>
<div id="server-fields" style="transition:opacity 0.2s;">
<div class="form-group">
<label>Server IP</label>
<input type="text" id="cfg-ip" placeholder="192.168.1.12">
</div>
<div class="form-group">
<label>Port</label>
<input type="number" id="cfg-port" placeholder="8080" min="1" max="65535">
</div>
</div>
</div>
<div class="card">
<div class="card-title">Pomodoro</div>
<div class="form-group">
<label>Work duration (min)</label>
<input type="number" id="cfg-pom-work" min="1" max="90" placeholder="25">
</div>
<div class="form-group">
<label>Break duration (min)</label>
<input type="number" id="cfg-pom-break" min="1" max="30" placeholder="5">
</div>
</div>
<div class="card">
<div class="card-title">Display</div>
<div class="form-group">
<label>Brightness: <span id="brightness-val">80%</span></label>
<input type="range" id="cfg-brightness" min="64" max="255" value="200"
oninput="document.getElementById('brightness-val').textContent=Math.round(this.value/255*100)+'%'">
</div>
<div class="form-group">
<label>Theme</label>
<select id="cfg-theme">
<option value="0">Cyberpunk</option>
<option value="1">Nature</option>
<option value="2">Minimal</option>
<option value="3">Retro</option>
</select>
</div>
</div>
</div>
<div class="btn-row">
<button class="btn btn-primary" onclick="saveSettings()">💾 Save Settings</button>
</div>
</div>
<div class="section" id="tab-ota">
<div class="section-title">Firmware Update (OTA)</div>
<div class="card">
<p style="color:var(--dim);font-size:0.875rem;margin-bottom:16px">
Upload a new <code>.bin</code> firmware file compiled by PlatformIO.
The device will reboot automatically after a successful flash.
</p>
<div class="ota-drop" id="ota-drop" onclick="document.getElementById('ota-file').click()">
<div style="font-size:2rem;margin-bottom:8px">📦</div>
<div>Drop <code>.bin</code> here or click to browse</div>
<div style="font-size:0.75rem;margin-top:6px;color:var(--dim)" id="ota-filename">No file selected</div>
</div>
<input type="file" id="ota-file" accept=".bin" style="display:none" onchange="fileSelected(this)">
<div class="ota-progress" id="ota-progress">
<div class="bar-wrap">
<div class="bar-label"><span>Uploading...</span><span id="ota-pct">0%</span></div>
<div class="bar-track"><div class="bar-fill" id="ota-bar" style="width:0%"></div></div>
</div>
</div>
<div class="btn-row">
<button class="btn btn-primary" id="ota-btn" onclick="flashFirmware()" disabled>🔄 Flash Firmware</button>
</div>
</div>
</div>
</main>
<div id="toast"></div>
<script>
/* ── Theme switching ──────────────────────────────────────────────────── */
let currentTheme = 'cyberpunk';
const THEME_IDS = { cyberpunk:0, nature:1, minimal:2, retro:3 };
function setTheme(t) {
currentTheme = t;
document.documentElement.setAttribute('data-theme', t === 'cyberpunk' ? '' : t);
document.querySelectorAll('.theme-btn').forEach(b => {
b.classList.toggle('active', b.dataset.t === t);
});
// Push to device
fetch('/api/config', {
method: 'POST', headers: {'Content-Type':'application/json'},
body: JSON.stringify({ theme: THEME_IDS[t] })
});
}
/* ── Tab switching ────────────────────────────────────────────────────── */
function switchTab(id) {
document.querySelectorAll('.tab').forEach((t,i) => {
const tabs = ['live','tasks','macros','settings','ota'];
t.classList.toggle('active', tabs[i] === id);
});
document.querySelectorAll('.section').forEach(s => {
s.classList.toggle('active', s.id === 'tab-'+id);
});
if (id === 'tasks') renderTasks();
if (id === 'macros') renderMacros();
if (id === 'settings') loadSettings();
}
/* ── Toast ────────────────────────────────────────────────────────────── */
function toast(msg, dur=2500) {
const el = document.getElementById('toast');
el.textContent = msg; el.classList.add('show');
setTimeout(() => el.classList.remove('show'), dur);
}
/* ── WebSocket (live data) ───────────────────────────────────────────── */
let ws;
let tempHistory = [];
const MAX_HIST = 50;
function connectWS() {
ws = new WebSocket(`ws://${location.host}/ws`);
ws.onopen = () => {
document.getElementById('wsDot').classList.add('connected');
document.getElementById('wsStatus').textContent = 'Live';
};
ws.onclose = () => {
document.getElementById('wsDot').classList.remove('connected');
document.getElementById('wsStatus').textContent = 'Reconnecting...';
setTimeout(connectWS, 3000);
};
ws.onmessage = (ev) => {
try {
const d = JSON.parse(ev.data);
updateLive(d);
} catch(e) {}
};
}
function updateLive(d) {
if (d.temp    != null) { document.getElementById('val-temp').textContent  = d.temp.toFixed(1); document.getElementById('bar-temp').style.width  = Math.min(d.temp/50*100,100)+'%'; }
if (d.humidity!= null) { document.getElementById('val-humid').textContent = Math.round(d.humidity); document.getElementById('bar-humid').style.width = d.humidity+'%'; }
if (d.pressure!= null) { document.getElementById('val-press').textContent = Math.round(d.pressure); }
if (d.zambretti!= null) document.getElementById('forecast-badge').textContent = d.zambretti;
if (d.trend   != null) {
const el = document.getElementById('trend-arrow');
el.textContent = d.trend > 0 ? '↑' : d.trend < 0 ? '↓' : '—';
el.className = 'trend ' + (d.trend > 0 ? 'up' : d.trend < 0 ? 'down' : 'steady');
}
if (d.cpu  != null) { document.getElementById('val-cpu').textContent  = d.cpu.toFixed(0)+'%';  document.getElementById('bar-cpu').style.width  = d.cpu+'%'; }
if (d.ram  != null) { document.getElementById('val-ram').textContent  = d.ram.toFixed(0)+'%';  document.getElementById('bar-ram').style.width  = d.ram+'%'; }
if (d.disk != null) { document.getElementById('val-disk').textContent = d.disk.toFixed(0)+'%'; document.getElementById('bar-disk').style.width = d.disk+'%'; }
if (d.theme != null) {
const names = ['cyberpunk','nature','minimal','retro'];
if (names[d.theme] !== currentTheme) setTheme(names[d.theme]);
}
// History chart
if (d.temp != null) {
tempHistory.push(d.temp);
if (tempHistory.length > MAX_HIST) tempHistory.shift();
drawChart();
}
}
/* ── Mini chart (Canvas) ─────────────────────────────────────────────── */
function drawChart() {
const canvas = document.getElementById('histChart');
if (!canvas) return;
const ctx = canvas.getContext('2d');
const w = canvas.offsetWidth, h = canvas.offsetHeight || 140;
canvas.width = w * devicePixelRatio; canvas.height = h * devicePixelRatio;
ctx.scale(devicePixelRatio, devicePixelRatio);
const data = tempHistory;
if (data.length < 2) return;
const min = Math.min(...data) - 1, max = Math.max(...data) + 1;
const scaleX = w / (data.length - 1);
const scaleY = h / (max - min);
// Grid lines
ctx.strokeStyle = 'rgba(255,255,255,0.05)';
ctx.lineWidth = 1;
for (let i = 0; i < 4; i++) {
const y = h * i / 3;
ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke();
}
// Gradient fill
const grad = ctx.createLinearGradient(0, 0, 0, h);
grad.addColorStop(0, 'rgba(255,0,255,0.4)');
grad.addColorStop(1, 'rgba(255,0,255,0)');
ctx.beginPath();
data.forEach((v, i) => {
const x = i * scaleX, y = h - (v - min) * scaleY;
i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
});
ctx.lineTo((data.length-1)*scaleX, h); ctx.lineTo(0, h); ctx.closePath();
ctx.fillStyle = grad; ctx.fill();
// Line
ctx.beginPath();
data.forEach((v, i) => {
const x = i * scaleX, y = h - (v - min) * scaleY;
i === 0 ? ctx.moveTo(x, y) : ctx.lineTo(x, y);
});
ctx.strokeStyle = '#ff00ff'; ctx.lineWidth = 2;
ctx.shadowColor = '#ff00ff'; ctx.shadowBlur = 8; ctx.stroke();
ctx.shadowBlur = 0;
}
/* ── Config / Settings ───────────────────────────────────────────────── */
let cfg = {};
function toggleServerFields() {
const on = document.getElementById('cfg-server-enabled').checked;
const badge = document.getElementById('server-status-badge');
badge.textContent = on ? 'ON' : 'OFF';
badge.style.color = on ? 'var(--accent)' : 'var(--text-dim)';
document.getElementById('server-fields').style.opacity = on ? '1' : '0.4';
}
async function loadSettings() {
try {
const r = await fetch('/api/config');
cfg = await r.json();
document.getElementById('cfg-ssid').value   = cfg.ssid       || '';
document.getElementById('cfg-ip').value     = cfg.serverIP   || '';
document.getElementById('cfg-port').value   = cfg.serverPort || 8080;
document.getElementById('cfg-server-enabled').checked = cfg.serverEnabled !== false;
toggleServerFields();
document.getElementById('cfg-pom-work').value  = cfg.pomWork  || 25;
document.getElementById('cfg-pom-break').value = cfg.pomBreak || 5;
document.getElementById('cfg-brightness').value = cfg.brightness || 200;
document.getElementById('brightness-val').textContent = Math.round((cfg.brightness||200)/255*100)+'%';
document.getElementById('cfg-theme').value  = cfg.theme ?? 0;
} catch(e) { toast('⚠ Could not load config'); }
}
async function saveSettings() {
const body = {
ssid:          document.getElementById('cfg-ssid').value,
password:      document.getElementById('cfg-pass').value,
serverIP:      document.getElementById('cfg-ip').value,
serverPort:    parseInt(document.getElementById('cfg-port').value),
serverEnabled: document.getElementById('cfg-server-enabled').checked,
pomWork:       parseInt(document.getElementById('cfg-pom-work').value),
pomBreak:      parseInt(document.getElementById('cfg-pom-break').value),
brightness:    parseInt(document.getElementById('cfg-brightness').value),
theme:         parseInt(document.getElementById('cfg-theme').value),
};
try {
await fetch('/api/config', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify(body) });
toast('✅ Settings saved!');
} catch(e) { toast('⚠ Save failed'); }
}
/* ── Tasks ───────────────────────────────────────────────────────────── */
let tasks = [];
async function loadTasksData() {
if (Object.keys(cfg).length === 0) { const r = await fetch('/api/config'); cfg = await r.json(); }
tasks = (cfg.tasks || []).map(t => typeof t === 'string' ? {text:t, done:false} : t);
}
function renderTasks() {
loadTasksData().then(() => {
const list = document.getElementById('task-list');
if (tasks.length === 0) { list.innerHTML = '<p style="color:var(--dim);font-size:0.875rem">No tasks yet. Add one below!</p>'; return; }
list.innerHTML = tasks.map((t, i) => `
<div class="task-item">
<input type="checkbox" class="task-check" ${t.done?'checked':''} onchange="toggleTask(${i},this.checked)">
<span class="task-text ${t.done?'done':''}">${escapeHtml(t.text)}</span>
<button class="task-del" onclick="deleteTask(${i})">✕</button>
</div>
`).join('');
});
}
function toggleTask(i, done) { tasks[i].done = done; renderTasks(); }
function deleteTask(i) { tasks.splice(i,1); renderTasks(); }
function addTask() {
const inp = document.getElementById('new-task-input');
const text = inp.value.trim();
if (!text) return;
tasks.push({ text, done: false }); inp.value = '';
renderTasks();
}
async function saveTasks() {
cfg.tasks = tasks;
try {
await fetch('/api/config', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify(cfg) });
toast('✅ Tasks saved to device!');
} catch(e) { toast('⚠ Save failed'); }
}
/* ── Macros ──────────────────────────────────────────────────────────── */
function renderMacros() {
loadTasksData().then(() => {
const macros = cfg.macros || Array(6).fill({name:'',icon:'?',endpoint:'',active:false});
const grid = document.getElementById('macro-grid');
grid.innerHTML = macros.map((m, i) => `
<div class="macro-card">
<div style="display:flex;gap:8px;align-items:center;margin-bottom:8px">
<input type="text" placeholder="Icon" value="${escapeHtml(m.icon||'?')}"
id="m${i}-icon" style="width:48px;text-align:center;font-size:1.1rem">
<input type="text" placeholder="Name" value="${escapeHtml(m.name||'')}"
id="m${i}-name" style="flex:1">
</div>
<input type="text" placeholder="http://... endpoint" value="${escapeHtml(m.endpoint||'')}"
id="m${i}-ep" style="font-size:0.75rem;font-family:monospace">
<div style="margin-top:8px;display:flex;align-items:center;gap:8px">
<input type="checkbox" id="m${i}-act" ${m.active?'checked':''}>
<label for="m${i}-act" style="font-size:0.75rem;margin:0">Active</label>
</div>
</div>
`).join('');
});
}
async function saveMacros() {
const macros = [];
for (let i = 0; i < 6; i++) {
macros.push({
icon:     document.getElementById(`m${i}-icon`)?.value || '?',
name:     document.getElementById(`m${i}-name`)?.value || '',
endpoint: document.getElementById(`m${i}-ep`)?.value   || '',
active:   document.getElementById(`m${i}-act`)?.checked || false,
});
}
cfg.macros = macros;
try {
await fetch('/api/config', { method:'POST', headers:{'Content-Type':'application/json'}, body: JSON.stringify(cfg) });
toast('✅ Macros saved!');
} catch(e) { toast('⚠ Save failed'); }
}
/* ── OTA ─────────────────────────────────────────────────────────────── */
let otaFile = null;
function fileSelected(input) {
otaFile = input.files[0];
document.getElementById('ota-filename').textContent = otaFile ? otaFile.name + ` (${(otaFile.size/1024).toFixed(1)} kB)` : 'No file';
document.getElementById('ota-btn').disabled = !otaFile;
}
async function flashFirmware() {
if (!otaFile) return;
if (!confirm(`Flash ${otaFile.name}?\nThe device will reboot after upload.`)) return;
const prog = document.getElementById('ota-progress');
const bar  = document.getElementById('ota-bar');
const pct  = document.getElementById('ota-pct');
prog.style.display = 'block';
const xhr = new XMLHttpRequest();
xhr.upload.onprogress = (e) => {
const p = Math.round(e.loaded / e.total * 100);
bar.style.width = p+'%'; pct.textContent = p+'%';
};
xhr.onload = () => {
if (xhr.status === 200) toast('✅ Flash complete! Rebooting...', 4000);
else toast('⚠ OTA failed: ' + xhr.status);
prog.style.display = 'none';
};
xhr.onerror = () => { toast('⚠ Upload error'); prog.style.display = 'none'; };
xhr.open('POST', '/api/ota');
xhr.send(otaFile);
}
// Drag and drop
const drop = document.getElementById('ota-drop');
drop.addEventListener('dragover', e => { e.preventDefault(); drop.classList.add('dragover'); });
drop.addEventListener('dragleave', () => drop.classList.remove('dragover'));
drop.addEventListener('drop', e => {
e.preventDefault(); drop.classList.remove('dragover');
const f = e.dataTransfer.files[0];
if (f && f.name.endsWith('.bin')) {
otaFile = f;
document.getElementById('ota-filename').textContent = f.name;
document.getElementById('ota-btn').disabled = false;
}
});
/* ── Helpers ──────────────────────────────────────────────────────────── */
function escapeHtml(s) {
return String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;').replace(/>/g,'&gt;').replace(/"/g,'&quot;');
}
/* ── Init ─────────────────────────────────────────────────────────────── */
connectWS();
loadSettings();
</script>
</body>
</html>

)rawliteral";
