#pragma once
#include <Arduino.h>

const char INDEX_HTML[] PROGMEM = R"rawliteral(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<title>C3-Mini Motor Studio</title>
<style>
  :root {
    --bg: #0b0f19;
    --card: #131a2a;
    --card2: #1a2336;
    --border: #26324b;
    --text: #e6edf7;
    --muted: #8b9bb4;
    --accent: #38bdf8;
    --accent2: #818cf8;
    --good: #22c55e;
    --warn: #f59e0b;
    --danger: #ef4444;
  }
  * { box-sizing: border-box; margin: 0; padding: 0; font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", Roboto, sans-serif; }
  body { background: var(--bg); color: var(--text); min-height: 100vh; padding: 14px; display: flex; justify-content: center; }
  .app { width: 100%; max-width: 520px; display: flex; flex-direction: column; gap: 12px; }
  .header { background: var(--card); border: 1px solid var(--border); border-radius: 14px; padding: 14px 16px; display: flex; justify-content: space-between; align-items: center; }
  .title h1 { font-size: 1.15rem; font-weight: 700; letter-spacing: 0.3px; display: flex; align-items: center; gap: 8px; }
  .dot { width: 9px; height: 9px; border-radius: 50%; background: var(--good); box-shadow: 0 0 8px var(--good); display: inline-block; }
  .sub { font-size: 0.78rem; color: var(--muted); margin-top: 3px; }
  .led-btn { background: var(--card2); border: 1px solid var(--border); color: var(--text); padding: 8px 12px; border-radius: 10px; font-size: 0.8rem; font-weight: 600; cursor: pointer; transition: 0.15s; }
  .led-btn.on { background: rgba(56,189,248,0.18); border-color: var(--accent); color: var(--accent); box-shadow: 0 0 12px rgba(56,189,248,0.25); }
  .tabs { display: grid; grid-template-columns: repeat(3, 1fr); gap: 6px; background: var(--card); padding: 5px; border-radius: 12px; border: 1px solid var(--border); }
  .tab { background: transparent; border: none; color: var(--muted); padding: 9px 6px; border-radius: 8px; font-weight: 600; font-size: 0.85rem; cursor: pointer; transition: 0.15s; }
  .tab.active { background: var(--card2); color: var(--accent); border: 1px solid var(--border); }
  .panel { display: none; flex-direction: column; gap: 12px; }
  .panel.active { display: flex; }
  .card { background: var(--card); border: 1px solid var(--border); border-radius: 14px; padding: 14px; display: flex; flex-direction: column; gap: 12px; }
  .card-title { font-size: 0.82rem; text-transform: uppercase; letter-spacing: 0.8px; color: var(--muted); font-weight: 700; display: flex; justify-content: space-between; align-items: center; }
  .pos-box { background: var(--bg); border: 1px solid var(--border); border-radius: 10px; padding: 10px 14px; display: flex; justify-content: space-between; align-items: center; }
  .pos-val { font-size: 1.4rem; font-weight: 700; font-variant-numeric: tabular-nums; color: var(--accent); }
  .btn-row { display: grid; grid-template-columns: 1fr 1fr; gap: 8px; }
  .btn-row-3 { display: grid; grid-template-columns: 1fr auto 1fr; gap: 8px; }
  .btn { background: var(--card2); border: 1px solid var(--border); color: var(--text); padding: 12px 10px; border-radius: 10px; font-size: 0.92rem; font-weight: 600; cursor: pointer; user-select: none; -webkit-user-select: none; touch-action: manipulation; transition: transform 0.08s, background 0.15s; }
  .btn:active { transform: scale(0.97); }
  .btn.primary { background: linear-gradient(135deg, #0284c7, #4f46e5); border-color: transparent; }
  .btn.danger { background: rgba(239,68,68,0.16); border-color: rgba(239,68,68,0.5); color: #fca5a5; }
  .btn.active-state { background: rgba(34,197,94,0.18); border-color: var(--good); color: #86efac; }
  .btn.sm { padding: 7px 10px; font-size: 0.78rem; border-radius: 8px; }
  .chips { display: flex; flex-wrap: wrap; gap: 6px; }
  .chip { background: var(--bg); border: 1px solid var(--border); color: var(--muted); padding: 6px 10px; border-radius: 8px; font-size: 0.8rem; font-weight: 600; cursor: pointer; }
  .chip.sel { border-color: var(--accent); color: var(--accent); background: rgba(56,189,248,0.1); }
  .slider-wrap { display: flex; flex-direction: column; gap: 6px; }
  .slider-head { display: flex; justify-content: space-between; font-size: 0.85rem; }
  input[type=range] { width: 100%; accent-color: var(--accent); cursor: pointer; }
  .grid-2 { display: grid; grid-template-columns: 1fr 1fr; gap: 10px; }
  .field { display: flex; flex-direction: column; gap: 4px; }
  .field label { font-size: 0.76rem; color: var(--muted); }
  .field input, .field select { background: var(--bg); border: 1px solid var(--border); color: var(--text); padding: 8px 10px; border-radius: 8px; font-size: 0.9rem; width: 100%; }
  .status-pill { font-size: 0.75rem; padding: 3px 8px; border-radius: 999px; background: var(--bg); border: 1px solid var(--border); color: var(--muted); }
  .status-pill.run { color: var(--good); border-color: rgba(34,197,94,0.5); }
  .toast { position: fixed; bottom: 16px; left: 50%; transform: translateX(-50%); background: #1e293b; border: 1px solid var(--accent); color: var(--text); padding: 8px 16px; border-radius: 999px; font-size: 0.82rem; opacity: 0; pointer-events: none; transition: opacity 0.2s; z-index: 99; }
  .toast.show { opacity: 1; }
</style>
</head>
<body>
<div class="app">
  <div class="header">
    <div class="title">
      <h1><span class="dot" id="connDot"></span> C3-Mini Motor Studio</h1>
      <div class="sub" id="netInfo">Connecting...</div>
    </div>
    <button class="led-btn" id="ledBtn" onclick="toggleLed()">LED: OFF</button>
  </div>

  <div class="tabs">
    <button class="tab active" id="tab-stepper" onclick="switchMode('stepper')">Stepper</button>
    <button class="tab" id="tab-dc" onclick="switchMode('dc')">Dual DC</button>
    <button class="tab" id="tab-pins" onclick="switchMode('pins')">Pins / Setup</button>
  </div>

  <!-- STEPPER PANEL -->
  <div class="panel active" id="panel-stepper">
    <div class="card">
      <div class="card-title">
        <span>Position &amp; Motion</span>
        <span class="status-pill" id="motorState">IDLE</span>
      </div>
      <div class="pos-box">
        <div>
          <div style="font-size:0.75rem;color:var(--muted);">ESTIMATED STEPS</div>
          <div class="pos-val" id="posVal">0</div>
        </div>
        <div style="display:flex;gap:6px;">
          <button class="btn sm" onclick="zeroPos()">Zero</button>
          <button class="btn sm danger" onclick="releaseCoils()">Release Coils</button>
        </div>
      </div>

      <div class="btn-row-3">
        <button class="btn primary" onclick="stepMove(-1)">&#9664; Step Back</button>
        <button class="btn danger" onclick="stopAll()">STOP</button>
        <button class="btn primary" onclick="stepMove(1)">Step Fwd &#9654;</button>
      </div>

      <div class="btn-row">
        <button class="btn" onpointerdown="jog(-1)" onpointerup="stopAll()" onpointerleave="stopAll()" onpointercancel="stopAll()">&#9664;&#9664; Hold Jog Back</button>
        <button class="btn" onpointerdown="jog(1)" onpointerup="stopAll()" onpointerleave="stopAll()" onpointercancel="stopAll()">Hold Jog Fwd &#9654;&#9654;</button>
      </div>
    </div>

    <div class="card">
      <div class="card-title">Step Size &amp; Speed</div>
      <div class="chips" id="stepChips">
        <button class="chip" onclick="setSteps(10)">10</button>
        <button class="chip" onclick="setSteps(25)">25</button>
        <button class="chip sel" onclick="setSteps(50)">50</button>
        <button class="chip" onclick="setSteps(100)">100</button>
        <button class="chip" onclick="setSteps(200)">200</button>
        <button class="chip" onclick="setSteps(500)">500</button>
      </div>
      <div class="slider-wrap">
        <div class="slider-head"><span>Steps per click</span><b id="stepsLbl">50</b></div>
        <input type="range" id="stepsRange" min="1" max="1000" value="50" oninput="setSteps(this.value)">
      </div>
      <div class="slider-wrap">
        <div class="slider-head"><span>Step Delay (lower = faster)</span><b id="delayLbl">4 ms</b></div>
        <input type="range" id="delayRange" min="1" max="30" value="4" oninput="setDelay(this.value)">
      </div>
      <div class="btn-row">
        <button class="btn sm" id="halfStepBtn" onclick="toggleHalfStep()">Drive: Full-Step</button>
        <button class="btn sm" onclick="swapCoilA()">Flip Direction (Swap A)</button>
      </div>
    </div>

    <div class="card">
      <div class="card-title">Auto-Oscillate (Back &amp; Forth)</div>
      <div class="grid-2">
        <div class="field">
          <label>Stroke Steps</label>
          <input type="number" id="oscSteps" value="120" min="5" max="5000">
        </div>
        <div class="field">
          <label>Pause at Ends (ms)</label>
          <input type="number" id="oscPause" value="250" min="0" max="10000">
        </div>
      </div>
      <button class="btn" id="oscBtn" onclick="toggleOscillate()">Start Auto-Sweep</button>
    </div>
  </div>

  <!-- DUAL DC PANEL -->
  <div class="panel" id="panel-dc">
    <div class="card">
      <div class="card-title">Motor A (IN1 / IN2)</div>
      <div class="slider-wrap">
        <div class="slider-head"><span>Speed A</span><b id="pwmALbl">75%</b></div>
        <input type="range" id="pwmA" min="20" max="100" value="75" oninput="updateDcSpeed('A', this.value)">
      </div>
      <div class="btn-row-3">
        <button class="btn primary" onclick="dcCmd('A', -1)">&#9664; Rev</button>
        <button class="btn danger" onclick="dcCmd('A', 0)">Stop</button>
        <button class="btn primary" onclick="dcCmd('A', 1)">Fwd &#9654;</button>
      </div>
    </div>

    <div class="card">
      <div class="card-title">Motor B (IN3 / IN4)</div>
      <div class="slider-wrap">
        <div class="slider-head"><span>Speed B</span><b id="pwmBLbl">75%</b></div>
        <input type="range" id="pwmB" min="20" max="100" value="75" oninput="updateDcSpeed('B', this.value)">
      </div>
      <div class="btn-row-3">
        <button class="btn primary" onclick="dcCmd('B', -1)">&#9664; Rev</button>
        <button class="btn danger" onclick="dcCmd('B', 0)">Stop</button>
        <button class="btn primary" onclick="dcCmd('B', 1)">Fwd &#9654;</button>
      </div>
    </div>

    <div class="card">
      <div class="card-title">Both Motors Sync</div>
      <div class="btn-row">
        <button class="btn primary" onclick="dcBoth(1, 1)">Both Forward</button>
        <button class="btn primary" onclick="dcBoth(-1, -1)">Both Reverse</button>
        <button class="btn" onclick="dcBoth(1, -1)">Opposite (A+ / B-)</button>
        <button class="btn danger" onclick="stopAll()">STOP ALL</button>
      </div>
    </div>
  </div>

  <!-- PINS / SETUP PANEL -->
  <div class="panel" id="panel-pins">
    <div class="card">
      <div class="card-title">DRV8833 GPIO Pin Mapping</div>
      <div class="grid-2">
        <div class="field"><label>IN1 (Motor A+)</label><input type="number" id="pin1" value="5" min="0" max="21"></div>
        <div class="field"><label>IN2 (Motor A-)</label><input type="number" id="pin2" value="6" min="0" max="21"></div>
        <div class="field"><label>IN3 (Motor B+)</label><input type="number" id="pin3" value="7" min="0" max="21"></div>
        <div class="field"><label>IN4 (Motor B-)</label><input type="number" id="pin4" value="0" min="0" max="21"></div>
      </div>
      <div class="btn-row">
        <button class="btn primary" onclick="savePins()">Save &amp; Apply Pins</button>
        <button class="btn" onclick="resetPins()">Reset Defaults (5,6,7,0)</button>
      </div>
      <div style="font-size:0.78rem;color:var(--muted);line-height:1.45;">
        Tip: If a stepper motor only vibrates without moving, try swapping <b>IN2 &amp; IN3</b> or use the <b>Flip Direction</b> button on the Stepper tab. Remember to wire DRV8833 <b>SLP/ULT</b> to 3.3V if your board doesn't pull it high automatically.
      </div>
    </div>
  </div>
</div>

<div class="toast" id="toast"></div>

<script>
let state = {
  mode: 'stepper',
  steps: 50,
  delayMs: 4,
  halfStep: false,
  oscillating: false,
  led: false,
  dcDirA: 0,
  dcDirB: 0,
  pwmA: 75,
  pwmB: 75
};

function toast(msg) {
  const el = document.getElementById('toast');
  el.textContent = msg;
  el.classList.add('show');
  clearTimeout(el._t);
  el._t = setTimeout(() => el.classList.remove('show'), 1800);
}

async function api(url) {
  try {
    const r = await fetch(url);
    const data = await r.json();
    applyStatus(data);
    return data;
  } catch (e) {
    document.getElementById('connDot').style.background = 'var(--danger)';
  }
}

function applyStatus(d) {
  if (!d) return;
  document.getElementById('connDot').style.background = 'var(--good)';
  if (d.ip) {
    document.getElementById('netInfo').textContent = `${d.ssid || 'AP'} • ${d.ip} • c3-mini.local`;
  }
  if (typeof d.pos === 'number') {
    document.getElementById('posVal').textContent = d.pos;
  }
  if (typeof d.led === 'boolean') {
    state.led = d.led;
    const lb = document.getElementById('ledBtn');
    lb.textContent = d.led ? 'LED: ON' : 'LED: OFF';
    lb.classList.toggle('on', d.led);
  }
  if (typeof d.halfStep === 'boolean') {
    state.halfStep = d.halfStep;
    document.getElementById('halfStepBtn').textContent = d.halfStep ? 'Drive: Half-Step' : 'Drive: Full-Step';
  }
  if (typeof d.osc === 'boolean') {
    state.oscillating = d.osc;
    const ob = document.getElementById('oscBtn');
    ob.textContent = d.osc ? 'Stop Auto-Sweep' : 'Start Auto-Sweep';
    ob.classList.toggle('active-state', d.osc);
  }
  if (d.pins) {
    ['pin1','pin2','pin3','pin4'].forEach((id, i) => {
      const el = document.getElementById(id);
      if (document.activeElement !== el) el.value = d.pins[i];
    });
  }
  const stEl = document.getElementById('motorState');
  const active = d.running || d.osc || d.jog !== 0;
  stEl.textContent = d.osc ? 'SWEEPING' : (d.jog ? 'JOGGING' : (d.running ? 'MOVING' : 'IDLE'));
  stEl.classList.toggle('run', active);
}

function switchMode(m) {
  ['stepper','dc','pins'].forEach(t => {
    document.getElementById('tab-' + t).classList.toggle('active', t === m);
    document.getElementById('panel-' + t).classList.toggle('active', t === m);
  });
  if (m === 'stepper' || m === 'dc') {
    state.mode = m;
    api(`/api/mode?m=${m}`);
  }
}

function setSteps(v) {
  state.steps = parseInt(v, 10) || 50;
  document.getElementById('stepsRange').value = state.steps;
  document.getElementById('stepsLbl').textContent = state.steps;
  document.querySelectorAll('#stepChips .chip').forEach(c => {
    c.classList.toggle('sel', parseInt(c.textContent, 10) === state.steps);
  });
}

function setDelay(v) {
  state.delayMs = parseInt(v, 10) || 4;
  document.getElementById('delayLbl').textContent = state.delayMs + ' ms';
  api(`/api/stepper/speed?ms=${state.delayMs}`);
}

function stepMove(dir) {
  api(`/api/stepper/move?steps=${state.steps}&dir=${dir}&ms=${state.delayMs}`);
}

function jog(dir) {
  api(`/api/stepper/jog?dir=${dir}&ms=${state.delayMs}`);
}

function stopAll() {
  state.dcDirA = 0; state.dcDirB = 0;
  api('/api/stop');
}

function releaseCoils() {
  api('/api/release');
  toast('Coils released');
}

function zeroPos() {
  api('/api/stepper/zero');
  toast('Position reset to 0');
}

function toggleHalfStep() {
  api(`/api/stepper/half?en=${state.halfStep ? 0 : 1}`);
}

function toggleOscillate() {
  const s = document.getElementById('oscSteps').value || 120;
  const p = document.getElementById('oscPause').value || 250;
  api(`/api/stepper/osc?en=${state.oscillating ? 0 : 1}&steps=${s}&pause=${p}&ms=${state.delayMs}`);
}

function swapCoilA() {
  const p1 = document.getElementById('pin1').value;
  const p2 = document.getElementById('pin2').value;
  document.getElementById('pin1').value = p2;
  document.getElementById('pin2').value = p1;
  savePins();
}

function dcCmd(ch, dir) {
  if (ch === 'A') state.dcDirA = dir;
  else state.dcDirB = dir;
  const spd = ch === 'A' ? state.pwmA : state.pwmB;
  api(`/api/dc?ch=${ch}&dir=${dir}&spd=${spd}`);
}

function dcBoth(dA, dB) {
  state.dcDirA = dA; state.dcDirB = dB;
  api(`/api/dc/both?da=${dA}&db=${dB}&sa=${state.pwmA}&sb=${state.pwmB}`);
}

function updateDcSpeed(ch, val) {
  val = parseInt(val, 10);
  if (ch === 'A') {
    state.pwmA = val;
    document.getElementById('pwmALbl').textContent = val + '%';
    if (state.dcDirA !== 0) dcCmd('A', state.dcDirA);
  } else {
    state.pwmB = val;
    document.getElementById('pwmBLbl').textContent = val + '%';
    if (state.dcDirB !== 0) dcCmd('B', state.dcDirB);
  }
}

function savePins() {
  const p1 = document.getElementById('pin1').value;
  const p2 = document.getElementById('pin2').value;
  const p3 = document.getElementById('pin3').value;
  const p4 = document.getElementById('pin4').value;
  api(`/api/pins?p1=${p1}&p2=${p2}&p3=${p3}&p4=${p4}`);
  toast(`Pins saved: ${p1}, ${p2}, ${p3}, ${p4}`);
}

function resetPins() {
  document.getElementById('pin1').value = 5;
  document.getElementById('pin2').value = 6;
  document.getElementById('pin3').value = 7;
  document.getElementById('pin4').value = 0;
  savePins();
}

function toggleLed() {
  api(`/api/led?on=${state.led ? 0 : 1}`);
}

api('/api/status');
setInterval(() => api('/api/status'), 600);
</script>
</body>
</html>
)rawliteral";
