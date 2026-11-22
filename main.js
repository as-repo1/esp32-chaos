/* ====================================================================
   Chaos ESP32 Light — Smart Cinema & Music Reactive Studio
   Powered by WLED (Christian Schwinne / Aircoookie)
   ==================================================================== */

// Configuration & Default State
const defaultTargetIp = '10.187.80.233';

function sanitizeIp(ip) {
  if (!ip || ip === '0.0.0.0' || ip === 'localhost' || ip === '127.0.0.1' || ip === '[::]' || ip === '10.109.101.60') {
    return defaultTargetIp;
  }
  return ip.trim();
}

let detectedHost = defaultTargetIp;
try {
  const hn = typeof window !== 'undefined' && window.location ? window.location.hostname : '';
  if (hn && hn !== 'localhost' && hn !== '127.0.0.1' && hn !== '0.0.0.0' && hn !== '[::]' && hn.includes('.')) {
    detectedHost = hn;
  }
} catch (e) {}

let queryIp = '';
try {
  if (typeof window !== 'undefined' && window.location && window.location.search) {
    const urlParams = new URLSearchParams(window.location.search);
    if (urlParams.has('ip')) queryIp = urlParams.get('ip');
    else if (urlParams.has('target')) queryIp = urlParams.get('target');
    else if (urlParams.has('wled')) queryIp = urlParams.get('wled');
  }
} catch (e) {}

let initialIp = defaultTargetIp;
try {
  const stored = localStorage.getItem('wled_ip');
  const isDirectHost = (detectedHost && detectedHost !== defaultTargetIp);
  initialIp = sanitizeIp(queryIp || (isDirectHost ? detectedHost : (stored || detectedHost)));
  localStorage.setItem('wled_ip', initialIp);
} catch (e) {
  initialIp = queryIp || detectedHost || defaultTargetIp;
}

const APP_STATE = {
  ip: initialIp,
  ledCount: parseInt(localStorage.getItem('wled_led_count') || '59', 10),
  activeLedTarget: 'internal', // 'internal' (GPIO 48) or 'external' (WS2812B desk strip)
  activeSlot: 0,
  colors: [
    [255, 0, 85],   // Primary
    [0, 0, 0],      // Secondary
    [0, 0, 0]       // Tertiary
  ],
  brightness: 128,
  power: true,
  speed: 128,
  intensity: 128,
  currentFx: 0,
  currentPal: 0,
  effectsList: [],
  palettesList: [],
  presetsList: {},
  connected: false,
  ws: null,
  wsPingInterval: null,
  fps: 0,
  lastSendTime: 0,
  sendThrottleMs: 30 // ~33 FPS cap to protect ESP32 buffer
};

// Spectrum Color Themes (14 Curated Themes + Custom Mix)
const SPECTRUM_PALETTES = {
  cyberpunk: [
    [0, 242, 254],
    [99, 102, 241],
    [168, 85, 247],
    [236, 72, 153],
    [255, 0, 128]
  ],
  classicVu: [
    [16, 185, 129],
    [234, 179, 8],
    [249, 115, 22],
    [239, 68, 68]
  ],
  fire: [
    [120, 10, 0],
    [220, 50, 0],
    [255, 120, 0],
    [255, 200, 20],
    [255, 255, 180]
  ],
  ocean: [
    [15, 23, 42],
    [6, 182, 212],
    [56, 189, 248],
    [167, 243, 208],
    [255, 255, 255]
  ],
  synthwave: [
    [88, 28, 135],
    [217, 70, 239],
    [244, 63, 94],
    [249, 115, 22]
  ],
  rainbow: [
    [255, 0, 0],
    [255, 127, 0],
    [255, 255, 0],
    [0, 255, 0],
    [0, 255, 255],
    [0, 0, 255],
    [148, 0, 211]
  ],
  matrix: [
    [0, 20, 0],
    [0, 100, 15],
    [0, 255, 65],
    [160, 255, 180],
    [255, 255, 255]
  ],
  aurora: [
    [5, 46, 68],
    [13, 148, 136],
    [16, 185, 129],
    [139, 92, 246],
    [236, 72, 153]
  ],
  toxicSunset: [
    [20, 250, 40],
    [250, 255, 0],
    [255, 0, 128],
    [120, 0, 255]
  ],
  bloodMoon: [
    [25, 0, 0],
    [139, 0, 0],
    [220, 20, 60],
    [255, 99, 71],
    [255, 215, 0]
  ],
  vaporwave: [
    [168, 230, 207],
    [253, 211, 193],
    [255, 170, 165],
    [255, 139, 148],
    [197, 163, 255]
  ],
  deepSpace: [
    [5, 0, 20],
    [45, 10, 80],
    [110, 20, 140],
    [0, 180, 216],
    [240, 240, 255]
  ],
  solarFlare: [
    [60, 0, 0],
    [180, 20, 0],
    [255, 100, 0],
    [255, 220, 50],
    [255, 255, 255]
  ],
  iceMint: [
    [10, 40, 60],
    [0, 200, 180],
    [64, 255, 220],
    [200, 255, 245],
    [255, 255, 255]
  ],
  custom: [
    [255, 0, 85],
    [0, 242, 254],
    [168, 85, 247]
  ]
};

function samplePalette(paletteName, pos) {
  const pal = SPECTRUM_PALETTES[paletteName] || SPECTRUM_PALETTES.cyberpunk;
  pos = Math.max(0, Math.min(1, pos));
  const scaled = pos * (pal.length - 1);
  const idx = Math.floor(scaled);
  const frac = scaled - idx;

  if (idx >= pal.length - 1) return pal[pal.length - 1];

  const c1 = pal[idx];
  const c2 = pal[idx + 1];

  return [
    Math.round(c1[0] + (c2[0] - c1[0]) * frac),
    Math.round(c1[1] + (c2[1] - c1[1]) * frac),
    Math.round(c1[2] + (c2[2] - c1[2]) * frac)
  ];
}


// ====================================================================
// WLED Communication Layer (WebSocket + REST fallback)
// ====================================================================
class WLEDClient {
  constructor(ip) {
    this.ip = ip;
    this.ws = null;
    this.reconnectTimer = null;
    this.pingTimer = null;
    this.pendingPayload = null;
    this.isThrottling = false;
    this.lastSendTime = 0;
  }

  setIp(ip) {
    this.ip = sanitizeIp(ip);
    APP_STATE.ip = this.ip;
    try { localStorage.setItem('wled_ip', this.ip); } catch (e) {}
    this.disconnect();
    this.connect();
    this.fetchInitialData();
  }

  connect() {
    this.ip = sanitizeIp(this.ip);
    APP_STATE.ip = this.ip;
    clearTimeout(this.reconnectTimer);
    clearInterval(this.pingTimer);

    const wsUrl = `ws://${this.ip}:81/`;
    updateStatus('Connecting...', false);

    try {
      this.ws = new WebSocket(wsUrl);
      this.ws.binaryType = 'arraybuffer';

      this.ws.onopen = () => {
        APP_STATE.connected = true;
        updateStatus('Connected', true);
        showToast('Connected to ESP32 at ' + this.ip);
        this.fetchState();
        this.startPing();
      };

      this.ws.onmessage = (event) => {
        if (typeof event.data === 'string') {
          try {
            const data = JSON.parse(event.data);
            if (data.state) this.handleStateUpdate(data.state);
            if (data.info) this.handleInfoUpdate(data.info);
          } catch (e) {}
        }
      };

      this.ws.onerror = () => {
        updateStatus('Error', false);
      };

      this.ws.onclose = () => {
        APP_STATE.connected = false;
        updateStatus('Disconnected', false);
        this.reconnectTimer = setTimeout(() => this.connect(), 4000);
      };
    } catch (e) {
      updateStatus('Disconnected', false);
      this.reconnectTimer = setTimeout(() => this.connect(), 4000);
    }
  }

  disconnect() {
    clearTimeout(this.reconnectTimer);
    clearInterval(this.pingTimer);
    if (this.ws) {
      this.ws.onclose = null;
      this.ws.close();
      this.ws = null;
    }
    APP_STATE.connected = false;
    updateStatus('Disconnected', false);
  }

  startPing() {
    this.pingTimer = setInterval(() => {
      // Avoid competing HTTP queries when active high-frequency movie or music streaming is running
      if (window._movieSync?.active || window._musicSync?.active) return;
      if (this.ws && this.ws.readyState === WebSocket.OPEN) {
        const start = performance.now();
        fetch(`http://${this.ip}/json/info`, { signal: AbortSignal.timeout(2000) })
          .then(() => {
            const ms = Math.round(performance.now() - start);
            const pingEl = document.getElementById('pingBadge');
            if (pingEl) pingEl.textContent = `${ms} ms`;
          })
          .catch(() => {});
      }
    }, 10000);
  }

  async fetchInitialData() {
    try {
      const stateRes = await fetch(`http://${this.ip}/json/state`);
      const state = await stateRes.json();
      this.handleStateUpdate(state);

      const infoRes = await fetch(`http://${this.ip}/json/info`);
      const info = await infoRes.json();
      this.handleInfoUpdate(info);

      const effRes = await fetch(`http://${this.ip}/json/eff`);
      APP_STATE.effectsList = await effRes.json();
      renderEffectsGrid(APP_STATE.effectsList);

      const palRes = await fetch(`http://${this.ip}/json/pal`);
      APP_STATE.palettesList = await palRes.json();
      renderPalettesGrid(APP_STATE.palettesList);

      await this.fetchPresets();
      if (typeof oledStudio !== 'undefined' && oledStudio.fetchSettings) {
        oledStudio.fetchSettings();
      }
      if (typeof colorCalibrationStudio !== 'undefined' && colorCalibrationStudio.fetchSettings) {
        colorCalibrationStudio.fetchSettings();
      }
    } catch (err) {
      console.warn('Failed to load initial WLED data via REST:', err);
    }
  }

  async fetchState() {
    try {
      const res = await fetch(`http://${this.ip}/json/state`);
      const state = await res.json();
      this.handleStateUpdate(state);
    } catch (e) {}
  }

  handleStateUpdate(state) {
    if (state.on !== undefined) {
      APP_STATE.power = state.on;
      updatePowerUI(state.on);
    }
    if (state.bri !== undefined) {
      APP_STATE.brightness = state.bri;
      updateBrightnessUI(state.bri);
    }
    if (state.udpn) {
      updateSyncUI(state.udpn.send, state.udpn.recv);
    }
    if (state.seg && state.seg[0]) {
      const seg = state.seg[0];
      if (seg.col && seg.col.length > 0 && (!window._movieSync || !window._movieSync.active) && (!window._musicSync || !window._musicSync.active)) {
        APP_STATE.colors[0] = seg.col[0].slice(0, 3);
        if (seg.col[1]) APP_STATE.colors[1] = seg.col[1].slice(0, 3);
        if (seg.col[2]) APP_STATE.colors[2] = seg.col[2].slice(0, 3);
        updateColorSlotsUI();
        colorWheel.setColorRGB(...APP_STATE.colors[APP_STATE.activeSlot]);
      }
      if (seg.fx !== undefined) {
        APP_STATE.currentFx = seg.fx;
        highlightActiveEffect(seg.fx);
      }
      if (seg.pal !== undefined) {
        APP_STATE.currentPal = seg.pal;
        highlightActivePalette(seg.pal);
      }
      if (seg.sx !== undefined) {
        APP_STATE.speed = seg.sx;
        document.getElementById('sliderSpeed').value = seg.sx;
        document.getElementById('speedValText').textContent = seg.sx;
      }
      if (seg.ix !== undefined) {
        APP_STATE.intensity = seg.ix;
        document.getElementById('sliderIntensity').value = seg.ix;
        document.getElementById('intensityValText').textContent = seg.ix;
      }
    }
  }

  handleInfoUpdate(info) {
    if (info.ver) document.getElementById('diagVer').textContent = info.ver;
    if (info.name) document.getElementById('diagName').textContent = info.name;
    if (info.wifi && info.wifi.rssi !== undefined) {
      document.getElementById('diagWifi').textContent = `${info.wifi.rssi} dBm`;
    }
    if (info.leds) {
      if (info.leds.count) {
        APP_STATE.ledCount = info.leds.count;
        document.getElementById('ledCountBadge').textContent = info.leds.count;
        document.getElementById('ledCountInput').value = info.leds.count;
        virtualStrip.resize(info.leds.count);
        if (window._movieSync) window._movieSync.renderDivisionControls();
      }
      if (info.leds.pwr !== undefined) {
        document.getElementById('diagPower').textContent = `${info.leds.pwr} mA`;
      }
      if (info.leds.fps !== undefined) {
        document.getElementById('diagFps').textContent = `${info.leds.fps} FPS`;
        document.getElementById('fpsDisplay').textContent = `${info.leds.fps} FPS`;
      }
    }
    document.getElementById('diagWs').textContent = APP_STATE.connected ? 'Active (WebSocket)' : 'Offline';

    // Update Multi-Device Hub cards
    const devNameEl = document.getElementById('activeDevName');
    if (devNameEl) devNameEl.textContent = info.name || 'WLED Controller';
    const devIpEl = document.getElementById('activeDevIp');
    if (devIpEl) devIpEl.textContent = this.ip;
    const devArchEl = document.getElementById('activeDevArch');
    if (devArchEl) devArchEl.textContent = (info.arch || 'ESP32').toUpperCase();
    const devLedsEl = document.getElementById('activeDevLeds');
    if (devLedsEl) devLedsEl.textContent = `${info.leds?.count || 60} LEDs`;
    const devRssiEl = document.getElementById('activeDevRssi');
    if (devRssiEl) devRssiEl.textContent = `${info.wifi?.rssi || -53} dBm`;

    const wifiSsidEl = document.getElementById('currentWifiSsidDisplay');
    if (wifiSsidEl) wifiSsidEl.textContent = 'pk';
    const wifiIpEl = document.getElementById('currentWifiIpDisplay');
    if (wifiIpEl) wifiIpEl.textContent = info.ip || this.ip;
    const wifiSigEl = document.getElementById('currentWifiSignalDisplay');
    if (wifiSigEl) wifiSigEl.textContent = `${info.wifi?.signal || 94}% (${info.wifi?.rssi || -53} dBm)`;
  }

  async fetchNodes() {
    try {
      const res = await fetch(`http://${this.ip}/json/nodes`, { signal: AbortSignal.timeout(3000) });
      const data = await res.json();
      renderDiscoveredNodes(data.nodes || []);
    } catch (e) {
      renderDiscoveredNodes([]);
    }
  }

  setUdpSync(send, recv) {
    this.send({
      udpn: { send: send, recv: recv }
    }, true);
    updateSyncUI(send, recv);
    showToast(`UDP Broadcast Sync: ${send ? 'ENABLED (Broadcasting to all lights)' : 'DISABLED'}`);
  }

  async testSyncPulse() {
    showToast('Triggering Sync Flash Test across all network lights...');
    const originalBri = APP_STATE.brightness;
    this.send({ on: true, bri: 255, seg: { col: [[255, 255, 255]], fx: 0 } }, true);
    setTimeout(() => {
      this.send({ on: APP_STATE.power, bri: originalBri, seg: { col: APP_STATE.colors, fx: APP_STATE.currentFx } }, true);
    }, 900);
  }

  async saveWifi(ssid, password) {
    try {
      const res = await fetch(`http://${this.ip}/json/cfg`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({
          nw: {
            ins: [
              { ssid: ssid, pswd: password }
            ]
          }
        })
      });
      const data = await res.json();
      if (data.success) {
        showToast(`Wi-Fi credentials saved! Default: ${ssid} / ${password}`);
        const feedback = document.getElementById('wifiSaveFeedback');
        if (feedback) feedback.textContent = `Saved! Wi-Fi set to "${ssid}". ESP32 will connect automatically.`;
      }
    } catch (err) {
      showToast('Error saving Wi-Fi settings');
    }
  }

  async fetchPresets() {
    try {
      const res = await fetch(`http://${this.ip}/presets.json?_t=${Date.now()}`);
      APP_STATE.presetsList = await res.json();
      renderPresetsList(APP_STATE.presetsList);
      updatePresetSlotOptions();
      return APP_STATE.presetsList;
    } catch (err) {
      console.warn('Failed to load presets.json:', err);
      return null;
    }
  }

  async savePreset(slotId, name, options = { ib: true, sb: false }) {
    const payload = {
      psave: parseInt(slotId, 10),
      n: name || `Preset ${slotId}`,
      ib: options.ib !== undefined ? !!options.ib : true,
      sb: options.sb !== undefined ? !!options.sb : false
    };
    try {
      const res = await fetch(`http://${this.ip}/json/state`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(payload)
      });
      const data = await res.json();
      if (data.success) {
        showToast(`Preset #${slotId} ("${name}") saved to ESP32!`);
        await this.fetchPresets();
        return true;
      }
    } catch (err) {
      console.error('Failed to save preset:', err);
      showToast('Error saving preset to ESP32');
    }
    return false;
  }

  async deletePreset(slotId) {
    try {
      const res = await fetch(`http://${this.ip}/json/state`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify({ pdel: parseInt(slotId, 10) })
      });
      const data = await res.json();
      if (data.success) {
        showToast(`Deleted Preset #${slotId} from ESP32`);
        await this.fetchPresets();
        return true;
      }
    } catch (err) {
      console.error('Failed to delete preset:', err);
      showToast('Error deleting preset');
    }
    return false;
  }

  applyPreset(slotId) {
    this.send({ ps: parseInt(slotId, 10) }, true);
    showToast(`Loaded Preset #${slotId}`);
    highlightActivePreset(slotId);
  }

  send(payload, immediate = false) {
    if (immediate) {
      this._transmit(payload);
      return;
    }

    // Direct path for pre-paced stream packets (Movie Sync & Music Sync)
    if (payload.isStream) {
      this._transmit(payload);
      return;
    }

    this.pendingPayload = { ...(this.pendingPayload || {}), ...payload };
    const now = performance.now();
    const elapsed = now - this.lastSendTime;

    if (elapsed >= APP_STATE.sendThrottleMs) {
      this._flush();
    } else if (!this.isThrottling) {
      this.isThrottling = true;
      setTimeout(() => {
        this.isThrottling = false;
        this._flush();
      }, Math.max(0, APP_STATE.sendThrottleMs - elapsed));
    }
  }

  _flush() {
    if (!this.pendingPayload) return;
    const payload = this.pendingPayload;
    this.pendingPayload = null;
    this.lastSendTime = performance.now();
    this._transmit(payload);
  }

  _transmit(payload) {
    this.ip = sanitizeIp(this.ip);
    APP_STATE.ip = this.ip;
    if (this.ws && this.ws.readyState === WebSocket.OPEN) {
      if (this.ws.bufferedAmount > 2048) {
        if (payload.isStream || payload.seg?.i) {
          return; // Drop frame gracefully
        }
      }
      try {
        this.ws.send(JSON.stringify(payload));
        return;
      } catch (e) {}
    }

    // NEVER fallback to HTTP POST for streaming frames!
    // Firing 30 HTTP POSTs/sec to an ESP32 web server causes socket exhaustion and LED flicker.
    if (payload.isStream || payload.seg?.i) {
      return;
    }

    // Direct HTTP POST fallback when WebSocket is not connected (for discrete button actions only)
    fetch(`http://${this.ip}/json/state`, {
      method: 'POST',
      headers: { 'Content-Type': 'application/json' },
      body: JSON.stringify(payload),
      signal: AbortSignal.timeout(1000)
    }).catch(() => {});
  }
}

const wled = new WLEDClient(APP_STATE.ip);


// ====================================================================
// Interactive Canvas Color Wheel
// ====================================================================
class CanvasColorWheel {
  constructor(canvasId) {
    this.canvasId = canvasId;
    this.canvas = null;
    this.ctx = null;
    this.radius = 100;
    this.center = 100;
    this.isDragging = false;
    this.currentHue = 340;
    this.currentSat = 1.0;
    this.currentVal = 1.0;
  }

  init() {
    this.canvas = document.getElementById(this.canvasId);
    if (!this.canvas) return;
    this.ctx = this.canvas.getContext('2d');
    this.radius = this.canvas.width / 2;
    this.center = this.radius;

    this.drawWheel();

    const handlePointer = (e) => {
      if (!this.canvas) return;
      const rect = this.canvas.getBoundingClientRect();
      const x = (e.clientX || (e.touches && e.touches[0].clientX)) - rect.left - this.center;
      const y = (e.clientY || (e.touches && e.touches[0].clientY)) - rect.top - this.center;
      const dist = Math.sqrt(x * x + y * y);

      if (dist <= this.radius || this.isDragging) {
        let angle = Math.atan2(y, x) * (180 / Math.PI);
        if (angle < 0) angle += 360;

        this.currentHue = angle;
        this.currentSat = Math.min(1.0, dist / this.radius);

        const [r, g, b] = hsvToRgb(this.currentHue, this.currentSat, this.currentVal);
        updateActiveColor(r, g, b, true);
      }
    };

    this.canvas.addEventListener('mousedown', (e) => {
      this.isDragging = true;
      handlePointer(e);
    });

    window.addEventListener('mousemove', (e) => {
      if (this.isDragging) handlePointer(e);
    });

    window.addEventListener('mouseup', () => {
      this.isDragging = false;
    });

    this.canvas.addEventListener('touchstart', (e) => {
      this.isDragging = true;
      handlePointer(e);
      e.preventDefault();
    }, { passive: false });

    window.addEventListener('touchmove', (e) => {
      if (this.isDragging) {
        handlePointer(e);
        e.preventDefault();
      }
    }, { passive: false });

    window.addEventListener('touchend', () => {
      this.isDragging = false;
    });
  }

  drawWheel() {
    if (!this.canvas || !this.ctx) return;
    const imgData = this.ctx.createImageData(this.canvas.width, this.canvas.height);
    const data = imgData.data;

    for (let y = 0; y < this.canvas.height; y++) {
      for (let x = 0; x < this.canvas.width; x++) {
        const dx = x - this.center;
        const dy = y - this.center;
        const dist = Math.sqrt(dx * dx + dy * dy);
        const idx = (y * this.canvas.width + x) * 4;

        if (dist <= this.radius) {
          let angle = Math.atan2(dy, dx) * (180 / Math.PI);
          if (angle < 0) angle += 360;

          const sat = dist / this.radius;
          const [r, g, b] = hsvToRgb(angle, sat, 1.0);

          data[idx] = r;
          data[idx + 1] = g;
          data[idx + 2] = b;
          data[idx + 3] = 255;
        } else {
          data[idx + 3] = 0;
        }
      }
    }

    this.ctx.putImageData(imgData, 0, 0);
  }

  setColorRGB(r, g, b) {
    const [h, s, v] = rgbToHsv(r, g, b);
    this.currentHue = h;
    this.currentSat = s;
    this.currentVal = v;
    updateCenterPreview(r, g, b);
  }
}

const colorWheel = new CanvasColorWheel('colorWheelCanvas');


// ====================================================================
// Virtual LED Strip Visualizer Canvas
// ====================================================================
class VirtualStripVisualizer {
  constructor(canvasId, count = 60) {
    this.canvasId = canvasId;
    this.canvas = null;
    this.ctx = null;
    this.count = count;
    this.leds = new Array(count).fill([255, 0, 85]);
    this.animating = false;
  }

  init() {
    this.canvas = document.getElementById(this.canvasId);
    if (!this.canvas) return;
    this.ctx = this.canvas.getContext('2d');
    if (this.animating) return;
    this.animating = true;
    const loop = () => {
      this.draw();
      requestAnimationFrame(loop);
    };
    requestAnimationFrame(loop);
  }

  resize(newCount) {
    this.count = newCount;
    this.leds = new Array(newCount).fill(APP_STATE.colors[0] || [255, 0, 85]);
  }

  setUniformColor(r, g, b) {
    for (let i = 0; i < this.count; i++) {
      this.leds[i] = [r, g, b];
    }
  }

  setMultiLed(ledArray) {
    for (let i = 0; i < Math.min(this.count, ledArray.length); i++) {
      this.leds[i] = ledArray[i];
    }
  }

  draw() {
    if (!this.canvas || !this.ctx) return;
    const w = this.canvas.width;
    const h = this.canvas.height;
    this.ctx.clearRect(0, 0, w, h);

    const step = w / this.count;
    const radius = Math.max(2, Math.min(6, (step - 1) / 2));
    const centerY = h / 2;

    for (let i = 0; i < this.count; i++) {
      const [r, g, b] = this.leds[i] || [0, 0, 0];
      const cx = (i + 0.5) * step;

      const glowGrad = this.ctx.createRadialGradient(cx, centerY, 1, cx, centerY, radius * 2.5);
      glowGrad.addColorStop(0, `rgba(${r}, ${g}, ${b}, 0.8)`);
      glowGrad.addColorStop(1, 'rgba(0, 0, 0, 0)');
      this.ctx.fillStyle = glowGrad;
      this.ctx.beginPath();
      this.ctx.arc(cx, centerY, radius * 2.5, 0, Math.PI * 2);
      this.ctx.fill();

      this.ctx.fillStyle = `rgb(${r}, ${g}, ${b})`;
      this.ctx.beginPath();
      this.ctx.arc(cx, centerY, radius, 0, Math.PI * 2);
      this.ctx.fill();
    }
  }
}

const virtualStrip = new VirtualStripVisualizer('virtualStripCanvas', APP_STATE.ledCount);


// ====================================================================
// Movie / Screen Sync Engine (Next-Gen Multi-Zone Ambilight)
// ====================================================================
// TAB 2: MOVIE SYNC (CINEMA AMBILIGHT ENGINE WITH MULTI-ZONE & RATIO DIVISION)
// ====================================================================
class MovieSyncEngine {
  constructor() {
    this.stream = null;
    this.video = null;
    this.sampleCanvas = document.createElement('canvas');
    this.sampleCtx = this.sampleCanvas.getContext('2d', { willReadFrequently: true });
    this.sampleCanvas.width = 160;
    this.sampleCanvas.height = 90;

    this.active = false;
    // Modes: '3-edges', '3-cols', '4-edges', '2-sides', 'dominant', 'average'
    this.mode = localStorage.getItem('ambilight_mode') || '3-edges';
    this.smoothing = 0.35;
    this.saturation = 1.5;
    this.blackFloor = 0;
    this.letterboxFilter = true;
    this.letterboxSensitivity = parseInt(localStorage.getItem('ambilight_letterbox_sens') || '25', 10);
    this.dangerStrobeEnabled = localStorage.getItem('ambilight_danger_strobe') === 'true';
    this.dangerSensitivity = parseFloat(localStorage.getItem('ambilight_danger_sens') || '2.2');
    this.dangerHz = parseInt(localStorage.getItem('ambilight_danger_hz') || '8', 10);
    this.fastEdgeBoost = localStorage.getItem('ambilight_fast_edge') === 'true';
    this.dangerTriggerUntil = 0;
    this.antiFlickerEnabled = localStorage.getItem('ambilight_anti_flicker') !== 'false';
    this.deadbandThreshold = parseInt(localStorage.getItem('ambilight_deadband') || '6', 10);
    this.sceneCutSnapEnabled = localStorage.getItem('ambilight_scene_cut_snap') !== 'false';
    this.lastAmbilightSendTime = 0;
    this.activeProfile = localStorage.getItem('ambilight_profile') || 'cinema';
    this.lastFrameAvgRGB = [0, 0, 0];
    this.effectiveSmoothing = 0.35;
    this.effectiveSaturation = 1.5;
    this.wiringDirection = localStorage.getItem('ambilight_wiring') || 'cw';

    // Safe parsing helper to protect against corrupted localStorage
    const safeParseRatio = (key, fallback) => {
      try {
        const item = localStorage.getItem(key);
        if (!item) return fallback;
        const parsed = JSON.parse(item);
        return Array.isArray(parsed) && parsed.length > 0 ? parsed : fallback;
      } catch (e) {
        return fallback;
      }
    };

    // Proportions / parts per section for multi-zone modes (Default 3-4-2 for 3-edges as requested)
    this.zoneRatios = {
      '3-edges': safeParseRatio('ambilight_ratios_3edges', [3, 4, 2]),
      '3-cols': safeParseRatio('ambilight_ratios_3cols', [1, 1, 1]),
      '4-edges': safeParseRatio('ambilight_ratios_4edges', [7, 3, 7, 3]),
      '2-sides': safeParseRatio('ambilight_ratios_2sides', [1, 1])
    };

    this.currentRGB = [0, 0, 0];
    this.zoneColors = {
      top: [0, 0, 0],
      right: [0, 0, 0],
      bottom: [0, 0, 0],
      left: [0, 0, 0],
      colLeft: [0, 0, 0],
      colCenter: [0, 0, 0],
      colRight: [0, 0, 0]
    };

    this.sampleCounter = 0;
    this.lastSampleRateTime = performance.now();
  }

  init() {
    this.video = document.getElementById('screenVideoElement');

    // Event delegation on container - works reliably across all devices, touch and click
    const modeSelectContainer = document.getElementById('ambilightModeSelect');
    if (modeSelectContainer) {
      modeSelectContainer.addEventListener('click', (e) => {
        const btn = e.target.closest('.zone-mode-btn');
        if (btn && btn.dataset.mode) {
          e.preventDefault();
          this.setMode(btn.dataset.mode);
        }
      });
    }

    // Direct listener and active class setup on each button
    document.querySelectorAll('#ambilightModeSelect .zone-mode-btn').forEach(btn => {
      const isMatch = btn.dataset.mode === this.mode;
      btn.classList.toggle('active', isMatch);
      btn.setAttribute('aria-pressed', isMatch ? 'true' : 'false');
      btn.addEventListener('click', (e) => {
        e.preventDefault();
        this.setMode(btn.dataset.mode);
      });
    });

    // Strip wiring select
    const wiringSelect = document.getElementById('wiringSelect');
    if (wiringSelect) {
      wiringSelect.addEventListener('change', (e) => {
        this.wiringDirection = e.target.value;
        try { localStorage.setItem('ambilight_wiring', e.target.value); } catch (err) {}
        showToast(`Wiring Sequence: ${e.target.options[e.target.selectedIndex].text}`);
      });
    }

    // Custom Division Ratio input
    const applyBtn = document.getElementById('btnApplyCustomRatio');
    const ratioInput = document.getElementById('customRatioInput');
    if (applyBtn && ratioInput) {
      applyBtn.addEventListener('click', () => {
        this.applyCustomRatio(ratioInput.value);
      });
      ratioInput.addEventListener('keydown', (e) => {
        if (e.key === 'Enter') {
          this.applyCustomRatio(ratioInput.value);
        }
      });
    }

    // One-Touch Cinema & Gaming Profiles
    document.querySelectorAll('.profile-chip-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        this.applyProfile(btn.dataset.profile);
      });
      if (btn.dataset.profile === this.activeProfile) {
        btn.classList.add('active');
      }
    });

    // Test Danger Strobe Button
    const testDangerBtn = document.getElementById('btnTestDangerStrobe');
    if (testDangerBtn) {
      testDangerBtn.addEventListener('click', () => this.triggerTestDangerStrobe());
    }

    // Restore saved settings values into UI elements
    const letterboxSensSlider = document.getElementById('sliderLetterboxSens');
    if (letterboxSensSlider) letterboxSensSlider.value = this.letterboxSensitivity;
    const dangerSensSlider = document.getElementById('sliderDangerSens');
    if (dangerSensSlider) dangerSensSlider.value = this.dangerSensitivity;
    const dangerHzSlider = document.getElementById('sliderDangerHz');
    if (dangerHzSlider) dangerHzSlider.value = this.dangerHz;
    const fastEdgeCheck = document.getElementById('checkFastEdgeBoost');
    if (fastEdgeCheck) fastEdgeCheck.checked = this.fastEdgeBoost;
    const dangerCheck = document.getElementById('checkDangerStrobe');
    if (dangerCheck) dangerCheck.checked = this.dangerStrobeEnabled;
    const antiFlickerCheck = document.getElementById('checkAntiFlicker');
    if (antiFlickerCheck) antiFlickerCheck.checked = this.antiFlickerEnabled;
    const deadbandSlider = document.getElementById('sliderDeadband');
    if (deadbandSlider) deadbandSlider.value = this.deadbandThreshold;
    const sceneCutCheck = document.getElementById('checkSceneCutSnap');
    if (sceneCutCheck) sceneCutCheck.checked = this.sceneCutSnapEnabled;
    this.updateDeadbandText(this.deadbandThreshold);

    this.updateWiringOptions();
    this.renderDivisionControls();
    this.updateVisibilityForMode();
  }

  updateDeadbandText(val) {
    const textEl = document.getElementById('deadbandValText');
    if (!textEl) return;
    let desc = 'Clean';
    if (val <= 3) desc = 'Ultra-Fine';
    else if (val <= 6) desc = 'Clean';
    else if (val <= 10) desc = 'Smooth';
    else desc = 'Rock-Solid';
    textEl.textContent = `${desc} (${val} Δ)`;
  }

  smoothColor(curr, target) {
    const deltaR = Math.abs(target[0] - curr[0]);
    const deltaG = Math.abs(target[1] - curr[1]);
    const deltaB = Math.abs(target[2] - curr[2]);
    const totalDelta = deltaR + deltaG + deltaB;

    // 1. Deadband Noise Gate:
    // Disregard micro-variations and compression noise below threshold to prevent flickering
    if (this.antiFlickerEnabled && totalDelta <= this.deadbandThreshold) {
      return [curr[0], curr[1], curr[2]];
    }

    // 2. Base Exponential Moving Average (EMA) smoothing
    let alpha = this.effectiveSmoothing || this.smoothing || 0.28;

    // 3. Instant Scene Cut Snap with Hysteresis (prevents threshold oscillation flicker)
    if (this.sceneCutSnapEnabled) {
      if (totalDelta >= 120) {
        this._snapActive = true;
      } else if (totalDelta < 60) {
        this._snapActive = false;
      }
      if (this._snapActive) {
        alpha = 0.88;
      }
    }

    return [
      Math.round(lerp(curr[0], target[0], alpha)),
      Math.round(lerp(curr[1], target[1], alpha)),
      Math.round(lerp(curr[2], target[2], alpha))
    ];
  }

  sendAmbilightPacket(payload) {
    const now = performance.now();
    // Network pacing: ~30 packets/sec max (33ms throttle) to keep stream smooth & stable
    if (now - this.lastAmbilightSendTime < 33) {
      return;
    }

    this.lastAmbilightSendTime = now;
    payload.isStream = true;
    wled.send(payload);
  }

  triggerTestDangerStrobe() {
    this.dangerTriggerUntil = performance.now() + 2500;
    showToast('🚨 Testing Low HP Alert Strobe (2.5s)...');
  }

  applyProfile(name) {
    if (!name) return;
    this.activeProfile = name;
    try { localStorage.setItem('ambilight_profile', name); } catch (e) {}

    document.querySelectorAll('.profile-chip-btn').forEach(btn => {
      btn.classList.toggle('active', btn.dataset.profile === name);
    });

    const setSlider = (id, val, textId, textVal) => {
      const s = document.getElementById(id);
      if (s) { s.value = val; }
      const t = document.getElementById(textId);
      if (t) { t.textContent = textVal; }
    };

    if (name === 'cinema') {
      this.smoothing = 0.25;
      this.saturation = 1.6;
      this.blackFloor = 5;
      this.letterboxFilter = true;
      this.fastEdgeBoost = false;
      this.dangerStrobeEnabled = false;
      this.antiFlickerEnabled = true;
      this.deadbandThreshold = 6;
      this.sceneCutSnapEnabled = true;

      setSlider('sliderMovieSmoothing', 0.25, 'smoothingValText', 'Cinematic (0.25)');
      setSlider('sliderMovieSaturation', 1.6, 'saturationValText', '1.6x (Vivid)');
      setSlider('sliderBlackFloor', 5, 'blackFloorValText', '5 (Ambient Floor)');
      setSlider('sliderDeadband', 6, 'deadbandValText', 'Clean (6 Δ)');
      const chkLetter = document.getElementById('checkLetterboxFilter');
      if (chkLetter) chkLetter.checked = true;
      const chkFast = document.getElementById('checkFastEdgeBoost');
      if (chkFast) chkFast.checked = false;
      const chkDanger = document.getElementById('checkDangerStrobe');
      if (chkDanger) chkDanger.checked = false;
      const chkAnti = document.getElementById('checkAntiFlicker');
      if (chkAnti) chkAnti.checked = true;
      const chkCut = document.getElementById('checkSceneCutSnap');
      if (chkCut) chkCut.checked = true;
      showToast('Profile: Cinema 21:9 Widescreen (Flicker-Free)');
    } else if (name === 'fps') {
      this.smoothing = 0.70;
      this.saturation = 1.8;
      this.blackFloor = 0;
      this.letterboxFilter = true;
      this.fastEdgeBoost = true;
      this.dangerStrobeEnabled = false;
      this.antiFlickerEnabled = true;
      this.deadbandThreshold = 4;
      this.sceneCutSnapEnabled = true;

      setSlider('sliderMovieSmoothing', 0.70, 'smoothingValText', 'Fast Esports (0.70)');
      setSlider('sliderMovieSaturation', 1.8, 'saturationValText', '1.8x (Vivid)');
      setSlider('sliderBlackFloor', 0, 'blackFloorValText', '0 (True Black)');
      setSlider('sliderDeadband', 4, 'deadbandValText', 'Ultra-Fine (4 Δ)');
      const chkLetter = document.getElementById('checkLetterboxFilter');
      if (chkLetter) chkLetter.checked = true;
      const chkFast = document.getElementById('checkFastEdgeBoost');
      if (chkFast) chkFast.checked = true;
      const chkDanger = document.getElementById('checkDangerStrobe');
      if (chkDanger) chkDanger.checked = false;
      const chkAnti = document.getElementById('checkAntiFlicker');
      if (chkAnti) chkAnti.checked = true;
      const chkCut = document.getElementById('checkSceneCutSnap');
      if (chkCut) chkCut.checked = true;
      showToast('Profile: Fast FPS Esports (Instant Cut Snap)');
    } else if (name === 'cyberpunk') {
      this.smoothing = 0.45;
      this.saturation = 2.2;
      this.blackFloor = 8;
      this.letterboxFilter = true;
      this.fastEdgeBoost = true;
      this.dangerStrobeEnabled = false;
      this.antiFlickerEnabled = true;
      this.deadbandThreshold = 5;
      this.sceneCutSnapEnabled = true;

      setSlider('sliderMovieSmoothing', 0.45, 'smoothingValText', 'Responsive (0.45)');
      setSlider('sliderMovieSaturation', 2.2, 'saturationValText', '2.2x (Hyper-Saturated)');
      setSlider('sliderBlackFloor', 8, 'blackFloorValText', '8 (Ambient Floor)');
      setSlider('sliderDeadband', 5, 'deadbandValText', 'Clean (5 Δ)');
      const chkLetter = document.getElementById('checkLetterboxFilter');
      if (chkLetter) chkLetter.checked = true;
      const chkFast = document.getElementById('checkFastEdgeBoost');
      if (chkFast) chkFast.checked = true;
      const chkDanger = document.getElementById('checkDangerStrobe');
      if (chkDanger) chkDanger.checked = false;
      const chkAnti = document.getElementById('checkAntiFlicker');
      if (chkAnti) chkAnti.checked = true;
      const chkCut = document.getElementById('checkSceneCutSnap');
      if (chkCut) chkCut.checked = true;
      showToast('Profile: Cyberpunk Neon & High Saturation');
    } else if (name === 'horror') {
      this.smoothing = 0.30;
      this.saturation = 1.3;
      this.blackFloor = 2;
      this.letterboxFilter = true;
      this.fastEdgeBoost = false;
      this.dangerStrobeEnabled = false;
      this.antiFlickerEnabled = true;
      this.deadbandThreshold = 7;
      this.sceneCutSnapEnabled = true;

      setSlider('sliderMovieSmoothing', 0.30, 'smoothingValText', 'Cinematic (0.30)');
      setSlider('sliderMovieSaturation', 1.3, 'saturationValText', '1.3x (Enhanced)');
      setSlider('sliderBlackFloor', 2, 'blackFloorValText', '2 (Faint Ambient)');
      setSlider('sliderDeadband', 7, 'deadbandValText', 'Smooth (7 Δ)');
      const chkLetter = document.getElementById('checkLetterboxFilter');
      if (chkLetter) chkLetter.checked = true;
      const chkFast = document.getElementById('checkFastEdgeBoost');
      if (chkFast) chkFast.checked = false;
      const chkDanger = document.getElementById('checkDangerStrobe');
      if (chkDanger) chkDanger.checked = false;
      const chkAnti = document.getElementById('checkAntiFlicker');
      if (chkAnti) chkAnti.checked = true;
      const chkCut = document.getElementById('checkSceneCutSnap');
      if (chkCut) chkCut.checked = true;
      showToast('Profile: Horror & Stealth Ambience');
    }
  }

  getZoneNames() {
    if (this.mode === '3-edges') return ['Left Edge', 'Top Edge', 'Right Edge'];
    if (this.mode === '3-cols') return ['Left Column', 'Center Column', 'Right Column'];
    if (this.mode === '4-edges') return ['Top Edge', 'Right Edge', 'Bottom Edge', 'Left Edge'];
    if (this.mode === '2-sides') return ['Left Lightbar', 'Right Lightbar'];
    return [];
  }

  getPresetsForMode() {
    if (this.mode === '3-edges') {
      return [
        { label: '3-4-2 (User Custom)', ratio: [3, 4, 2] },
        { label: '1-2-1 (16:9 Standard)', ratio: [1, 2, 1] },
        { label: '1-1-1 (Equal Sides)', ratio: [1, 1, 1] },
        { label: '1-3-1 (21:9 Ultrawide)', ratio: [1, 3, 1] },
        { label: '2-3-2 (16:10 Ratio)', ratio: [2, 3, 2] },
        { label: '3-5-3 (32:9 Superwide)', ratio: [3, 5, 3] }
      ];
    }
    if (this.mode === '3-cols') {
      return [
        { label: '1-1-1 (Equal Thirds)', ratio: [1, 1, 1] },
        { label: '3-4-2 (Custom 3-Zone)', ratio: [3, 4, 2] },
        { label: '1-2-1 (Center Focus)', ratio: [1, 2, 1] },
        { label: '2-1-2 (Side Accents)', ratio: [2, 1, 2] }
      ];
    }
    if (this.mode === '4-edges') {
      return [
        { label: '7-3-7-3 (16:9 Frame)', ratio: [7, 3, 7, 3] },
        { label: '1-1-1-1 (Equal Sides)', ratio: [1, 1, 1, 1] },
        { label: '12-3-12-3 (21:9 Ultrawide)', ratio: [12, 3, 12, 3] }
      ];
    }
    if (this.mode === '2-sides') {
      return [
        { label: '1-1 (Symmetric)', ratio: [1, 1] },
        { label: '2-1 (Left Bias)', ratio: [2, 1] },
        { label: '1-2 (Right Bias)', ratio: [1, 2] }
      ];
    }
    return [];
  }

  getZoneCounts() {
    const total = APP_STATE.ledCount || 60;
    const ratios = this.zoneRatios[this.mode];
    if (!ratios || ratios.length === 0) return [total];

    const sum = ratios.reduce((a, b) => a + b, 0);
    if (sum === 0) return ratios.map(() => Math.floor(total / ratios.length));

    let counts = ratios.map(r => Math.max(1, Math.round(total * (r / sum))));
    let currentSum = counts.reduce((a, b) => a + b, 0);

    // Adjust discrepancy on the largest section so total is exact
    while (currentSum !== total) {
      if (currentSum < total) {
        let maxIdx = 0;
        for (let i = 1; i < counts.length; i++) {
          if (counts[i] > counts[maxIdx]) maxIdx = i;
        }
        counts[maxIdx]++;
        currentSum++;
      } else {
        let maxIdx = 0;
        for (let i = 1; i < counts.length; i++) {
          if (counts[i] > counts[maxIdx]) maxIdx = i;
        }
        if (counts[maxIdx] > 1) {
          counts[maxIdx]--;
          currentSum--;
        } else {
          break;
        }
      }
    }
    return counts;
  }

  setRatios(newRatios) {
    if (!Array.isArray(newRatios) || newRatios.length === 0) return;
    this.zoneRatios[this.mode] = newRatios.map(n => Math.max(1, Math.round(n)));
    try {
      localStorage.setItem(`ambilight_ratios_${this.mode.replace('-', '')}`, JSON.stringify(this.zoneRatios[this.mode]));
    } catch (e) {}
    this.renderDivisionControls();
    showToast(`Divided ${this.mode}: ${this.zoneRatios[this.mode].join(' : ')}`);
  }

  applyCustomRatio(str) {
    if (!str) return;
    const parts = str.trim().split(/[^0-9]+/).filter(Boolean).map(n => parseInt(n, 10));
    const expectedLen = this.getZoneNames().length;
    if (parts.length !== expectedLen) {
      showToast(`Please enter ${expectedLen} numbers for this mode (e.g. ${expectedLen === 3 ? '3-4-2' : expectedLen === 4 ? '7-3-7-3' : '1-1'})`);
      return;
    }
    this.setRatios(parts);
  }

  adjustSectionCount(targetIdx, newCount) {
    const total = APP_STATE.ledCount || 60;
    const names = this.getZoneNames();
    const len = names.length;
    let counts = this.getZoneCounts();

    newCount = Math.max(1, Math.min(total - (len - 1), newCount));
    const diff = newCount - counts[targetIdx];
    if (diff === 0) return;

    counts[targetIdx] = newCount;
    const otherIndices = [];
    for (let i = 0; i < len; i++) {
      if (i !== targetIdx) otherIndices.push(i);
    }

    let otherSum = otherIndices.reduce((sum, i) => sum + counts[i], 0);
    const targetOtherSum = total - newCount;

    if (otherSum === 0) {
      const equalShare = Math.floor(targetOtherSum / otherIndices.length);
      otherIndices.forEach((idx, i) => {
        counts[idx] = i === 0 ? targetOtherSum - equalShare * (otherIndices.length - 1) : equalShare;
      });
    } else {
      let allocated = 0;
      otherIndices.forEach((idx, i) => {
        if (i === otherIndices.length - 1) {
          counts[idx] = Math.max(1, targetOtherSum - allocated);
        } else {
          const share = Math.max(1, Math.round(targetOtherSum * (counts[idx] / otherSum)));
          counts[idx] = share;
          allocated += share;
        }
      });
    }

    this.zoneRatios[this.mode] = counts;
    try {
      localStorage.setItem(`ambilight_ratios_${this.mode.replace('-', '')}`, JSON.stringify(counts));
    } catch (e) {}

    this.renderDivisionControls();
  }

  updateWiringOptions() {
    const select = document.getElementById('wiringSelect');
    if (!select) return;

    const saved = localStorage.getItem('ambilight_wiring') || this.wiringDirection;
    select.innerHTML = '';

    let options = [];
    if (this.mode === '3-edges') {
      options = [
        { val: 'cw', label: 'Bottom-Left ➔ Top ➔ Right (Clockwise)' },
        { val: 'ccw', label: 'Bottom-Right ➔ Top ➔ Left (Counter-Clockwise)' },
        { val: 'lr', label: 'Left ➔ Top ➔ Right' }
      ];
    } else if (this.mode === '3-cols') {
      options = [
        { val: 'lr', label: 'Left ➔ Center ➔ Right (Default)' },
        { val: 'rl', label: 'Right ➔ Center ➔ Left' }
      ];
    } else if (this.mode === '4-edges') {
      options = [
        { val: 'brtl', label: 'Bottom ➔ Right ➔ Up ➔ Left' },
        { val: 'cw', label: 'Top ➔ Right ➔ Bottom ➔ Left (Clockwise)' },
        { val: 'ccw', label: 'Left ➔ Bottom ➔ Right ➔ Top (Counter-Clockwise)' },
        { val: 'bltr', label: 'Bottom ➔ Left ➔ Up ➔ Right' },
        { val: 'bl_cw', label: 'Bottom-Left ➔ Top ➔ Right ➔ Bottom' }
      ];
    } else if (this.mode === '2-sides') {
      options = [
        { val: 'lr', label: 'Left Pillar ➔ Right Pillar (Default)' },
        { val: 'rl', label: 'Right Pillar ➔ Left Pillar' }
      ];
    }

    options.forEach(opt => {
      const o = document.createElement('option');
      o.value = opt.val;
      o.textContent = opt.label;
      if (opt.val === saved) o.selected = true;
      select.appendChild(o);
    });

    if (select.value) {
      this.wiringDirection = select.value;
    }
  }

  renderDivisionControls() {
    const card = document.getElementById('sectionDivisionCard');
    if (!card) return;

    if (this.mode === 'dominant' || this.mode === 'average') {
      card.style.display = 'none';
      return;
    }
    card.style.display = 'flex';

    const names = this.getZoneNames();
    const counts = this.getZoneCounts();
    const total = APP_STATE.ledCount || 60;

    // Summary Badge
    const badge = document.getElementById('divisionSummaryBadge');
    if (badge) {
      badge.textContent = `${counts.join(' • ')} (${total} LEDs)`;
    }

    // Custom Ratio Hint & Input placeholder
    const hint = document.getElementById('customRatioHint');
    if (hint) {
      hint.textContent = `Enter ${names.length} numbers for ${names.join(', ')}`;
    }
    const ratioInput = document.getElementById('customRatioInput');
    if (ratioInput) {
      ratioInput.placeholder = this.mode === '3-edges' ? 'e.g. 3-4-2 or 15-30-15' : `e.g. ${counts.join('-')}`;
    }
    const applyBtn = document.getElementById('btnApplyCustomRatio');
    if (applyBtn) {
      applyBtn.textContent = `Apply ${this.mode === '3-edges' ? '3-4-2' : 'Ratio'}`;
    }

    // Presets Row
    const presetsRow = document.getElementById('divisionPresetsRow');
    if (presetsRow) {
      presetsRow.innerHTML = '';
      const presets = this.getPresetsForMode();
      const currentRatios = this.zoneRatios[this.mode] || [];
      presets.forEach(p => {
        const btn = document.createElement('button');
        btn.type = 'button';
        btn.className = 'division-chip-btn';
        const isMatch = currentRatios.length === p.ratio.length && currentRatios.every((v, i) => v === p.ratio[i]);
        if (isMatch) btn.classList.add('active');
        btn.textContent = p.label;
        btn.addEventListener('click', () => {
          this.setRatios(p.ratio);
        });
        presetsRow.appendChild(btn);
      });
    }

    // Sliders List
    const slidersList = document.getElementById('sectionSlidersList');
    if (slidersList) {
      slidersList.innerHTML = '';
      let runningStart = 0;
      names.forEach((name, idx) => {
        const count = counts[idx];
        const end = runningStart + count;
        const pct = Math.round((count / total) * 100);

        const row = document.createElement('div');
        row.className = 'section-slider-row';
        row.innerHTML = `
          <div class="section-label-bar">
            <span class="section-name">${name}</span>
            <span class="section-led-badge" id="sectionLedBadge_${idx}">LEDs ${runningStart}–${end - 1} (${count} LEDs, ${pct}%)</span>
          </div>
          <input type="range" class="glass-slider" id="sectionSlider_${idx}" min="1" max="${total - (names.length - 1)}" value="${count}" />
        `;

        const slider = row.querySelector('input');
        slider.addEventListener('input', (e) => {
          const newVal = parseInt(e.target.value, 10);
          this.adjustSectionCount(idx, newVal);
        });

        slidersList.appendChild(row);
        runningStart = end;
      });
    }
  }

  updateVisibilityForMode() {
    const singleDisplay = document.getElementById('singleSampledDisplay');
    const zoneContainer = document.getElementById('zoneChipsContainer');
    const card = document.getElementById('sectionDivisionCard');

    if (this.mode === 'dominant' || this.mode === 'average') {
      if (card) card.style.display = 'none';
      if (singleDisplay) singleDisplay.style.display = 'flex';
      if (zoneContainer) zoneContainer.style.display = 'none';
    } else {
      if (card) card.style.display = 'flex';
      if (singleDisplay) singleDisplay.style.display = 'none';
      if (zoneContainer) zoneContainer.style.display = 'flex';
    }

    // Column overlays visibility
    ['colZoneLeft', 'colZoneCenter', 'colZoneRight'].forEach(id => {
      const el = document.getElementById(id);
      if (el) {
        if (this.mode === '3-cols') el.classList.remove('hide');
        else el.classList.add('hide');
      }
    });
  }

  setMode(mode) {
    if (!mode) return;
    this.mode = mode;
    try {
      localStorage.setItem('ambilight_mode', mode);
    } catch (e) {}

    // Immediately toggle active state and ARIA attributes on all buttons
    document.querySelectorAll('#ambilightModeSelect .zone-mode-btn').forEach(btn => {
      const isMatch = btn.dataset.mode === mode;
      btn.classList.toggle('active', isMatch);
      btn.setAttribute('aria-pressed', isMatch ? 'true' : 'false');
    });

    try {
      this.updateWiringOptions();
    } catch (err) {
      console.warn('updateWiringOptions error:', err);
    }

    try {
      this.renderDivisionControls();
    } catch (err) {
      console.warn('renderDivisionControls error:', err);
    }

    try {
      this.updateVisibilityForMode();
    } catch (err) {
      console.warn('updateVisibilityForMode error:', err);
    }

    try {
      // Reset visual indicators
      ['edgeTop', 'edgeRight', 'edgeBottom', 'edgeLeft'].forEach(id => {
        const el = document.getElementById(id);
        if (el) el.style.background = 'transparent';
      });
      ['colZoneLeft', 'colZoneCenter', 'colZoneRight'].forEach(id => {
        const el = document.getElementById(id);
        if (el) el.style.background = 'transparent';
      });
    } catch (err) {}

    const modeTitles = {
      '3-edges': '3-Side Monitor (Left • Top • Right)',
      '3-cols': '3 Columns (Left • Center • Right)',
      '4-edges': '4-Edge Frame (Full 4 Sides)',
      '2-sides': '2 Lightbars (Left & Right)',
      'dominant': 'Vibrant Dominant Scene',
      'average': 'Weighted Screen Average'
    };
    showToast(`Ambilight Layout: ${modeTitles[mode] || mode}`);
  }

  updateZoneInspector(zones) {
    const container = document.getElementById('zoneChipsContainer');
    const singleDisplay = document.getElementById('singleSampledDisplay');
    if (!container) return;

    if (!zones || zones.length === 0 || this.mode === 'dominant' || this.mode === 'average') {
      container.style.display = 'none';
      if (singleDisplay) singleDisplay.style.display = 'flex';
      return;
    }

    container.style.display = 'flex';
    if (singleDisplay) singleDisplay.style.display = 'none';

    // If card count doesn't match, recreate cards
    if (container.children.length !== zones.length) {
      container.innerHTML = '';
      zones.forEach((z, idx) => {
        const card = document.createElement('div');
        card.className = 'zone-inspect-card';
        card.id = `zoneInspectCard_${idx}`;
        card.innerHTML = `
          <div class="zone-inspect-swatch" id="zoneInspectSwatch_${idx}"></div>
          <div class="zone-inspect-info">
            <span class="zone-inspect-title" id="zoneInspectTitle_${idx}">${z.name}</span>
            <span class="zone-inspect-hex" id="zoneInspectHex_${idx}">#000000</span>
            <span class="zone-inspect-leds" id="zoneInspectLeds_${idx}">${z.leds} LEDs (${z.startIdx}–${z.endIdx - 1})</span>
          </div>
        `;
        container.appendChild(card);
      });
    }

    // Update swatches and text
    zones.forEach((z, idx) => {
      const hex = rgbToHex(z.rgb[0], z.rgb[1], z.rgb[2]);
      const swatch = document.getElementById(`zoneInspectSwatch_${idx}`);
      if (swatch) {
        swatch.style.backgroundColor = hex;
        swatch.style.boxShadow = `0 0 10px rgba(${z.rgb[0]}, ${z.rgb[1]}, ${z.rgb[2]}, 0.6)`;
      }
      const hexEl = document.getElementById(`zoneInspectHex_${idx}`);
      if (hexEl) hexEl.textContent = hex;
      const titleEl = document.getElementById(`zoneInspectTitle_${idx}`);
      if (titleEl && titleEl.textContent !== z.name) titleEl.textContent = z.name;
      const ledsEl = document.getElementById(`zoneInspectLeds_${idx}`);
      if (ledsEl) ledsEl.textContent = `${z.leds} LEDs (${z.startIdx}–${z.endIdx - 1})`;
    });
  }

  async start() {
    try {
      const isLocalhost = typeof window !== 'undefined' && (window.location.hostname === 'localhost' || window.location.hostname === '127.0.0.1');
      const isSecure = typeof window !== 'undefined' && (window.isSecureContext || isLocalhost);

      if (!isSecure || !navigator.mediaDevices || typeof navigator.mediaDevices.getDisplayMedia !== 'function') {
        const targetIp = APP_STATE.ip || defaultTargetIp;
        const localUrl = `http://localhost:8080/?ip=${targetIp}&autostart=movie`;
        showToast('Screen capture requires localhost. Redirecting to http://localhost:8080...', 4000);
        setTimeout(() => {
          const opened = window.open(localUrl, '_blank');
          if (!opened) window.location.href = localUrl;
        }, 500);
        return;
      }
      this.stream = await navigator.mediaDevices.getDisplayMedia({
        video: {
          displaySurface: 'monitor',
          frameRate: { ideal: 60, max: 60 },
          cursor: 'never'
        },
        audio: false
      });

      if (!this.video) {
        this.video = document.getElementById('screenVideoElement');
      }
      this.video.srcObject = this.stream;
      await this.video.play();
      this.active = true;

      this.stream.getVideoTracks()[0].onended = () => this.stop();

      document.getElementById('monitorPlaceholder')?.classList.add('hide');
      document.getElementById('btnStartMovieSync')?.classList.add('hide');
      document.getElementById('btnStopMovieSync')?.classList.remove('hide');
      document.getElementById('movieActiveBadge')?.classList.remove('hide');
      const statusEl = document.getElementById('screenSyncStatus');
      if (statusEl) {
        statusEl.textContent = 'Streaming to WLED';
        statusEl.classList.add('active');
      }

      showToast('Movie Sync Activated! Colors are streaming to ESP32');
      // Initialize WLED for real-time streaming: turn on, solid effect 0, unfreeze
      wled.send({
        on: true,
        bri: APP_STATE.brightness,
        transition: 0,
        seg: { fx: 0, frz: false }
      }, true);
      this.loop();
    } catch (err) {
      console.warn('Screen capture canceled or denied:', err);
      showToast('Screen capture permission was not granted');
    }
  }

  stop() {
    this.active = false;
    if (this.stream) {
      this.stream.getTracks().forEach(t => t.stop());
      this.stream = null;
    }
    if (this.video) {
      this.video.srcObject = null;
    }

    document.getElementById('monitorPlaceholder')?.classList.remove('hide');
    document.getElementById('btnStartMovieSync')?.classList.remove('hide');
    document.getElementById('btnStopMovieSync')?.classList.add('hide');
    document.getElementById('movieActiveBadge')?.classList.add('hide');
    const statusEl = document.getElementById('screenSyncStatus');
    if (statusEl) {
      statusEl.textContent = 'Awaiting Screen Selection';
      statusEl.classList.remove('active');
    }

    const monitor = document.getElementById('screenMonitorBox');
    if (monitor) {
      monitor.style.boxShadow = '0 0 30px rgba(0, 0, 0, 0.8)';
      monitor.style.borderColor = 'rgba(255, 255, 255, 0.1)';
      monitor.classList.remove('danger-strobe-active');
    }
    document.getElementById('dangerHudAlert')?.classList.add('hide');
    document.getElementById('cropGuideTop')?.classList.add('hide');
    document.getElementById('cropGuideBottom')?.classList.add('hide');

    ['edgeTop', 'edgeRight', 'edgeBottom', 'edgeLeft'].forEach(id => {
      const el = document.getElementById(id);
      if (el) el.style.background = 'transparent';
    });
    ['colZoneLeft', 'colZoneCenter', 'colZoneRight'].forEach(id => {
      const el = document.getElementById(id);
      if (el) {
        el.style.background = 'transparent';
        el.classList.add('hide');
      }
    });

    const ambientBg = document.getElementById('ambientBg');
    if (ambientBg) {
      ambientBg.style.background = '';
    }

    // Unfreeze WLED and restore normal transition and state
    wled.send({
      transition: 7,
      v: false,
      on: APP_STATE.power,
      bri: APP_STATE.brightness,
      seg: {
        frz: false,
        col: APP_STATE.colors,
        fx: APP_STATE.currentFx
      }
    }, true);
  }

  loop() {
    if (!this.active) return;
    if (this.video && this.video.readyState >= 2) this.processFrame();
    requestAnimationFrame(() => this.loop());
  }

  processFrame() {
    if (!this.active) return;
    if (!this.video) this.video = document.getElementById('screenVideoElement');
    if (!this.video || this.video.readyState < 2 || this.video.videoWidth === 0) return;

    const sw = this.sampleCanvas.width;
    const sh = this.sampleCanvas.height;

    this.sampleCtx.drawImage(this.video, 0, 0, sw, sh);

    // Dynamic Letterbox black-bar detection with interactive visual guides
    let startY = 0;
    let endY = sh;
    if (this.letterboxFilter) {
      const sens = this.letterboxSensitivity;
      const topRow = this.sampleCtx.getImageData(0, 0, sw, 1).data;
      let topHasContent = false;
      for (let x = 0; x < topRow.length; x += 16) {
        if (Math.max(topRow[x], topRow[x + 1], topRow[x + 2]) > sens) {
          topHasContent = true;
          break;
        }
      }
      if (!topHasContent) {
        for (let y = 1; y < Math.floor(sh * 0.35); y += 2) {
          const row = this.sampleCtx.getImageData(0, y, sw, 1).data;
          let maxBri = 0;
          for (let x = 0; x < row.length; x += 16) {
            maxBri = Math.max(maxBri, row[x], row[x + 1], row[x + 2]);
          }
          if (maxBri > sens) { startY = y; break; }
        }
      }

      const botRow = this.sampleCtx.getImageData(0, sh - 1, sw, 1).data;
      let botHasContent = false;
      for (let x = 0; x < botRow.length; x += 16) {
        if (Math.max(botRow[x], botRow[x + 1], botRow[x + 2]) > sens) {
          botHasContent = true;
          break;
        }
      }
      if (!botHasContent) {
        for (let y = sh - 2; y > Math.floor(sh * 0.65); y -= 2) {
          const row = this.sampleCtx.getImageData(0, y, sw, 1).data;
          let maxBri = 0;
          for (let x = 0; x < row.length; x += 16) {
            maxBri = Math.max(maxBri, row[x], row[x + 1], row[x + 2]);
          }
          if (maxBri > sens) { endY = y + 1; break; }
        }
      }

      // Update interactive visual crop overlay guides
      const topCropRatio = startY / sh;
      const botCropRatio = (sh - endY) / sh;
      const cropGuideTop = document.getElementById('cropGuideTop');
      const cropGuideBottom = document.getElementById('cropGuideBottom');
      const aspectBadge = document.getElementById('detectedAspectBadge');

      if (topCropRatio > 0.05) {
        if (cropGuideTop) {
          cropGuideTop.classList.remove('hide');
          cropGuideTop.style.height = `${Math.round(topCropRatio * 100)}%`;
        }
      } else {
        cropGuideTop?.classList.add('hide');
      }

      if (botCropRatio > 0.05) {
        if (cropGuideBottom) {
          cropGuideBottom.classList.remove('hide');
          cropGuideBottom.style.height = `${Math.round(botCropRatio * 100)}%`;
        }
      } else {
        cropGuideBottom?.classList.add('hide');
      }

      if (aspectBadge) {
        if (topCropRatio > 0.05 || botCropRatio > 0.05) {
          aspectBadge.textContent = `2.39:1 CinemaScope (${Math.round((1 - topCropRatio - botCropRatio) * 100)}% Picture)`;
          aspectBadge.style.color = '#22d3ee';
          aspectBadge.style.borderColor = 'rgba(6, 182, 212, 0.4)';
        } else {
          aspectBadge.textContent = '16:9 Full Frame';
          aspectBadge.style.color = '#94a3b8';
          aspectBadge.style.borderColor = 'rgba(255, 255, 255, 0.15)';
        }
      }
    } else {
      document.getElementById('cropGuideTop')?.classList.add('hide');
      document.getElementById('cropGuideBottom')?.classList.add('hide');
    }

    const activeHeight = Math.max(10, endY - startY);
    const ledCount = APP_STATE.ledCount || 60;
    const masterBriFactor = APP_STATE.brightness / 255;

    // 2. Gaming Low HP / Danger Strobe Analyzer
    const monitorBox = document.getElementById('screenMonitorBox');
    const dangerHudAlert = document.getElementById('dangerHudAlert');
    const now = performance.now();

    if (this.dangerStrobeEnabled) {
      // Sample perimeter border pixels where gaming damage/blood flashes occur
      const borderSample = this.sampleCtx.getImageData(0, startY, sw, Math.max(3, Math.floor(activeHeight * 0.22))).data;
      let redCount = 0;
      let sampledPixels = 0;

      for (let i = 0; i < borderSample.length; i += 16) {
        const r = borderSample[i];
        const g = borderSample[i + 1];
        const b = borderSample[i + 2];
        sampledPixels++;
        // Strict crimson red criteria: high red, low green/blue, strong ratio to prevent false triggering on warm hues
        if (r > 130 && g < 70 && b < 70) {
          const maxGB = Math.max(g, b) + 1;
          if (r / maxGB >= Math.max(2.0, this.dangerSensitivity)) {
            redCount++;
          }
        }
      }

      if (sampledPixels > 0 && (redCount / sampledPixels) >= 0.22) {
        // Red Danger trigger!
        this.dangerTriggerUntil = now + 900;
      }
    }

    if (now < this.dangerTriggerUntil) {
      // Low HP Alert Strobe Phase
      if (monitorBox) monitorBox.classList.add('danger-strobe-active');
      if (dangerHudAlert) dangerHudAlert.classList.remove('hide');

      const phase = Math.sin((now * 0.001 * this.dangerHz) * Math.PI * 2) > 0;
      const flashR = phase ? 255 : 35;
      const flashG = 0;
      const flashB = phase ? 15 : 4;
      const dangerColor = [flashR, flashG, flashB];

      const ledColors = new Array(ledCount).fill(dangerColor);
      virtualStrip.setMultiLed(ledColors);

      const ambientBg = document.getElementById('ambientBg');
      if (ambientBg) {
        ambientBg.style.background = phase
          ? `radial-gradient(circle at 50% 30%, rgba(255, 0, 20, 0.5) 0%, transparent 70%), linear-gradient(135deg, #1a0508, #05070e)`
          : '';
      }

      this.sendAmbilightPacket({
        transition: 0,
        seg: {
          i: [0, ledCount, dangerColor]
        }
      });
      return;
    } else {
      if (monitorBox) monitorBox.classList.remove('danger-strobe-active');
      if (dangerHudAlert) dangerHudAlert.classList.add('hide');
    }

    // Motion-adaptive smoothing & saturation
    let effectiveSmoothing = this.smoothing;
    let effectiveSaturation = this.saturation;

    if (this.fastEdgeBoost) {
      effectiveSmoothing = Math.min(0.85, this.smoothing * 1.5);
      effectiveSaturation = Math.min(2.2, this.saturation * 1.2);
    }
    this.effectiveSmoothing = effectiveSmoothing;
    this.effectiveSaturation = effectiveSaturation;

    if (this.mode === '3-edges') {
      // 3-side monitor edges (Left • Top • Right, e.g. 3-4-2 or 1-2-1)
      const leftData = this.sampleCtx.getImageData(0, startY, Math.max(2, Math.floor(sw * 0.20)), activeHeight).data;
      const topData = this.sampleCtx.getImageData(0, startY, sw, Math.max(2, Math.floor(activeHeight * 0.20))).data;
      const rightData = this.sampleCtx.getImageData(sw - Math.max(2, Math.floor(sw * 0.20)), startY, Math.max(2, Math.floor(sw * 0.20)), activeHeight).data;

      const rawLeft = this._sampleZone(leftData);
      const rawTop = this._sampleZone(topData);
      const rawRight = this._sampleZone(rightData);

      this.zoneColors.left = this.smoothColor(this.zoneColors.left, rawLeft);
      this.zoneColors.top = this.smoothColor(this.zoneColors.top, rawTop);
      this.zoneColors.right = this.smoothColor(this.zoneColors.right, rawRight);

      // Update Monitor Edge Indicators
      const setEdgeStyle = (id, rgb) => {
        const el = document.getElementById(id);
        if (el) el.style.background = `rgba(${rgb[0]}, ${rgb[1]}, ${rgb[2]}, 0.88)`;
      };
      setEdgeStyle('edgeLeft', this.zoneColors.left);
      setEdgeStyle('edgeTop', this.zoneColors.top);
      setEdgeStyle('edgeRight', this.zoneColors.right);
      const botEl = document.getElementById('edgeBottom');
      if (botEl) botEl.style.background = 'transparent';

      const counts = this.getZoneCounts();
      const [cLeft, cTop, cRight] = counts;

      // Assign sequence according to strip wiring
      let z0, z1, z2;
      if (this.wiringDirection === 'ccw') {
        // Bottom-Right -> Top -> Left
        z0 = { name: 'Right Edge', rgb: this.zoneColors.right, count: cRight };
        z1 = { name: 'Top Edge', rgb: this.zoneColors.top, count: cTop };
        z2 = { name: 'Left Edge', rgb: this.zoneColors.left, count: cLeft };
      } else {
        // Default cw: Bottom-Left -> Top -> Right
        z0 = { name: 'Left Edge', rgb: this.zoneColors.left, count: cLeft };
        z1 = { name: 'Top Edge', rgb: this.zoneColors.top, count: cTop };
        z2 = { name: 'Right Edge', rgb: this.zoneColors.right, count: cRight };
      }

      const p1 = z0.count;
      const p2 = p1 + z1.count;
      const p3 = ledCount;

      const ledColors = new Array(ledCount);
      for (let i = 0; i < p1; i++) ledColors[i] = [Math.round(z0.rgb[0] * masterBriFactor), Math.round(z0.rgb[1] * masterBriFactor), Math.round(z0.rgb[2] * masterBriFactor)];
      for (let i = p1; i < p2; i++) ledColors[i] = [Math.round(z1.rgb[0] * masterBriFactor), Math.round(z1.rgb[1] * masterBriFactor), Math.round(z1.rgb[2] * masterBriFactor)];
      for (let i = p2; i < p3; i++) ledColors[i] = [Math.round(z2.rgb[0] * masterBriFactor), Math.round(z2.rgb[1] * masterBriFactor), Math.round(z2.rgb[2] * masterBriFactor)];
      virtualStrip.setMultiLed(ledColors);

      // Multi-zone inspector update
      this.updateZoneInspector([
        { name: 'Left Edge', rgb: this.zoneColors.left, leds: cLeft, startIdx: this.wiringDirection === 'ccw' ? p2 : 0, endIdx: this.wiringDirection === 'ccw' ? p3 : p1 },
        { name: 'Top Edge', rgb: this.zoneColors.top, leds: cTop, startIdx: p1, endIdx: p2 },
        { name: 'Right Edge', rgb: this.zoneColors.right, leds: cRight, startIdx: this.wiringDirection === 'ccw' ? 0 : p2, endIdx: this.wiringDirection === 'ccw' ? p1 : p3 }
      ]);

      const avgR = Math.round((this.zoneColors.left[0] + this.zoneColors.top[0] + this.zoneColors.right[0]) / 3);
      const avgG = Math.round((this.zoneColors.left[1] + this.zoneColors.top[1] + this.zoneColors.right[1]) / 3);
      const avgB = Math.round((this.zoneColors.left[2] + this.zoneColors.top[2] + this.zoneColors.right[2]) / 3);

      const monitor = document.getElementById('screenMonitorBox');
      if (monitor) {
        monitor.style.borderColor = `rgba(${avgR}, ${avgG}, ${avgB}, 0.75)`;
        monitor.style.boxShadow = `0 0 35px rgba(${avgR}, ${avgG}, ${avgB}, 0.5)`;
      }

      const ambientBg = document.getElementById('ambientBg');
      if (ambientBg) {
        ambientBg.style.background = `radial-gradient(circle at 50% 30%, rgba(${avgR}, ${avgG}, ${avgB}, 0.35) 0%, transparent 65%), linear-gradient(135deg, #05070e, #0a0e1c, #060913)`;
      }

      this.sendAmbilightPacket({
        transition: 0,
        seg: {
          i: [
            0, p1, z0.rgb,
            p1, p2, z1.rgb,
            p2, p3, z2.rgb
          ]
        }
      });

    } else if (this.mode === '3-cols') {
      // 2. 3 HORIZONTAL COLUMNS (Left • Center • Right)
      const col1Data = this.sampleCtx.getImageData(0, startY, Math.floor(sw * 0.33), activeHeight).data;
      const col2Data = this.sampleCtx.getImageData(Math.floor(sw * 0.33), startY, Math.floor(sw * 0.34), activeHeight).data;
      const col3Data = this.sampleCtx.getImageData(Math.floor(sw * 0.67), startY, sw - Math.floor(sw * 0.67), activeHeight).data;

      const rawCol1 = this._sampleZone(col1Data);
      const rawCol2 = this._sampleZone(col2Data);
      const rawCol3 = this._sampleZone(col3Data);

      this.zoneColors.colLeft = this.smoothColor(this.zoneColors.colLeft, rawCol1);
      this.zoneColors.colCenter = this.smoothColor(this.zoneColors.colCenter, rawCol2);
      this.zoneColors.colRight = this.smoothColor(this.zoneColors.colRight, rawCol3);

      // Update Column Overlays inside Monitor Box
      const setColOverlay = (id, rgb) => {
        const el = document.getElementById(id);
        if (el) {
          el.classList.remove('hide');
          el.style.backgroundColor = `rgba(${rgb[0]}, ${rgb[1]}, ${rgb[2]}, 0.32)`;
          el.style.boxShadow = `inset 0 0 25px rgba(${rgb[0]}, ${rgb[1]}, ${rgb[2]}, 0.55)`;
        }
      };
      setColOverlay('colZoneLeft', this.zoneColors.colLeft);
      setColOverlay('colZoneCenter', this.zoneColors.colCenter);
      setColOverlay('colZoneRight', this.zoneColors.colRight);

      ['edgeTop', 'edgeRight', 'edgeBottom', 'edgeLeft'].forEach(id => {
        const el = document.getElementById(id);
        if (el) el.style.background = 'transparent';
      });

      const counts = this.getZoneCounts();
      const [c1, c2, c3] = counts;

      let z0, z1, z2;
      if (this.wiringDirection === 'rl') {
        z0 = { name: 'Right Column', rgb: this.zoneColors.colRight, count: c3 };
        z1 = { name: 'Center Column', rgb: this.zoneColors.colCenter, count: c2 };
        z2 = { name: 'Left Column', rgb: this.zoneColors.colLeft, count: c1 };
      } else {
        z0 = { name: 'Left Column', rgb: this.zoneColors.colLeft, count: c1 };
        z1 = { name: 'Center Column', rgb: this.zoneColors.colCenter, count: c2 };
        z2 = { name: 'Right Column', rgb: this.zoneColors.colRight, count: c3 };
      }

      const p1 = z0.count;
      const p2 = p1 + z1.count;
      const p3 = ledCount;

      const ledColors = new Array(ledCount);
      for (let i = 0; i < p1; i++) ledColors[i] = [Math.round(z0.rgb[0] * masterBriFactor), Math.round(z0.rgb[1] * masterBriFactor), Math.round(z0.rgb[2] * masterBriFactor)];
      for (let i = p1; i < p2; i++) ledColors[i] = [Math.round(z1.rgb[0] * masterBriFactor), Math.round(z1.rgb[1] * masterBriFactor), Math.round(z1.rgb[2] * masterBriFactor)];
      for (let i = p2; i < p3; i++) ledColors[i] = [Math.round(z2.rgb[0] * masterBriFactor), Math.round(z2.rgb[1] * masterBriFactor), Math.round(z2.rgb[2] * masterBriFactor)];
      virtualStrip.setMultiLed(ledColors);

      this.updateZoneInspector([
        { name: 'Left Column', rgb: this.zoneColors.colLeft, leds: c1, startIdx: this.wiringDirection === 'rl' ? p2 : 0, endIdx: this.wiringDirection === 'rl' ? p3 : p1 },
        { name: 'Center Column', rgb: this.zoneColors.colCenter, leds: c2, startIdx: p1, endIdx: p2 },
        { name: 'Right Column', rgb: this.zoneColors.colRight, leds: c3, startIdx: this.wiringDirection === 'rl' ? 0 : p2, endIdx: this.wiringDirection === 'rl' ? p1 : p3 }
      ]);

      const avgR = Math.round((this.zoneColors.colLeft[0] + this.zoneColors.colCenter[0] + this.zoneColors.colRight[0]) / 3);
      const avgG = Math.round((this.zoneColors.colLeft[1] + this.zoneColors.colCenter[1] + this.zoneColors.colRight[1]) / 3);
      const avgB = Math.round((this.zoneColors.colLeft[2] + this.zoneColors.colCenter[2] + this.zoneColors.colRight[2]) / 3);

      const monitor = document.getElementById('screenMonitorBox');
      if (monitor) {
        monitor.style.borderColor = `rgba(${avgR}, ${avgG}, ${avgB}, 0.75)`;
        monitor.style.boxShadow = `0 0 35px rgba(${avgR}, ${avgG}, ${avgB}, 0.5)`;
      }

      const ambientBg = document.getElementById('ambientBg');
      if (ambientBg) {
        ambientBg.style.background = `radial-gradient(circle at 50% 30%, rgba(${avgR}, ${avgG}, ${avgB}, 0.35) 0%, transparent 65%), linear-gradient(135deg, #05070e, #0a0e1c, #060913)`;
      }

      this.sendAmbilightPacket({
        transition: 0,
        seg: {
          i: [
            0, p1, z0.rgb,
            p1, p2, z1.rgb,
            p2, p3, z2.rgb
          ]
        }
      });

    } else if (this.mode === '4-edges') {
      // 3. FULL 4-EDGE PERIMETER ZONES
      const topData = this.sampleCtx.getImageData(0, startY, sw, Math.max(2, Math.floor(activeHeight * 0.20))).data;
      const rightData = this.sampleCtx.getImageData(sw - Math.max(2, Math.floor(sw * 0.20)), startY, Math.max(2, Math.floor(sw * 0.20)), activeHeight).data;
      const bottomData = this.sampleCtx.getImageData(0, endY - Math.max(2, Math.floor(activeHeight * 0.20)), sw, Math.max(2, Math.floor(activeHeight * 0.20))).data;
      const leftData = this.sampleCtx.getImageData(0, startY, Math.max(2, Math.floor(sw * 0.20)), activeHeight).data;

      const rawTop = this._sampleZone(topData);
      const rawRight = this._sampleZone(rightData);
      const rawBottom = this._sampleZone(bottomData);
      const rawLeft = this._sampleZone(leftData);

      this.zoneColors.top = this.smoothColor(this.zoneColors.top, rawTop);
      this.zoneColors.right = this.smoothColor(this.zoneColors.right, rawRight);
      this.zoneColors.bottom = this.smoothColor(this.zoneColors.bottom, rawBottom);
      this.zoneColors.left = this.smoothColor(this.zoneColors.left, rawLeft);

      const setEdgeStyle = (id, rgb) => {
        const el = document.getElementById(id);
        if (el) el.style.background = `rgba(${rgb[0]}, ${rgb[1]}, ${rgb[2]}, 0.88)`;
      };
      setEdgeStyle('edgeTop', this.zoneColors.top);
      setEdgeStyle('edgeRight', this.zoneColors.right);
      setEdgeStyle('edgeBottom', this.zoneColors.bottom);
      setEdgeStyle('edgeLeft', this.zoneColors.left);

      ['colZoneLeft', 'colZoneCenter', 'colZoneRight'].forEach(id => {
        document.getElementById(id)?.classList.add('hide');
      });

      const [cTop, cRight, cBot, cLeft] = this.getZoneCounts();

      let z0, z1, z2, z3;
      if (this.wiringDirection === 'brtl') {
        // Bottom ➔ Right ➔ Up ➔ Left
        z0 = { name: 'Bottom Edge', rgb: this.zoneColors.bottom, count: cBot };
        z1 = { name: 'Right Edge', rgb: this.zoneColors.right, count: cRight };
        z2 = { name: 'Top Edge', rgb: this.zoneColors.top, count: cTop };
        z3 = { name: 'Left Edge', rgb: this.zoneColors.left, count: cLeft };
      } else if (this.wiringDirection === 'ccw') {
        // Left ➔ Bottom ➔ Right ➔ Top (Counter-Clockwise)
        z0 = { name: 'Left Edge', rgb: this.zoneColors.left, count: cLeft };
        z1 = { name: 'Bottom Edge', rgb: this.zoneColors.bottom, count: cBot };
        z2 = { name: 'Right Edge', rgb: this.zoneColors.right, count: cRight };
        z3 = { name: 'Top Edge', rgb: this.zoneColors.top, count: cTop };
      } else if (this.wiringDirection === 'bltr') {
        // Bottom ➔ Left ➔ Up ➔ Right
        z0 = { name: 'Bottom Edge', rgb: this.zoneColors.bottom, count: cBot };
        z1 = { name: 'Left Edge', rgb: this.zoneColors.left, count: cLeft };
        z2 = { name: 'Top Edge', rgb: this.zoneColors.top, count: cTop };
        z3 = { name: 'Right Edge', rgb: this.zoneColors.right, count: cRight };
      } else if (this.wiringDirection === 'bl_cw') {
        // Bottom-Left ➔ Top ➔ Right ➔ Bottom
        z0 = { name: 'Left Edge', rgb: this.zoneColors.left, count: cLeft };
        z1 = { name: 'Top Edge', rgb: this.zoneColors.top, count: cTop };
        z2 = { name: 'Right Edge', rgb: this.zoneColors.right, count: cRight };
        z3 = { name: 'Bottom Edge', rgb: this.zoneColors.bottom, count: cBot };
      } else {
        // Default cw: Top ➔ Right ➔ Bottom ➔ Left (Clockwise)
        z0 = { name: 'Top Edge', rgb: this.zoneColors.top, count: cTop };
        z1 = { name: 'Right Edge', rgb: this.zoneColors.right, count: cRight };
        z2 = { name: 'Bottom Edge', rgb: this.zoneColors.bottom, count: cBot };
        z3 = { name: 'Left Edge', rgb: this.zoneColors.left, count: cLeft };
      }

      const p1 = 0;
      const p2 = z0.count;
      const p3 = p2 + z1.count;
      const p4 = p3 + z2.count;
      const p5 = ledCount;

      const ledColors = new Array(ledCount);
      for (let i = p1; i < p2; i++) ledColors[i] = [Math.round(z0.rgb[0] * masterBriFactor), Math.round(z0.rgb[1] * masterBriFactor), Math.round(z0.rgb[2] * masterBriFactor)];
      for (let i = p2; i < p3; i++) ledColors[i] = [Math.round(z1.rgb[0] * masterBriFactor), Math.round(z1.rgb[1] * masterBriFactor), Math.round(z1.rgb[2] * masterBriFactor)];
      for (let i = p3; i < p4; i++) ledColors[i] = [Math.round(z2.rgb[0] * masterBriFactor), Math.round(z2.rgb[1] * masterBriFactor), Math.round(z2.rgb[2] * masterBriFactor)];
      for (let i = p4; i < p5; i++) ledColors[i] = [Math.round(z3.rgb[0] * masterBriFactor), Math.round(z3.rgb[1] * masterBriFactor), Math.round(z3.rgb[2] * masterBriFactor)];
      virtualStrip.setMultiLed(ledColors);

      this.updateZoneInspector([
        { name: z0.name, rgb: z0.rgb, leds: z0.count, startIdx: p1, endIdx: p2 },
        { name: z1.name, rgb: z1.rgb, leds: z1.count, startIdx: p2, endIdx: p3 },
        { name: z2.name, rgb: z2.rgb, leds: z2.count, startIdx: p3, endIdx: p4 },
        { name: z3.name, rgb: z3.rgb, leds: z3.count, startIdx: p4, endIdx: p5 }
      ]);

      const avgR = Math.round((this.zoneColors.top[0] + this.zoneColors.right[0] + this.zoneColors.bottom[0] + this.zoneColors.left[0]) / 4);
      const avgG = Math.round((this.zoneColors.top[1] + this.zoneColors.right[1] + this.zoneColors.bottom[1] + this.zoneColors.left[1]) / 4);
      const avgB = Math.round((this.zoneColors.top[2] + this.zoneColors.right[2] + this.zoneColors.bottom[2] + this.zoneColors.left[2]) / 4);

      const monitor = document.getElementById('screenMonitorBox');
      if (monitor) {
        monitor.style.borderColor = `rgba(${avgR}, ${avgG}, ${avgB}, 0.75)`;
        monitor.style.boxShadow = `0 0 35px rgba(${avgR}, ${avgG}, ${avgB}, 0.5)`;
      }

      const ambientBg = document.getElementById('ambientBg');
      if (ambientBg) {
        ambientBg.style.background = `radial-gradient(circle at 50% 30%, rgba(${avgR}, ${avgG}, ${avgB}, 0.35) 0%, transparent 65%), linear-gradient(135deg, #05070e, #0a0e1c, #060913)`;
      }

      this.sendAmbilightPacket({
        transition: 0,
        seg: {
          i: [
            p1, p2, z0.rgb,
            p2, p3, z1.rgb,
            p3, p4, z2.rgb,
            p4, p5, z3.rgb
          ]
        }
      });

    } else if (this.mode === '2-sides') {
      // 4. 2 LIGHTBARS / SIDE PILLARS (Left & Right)
      const leftData = this.sampleCtx.getImageData(0, startY, Math.max(2, Math.floor(sw * 0.25)), activeHeight).data;
      const rightData = this.sampleCtx.getImageData(sw - Math.max(2, Math.floor(sw * 0.25)), startY, Math.max(2, Math.floor(sw * 0.25)), activeHeight).data;

      const rawLeft = this._sampleZone(leftData);
      const rawRight = this._sampleZone(rightData);

      this.zoneColors.left = this.smoothColor(this.zoneColors.left, rawLeft);
      this.zoneColors.right = this.smoothColor(this.zoneColors.right, rawRight);

      const setEdgeStyle = (id, rgb) => {
        const el = document.getElementById(id);
        if (el) el.style.background = `rgba(${rgb[0]}, ${rgb[1]}, ${rgb[2]}, 0.88)`;
      };
      setEdgeStyle('edgeLeft', this.zoneColors.left);
      setEdgeStyle('edgeRight', this.zoneColors.right);
      const topEl = document.getElementById('edgeTop');
      if (topEl) topEl.style.background = 'transparent';
      const botEl = document.getElementById('edgeBottom');
      if (botEl) botEl.style.background = 'transparent';

      ['colZoneLeft', 'colZoneCenter', 'colZoneRight'].forEach(id => {
        document.getElementById(id)?.classList.add('hide');
      });

      const [cLeft, cRight] = this.getZoneCounts();
      const p1 = 0;
      const p2 = cLeft;
      const p3 = ledCount;

      const ledColors = new Array(ledCount);
      for (let i = p1; i < p2; i++) ledColors[i] = [Math.round(this.zoneColors.left[0] * masterBriFactor), Math.round(this.zoneColors.left[1] * masterBriFactor), Math.round(this.zoneColors.left[2] * masterBriFactor)];
      for (let i = p2; i < p3; i++) ledColors[i] = [Math.round(this.zoneColors.right[0] * masterBriFactor), Math.round(this.zoneColors.right[1] * masterBriFactor), Math.round(this.zoneColors.right[2] * masterBriFactor)];
      virtualStrip.setMultiLed(ledColors);

      this.updateZoneInspector([
        { name: 'Left Lightbar', rgb: this.zoneColors.left, leds: cLeft, startIdx: p1, endIdx: p2 },
        { name: 'Right Lightbar', rgb: this.zoneColors.right, leds: cRight, startIdx: p2, endIdx: p3 }
      ]);

      const avgR = Math.round((this.zoneColors.left[0] + this.zoneColors.right[0]) / 2);
      const avgG = Math.round((this.zoneColors.left[1] + this.zoneColors.right[1]) / 2);
      const avgB = Math.round((this.zoneColors.left[2] + this.zoneColors.right[2]) / 2);

      const monitor = document.getElementById('screenMonitorBox');
      if (monitor) {
        monitor.style.borderColor = `rgba(${avgR}, ${avgG}, ${avgB}, 0.75)`;
        monitor.style.boxShadow = `0 0 35px rgba(${avgR}, ${avgG}, ${avgB}, 0.5)`;
      }

      const ambientBg = document.getElementById('ambientBg');
      if (ambientBg) {
        ambientBg.style.background = `radial-gradient(circle at 50% 30%, rgba(${avgR}, ${avgG}, ${avgB}, 0.35) 0%, transparent 65%), linear-gradient(135deg, #05070e, #0a0e1c, #060913)`;
      }

      this.sendAmbilightPacket({
        transition: 0,
        seg: {
          i: [
            p1, p2, this.zoneColors.left,
            p2, p3, this.zoneColors.right
          ]
        }
      });

    } else if (this.mode === 'dominant') {
      // Vibrant continuous chroma-weighted dominant scene mode
      const imgData = this.sampleCtx.getImageData(0, startY, sw, activeHeight).data;
      let rSum = 0, gSum = 0, bSum = 0, totalW = 0;
      let fallbackR = 0, fallbackG = 0, fallbackB = 0, validPixelCount = 0;

      for (let i = 0; i < imgData.length; i += 16) {
        const r = imgData[i], g = imgData[i + 1], b = imgData[i + 2];
        if (r < 14 && g < 14 && b < 14) continue; // ignore letterbox black

        fallbackR += r; fallbackG += g; fallbackB += b; validPixelCount++;

        const max = Math.max(r, g, b);
        const min = Math.min(r, g, b);
        const chroma = max - min;
        // Smooth continuous chroma weight avoids discrete bucket hopping
        const weight = 1.0 + Math.pow(chroma / 255, 1.5) * 3.5;

        rSum += r * weight;
        gSum += g * weight;
        bSum += b * weight;
        totalW += weight;
      }

      let targetR = totalW > 0 ? rSum / totalW : (validPixelCount > 0 ? fallbackR / validPixelCount : 0);
      let targetG = totalW > 0 ? gSum / totalW : (validPixelCount > 0 ? fallbackG / validPixelCount : 0);
      let targetB = totalW > 0 ? bSum / totalW : (validPixelCount > 0 ? fallbackB / validPixelCount : 0);

      const satDom = this.effectiveSaturation || this.saturation;
      if (satDom > 1.0 && (targetR > 0 || targetG > 0 || targetB > 0)) {
        [targetR, targetG, targetB] = boostSaturation(targetR, targetG, targetB, satDom);
      }
      targetR = Math.max(this.blackFloor, Math.min(255, Math.round(targetR)));
      targetG = Math.max(this.blackFloor, Math.min(255, Math.round(targetG)));
      targetB = Math.max(this.blackFloor, Math.min(255, Math.round(targetB)));

      this.currentRGB = this.smoothColor(this.currentRGB, [targetR, targetG, targetB]);

      const [finalR, finalG, finalB] = this.currentRGB;
      const hex = rgbToHex(finalR, finalG, finalB);

      const chip = document.getElementById('liveSampledChip');
      if (chip) chip.style.backgroundColor = hex;
      const hexEl = document.getElementById('liveSampledHex');
      if (hexEl) hexEl.textContent = hex;

      const monitor = document.getElementById('screenMonitorBox');
      if (monitor) {
        monitor.style.borderColor = `rgba(${finalR}, ${finalG}, ${finalB}, 0.8)`;
        monitor.style.boxShadow = `0 0 40px rgba(${finalR}, ${finalG}, ${finalB}, 0.6)`;
      }

      const ambientBg = document.getElementById('ambientBg');
      if (ambientBg) {
        ambientBg.style.background = `radial-gradient(circle at 50% 30%, rgba(${finalR}, ${finalG}, ${finalB}, 0.35) 0%, transparent 65%), linear-gradient(135deg, #05070e, #0a0e1c, #060913)`;
      }

      virtualStrip.setUniformColor(
        Math.round(finalR * masterBriFactor),
        Math.round(finalG * masterBriFactor),
        Math.round(finalB * masterBriFactor)
      );

      this.sendAmbilightPacket({
        transition: 0,
        seg: {
          i: [0, ledCount, [finalR, finalG, finalB]]
        }
      });

    } else {
      // Smart chroma-weighted average mode
      const imgData = this.sampleCtx.getImageData(0, startY, sw, activeHeight).data;
      let rSum = 0, gSum = 0, bSum = 0, totalW = 0;

      for (let i = 0; i < imgData.length; i += 16) {
        const r = imgData[i], g = imgData[i + 1], b = imgData[i + 2];
        if (r < 14 && g < 14 && b < 14) continue;

        const max = Math.max(r, g, b), min = Math.min(r, g, b);
        const chroma = max - min;
        const weight = 1.0 + (chroma / 255) * 3.5;

        rSum += r * weight;
        gSum += g * weight;
        bSum += b * weight;
        totalW += weight;
      }

      let targetR = totalW ? rSum / totalW : 0;
      let targetG = totalW ? gSum / totalW : 0;
      let targetB = totalW ? bSum / totalW : 0;

      const satAvg = this.effectiveSaturation || this.saturation;
      if (satAvg > 1.0 && (targetR > 0 || targetG > 0 || targetB > 0)) {
        [targetR, targetG, targetB] = boostSaturation(targetR, targetG, targetB, satAvg);
      }
      targetR = Math.max(this.blackFloor, Math.min(255, Math.round(targetR)));
      targetG = Math.max(this.blackFloor, Math.min(255, Math.round(targetG)));
      targetB = Math.max(this.blackFloor, Math.min(255, Math.round(targetB)));

      this.currentRGB = this.smoothColor(this.currentRGB, [targetR, targetG, targetB]);

      const [finalR, finalG, finalB] = this.currentRGB;
      const hex = rgbToHex(finalR, finalG, finalB);

      const chip = document.getElementById('liveSampledChip');
      if (chip) chip.style.backgroundColor = hex;
      const hexEl = document.getElementById('liveSampledHex');
      if (hexEl) hexEl.textContent = hex;

      const monitor = document.getElementById('screenMonitorBox');
      if (monitor) {
        monitor.style.borderColor = `rgba(${finalR}, ${finalG}, ${finalB}, 0.75)`;
        monitor.style.boxShadow = `0 0 35px rgba(${finalR}, ${finalG}, ${finalB}, 0.5)`;
      }

      const ambientBg = document.getElementById('ambientBg');
      if (ambientBg) {
        ambientBg.style.background = `radial-gradient(circle at 50% 30%, rgba(${finalR}, ${finalG}, ${finalB}, 0.35) 0%, transparent 65%), linear-gradient(135deg, #05070e, #0a0e1c, #060913)`;
      }

      virtualStrip.setUniformColor(
        Math.round(finalR * masterBriFactor),
        Math.round(finalG * masterBriFactor),
        Math.round(finalB * masterBriFactor)
      );

      this.sendAmbilightPacket({
        transition: 0,
        seg: {
          i: [0, ledCount, [finalR, finalG, finalB]]
        }
      });
    }

    this.sampleCounter++;
    if (now - this.lastSampleRateTime >= 1000) {
      const sampleText = document.getElementById('sampleRateText');
      if (sampleText) sampleText.textContent = `${this.sampleCounter} updates/sec`;
      this.sampleCounter = 0;
      this.lastSampleRateTime = now;
    }
  }

  _sampleZone(data) {
    let rSum = 0, gSum = 0, bSum = 0, totalWeight = 0;
    let fallbackR = 0, fallbackG = 0, fallbackB = 0, count = 0;

    for (let i = 0; i < data.length; i += 16) {
      const r = data[i], g = data[i + 1], b = data[i + 2];
      if (r < 14 && g < 14 && b < 14) continue; // letterbox black

      fallbackR += r; fallbackG += g; fallbackB += b; count++;

      const max = Math.max(r, g, b), min = Math.min(r, g, b);
      const chroma = max - min;
      // Smooth continuous chroma weighting: vibrant colors smoothly dominate without bucket oscillation
      const weight = 1.0 + (chroma / 255) * 2.5;

      rSum += r * weight;
      gSum += g * weight;
      bSum += b * weight;
      totalWeight += weight;
    }

    let targetR = totalWeight > 0 ? rSum / totalWeight : (count > 0 ? fallbackR / count : 0);
    let targetG = totalWeight > 0 ? gSum / totalWeight : (count > 0 ? fallbackG / count : 0);
    let targetB = totalWeight > 0 ? bSum / totalWeight : (count > 0 ? fallbackB / count : 0);

    const sat = this.effectiveSaturation || this.saturation;
    if (sat > 1.0 && (targetR > 0 || targetG > 0 || targetB > 0)) {
      [targetR, targetG, targetB] = boostSaturation(targetR, targetG, targetB, sat);
    }

    return [
      Math.max(this.blackFloor, Math.min(255, Math.round(targetR))),
      Math.max(this.blackFloor, Math.min(255, Math.round(targetG))),
      Math.max(this.blackFloor, Math.min(255, Math.round(targetB)))
    ];
  }
}

const movieSync = new MovieSyncEngine();


// ====================================================================
// Advanced Music Reactive Sync Engine (FFT & Spectrum Color Mapping)
// ====================================================================
class MusicSyncEngine {
  constructor() {
    this.audioCtx = null;
    this.analyser = null;
    this.source = null;
    this.stream = null;
    this.active = false;
    this.audioSourceType = 'mic'; // 'mic', 'system', 'demo'

    // Synth Demo generator
    this.demoTimer = null;
    this.demoNodes = [];

    // Modes & Parameters
    this.mode = 'fullSpectrum'; // 'fullSpectrum', 'centerPulse', 'vuMeter', 'beatStrobe', 'freqRainbow', 'chillFlow'
    this.paletteName = 'cyberpunk';
    this.gain = 1.8;
    this.noiseGate = 15;
    this.beatThreshold = 1.25;
    this.decaySpeed = 0.84;

    this.bassEnergyHistory = new Array(30).fill(0);
    this.currentPulseBri = 0;
    this.targetHue = 0;

    // Per-LED Spectrum Array for smooth visual decay
    this.ledLevels = new Array(60).fill(0);
    this.peakLevels = new Array(60).fill(0);

    // Dynamic mode state buffers
    this.waveBuffer = new Float32Array(120);
    this.thermalBuffer = new Float32Array(120);
    this.starfieldStars = new Float32Array(120);
    this.cometPos = 0;
    this.kineticHue = 0;
    this.lastMusicSendTime = 0;
    this.lastMusicPayload = '';

    this.specCanvas = null;
    this.specCtx = null;
    this.waveCanvas = null;
    this.waveCtx = null;
  }

  sendMusicPacket(payload) {
    const now = performance.now();
    // Network pacing: ~30 packets/sec max (33ms throttle) to keep stream smooth & stable
    if (now - this.lastMusicSendTime < 33) {
      return;
    }

    this.lastMusicSendTime = now;
    payload.isStream = true;
    wled.send(payload);
  }

  init() {
    this.specCanvas = document.getElementById('audioSpectrumCanvas');
    if (this.specCanvas) this.specCtx = this.specCanvas.getContext('2d');
    this.waveCanvas = document.getElementById('audioWaveformCanvas');
    if (this.waveCanvas) this.waveCtx = this.waveCanvas.getContext('2d');
  }

  setSource(type) {
    if (this.active) {
      this.stop();
      this.audioSourceType = type;
      this.start();
    } else {
      this.audioSourceType = type;
    }

    document.querySelectorAll('.btn-source').forEach(btn => {
      btn.classList.toggle('active', btn.dataset.source === type);
    });

    const statusMap = {
      mic: 'Source: Microphone / Headset',
      system: 'Source: System Audio (Spotify / YouTube)',
      demo: 'Source: Built-in Synthwave Generator'
    };
    document.getElementById('audioSourceStatus').textContent = statusMap[type] || 'Source: Audio';
  }

  async start() {
    try {
      const isLocalhost = typeof window !== 'undefined' && (window.location.hostname === 'localhost' || window.location.hostname === '127.0.0.1');
      const isSecure = typeof window !== 'undefined' && (window.isSecureContext || isLocalhost);

      if ((this.audioSourceType === 'mic' || this.audioSourceType === 'system') && (!isSecure || !navigator.mediaDevices || typeof navigator.mediaDevices.getUserMedia !== 'function')) {
        const targetIp = APP_STATE.ip || defaultTargetIp;
        const localUrl = `http://localhost:8080/?ip=${targetIp}&autostart=music`;
        showToast('Microphone/System audio requires localhost. Redirecting to http://localhost:8080...', 4000);
        setTimeout(() => {
          const opened = window.open(localUrl, '_blank');
          if (!opened) window.location.href = localUrl;
        }, 500);
        return;
      }
      this.audioCtx = new (window.AudioContext || window.webkitAudioContext)();
      if (this.audioCtx.state === 'suspended') {
        await this.audioCtx.resume();
      }

      this.analyser = this.audioCtx.createAnalyser();
      this.analyser.fftSize = 256;
      this.analyser.smoothingTimeConstant = 0.72;

      if (this.audioSourceType === 'mic') {
        this.stream = await navigator.mediaDevices.getUserMedia({
          audio: {
            echoCancellation: false,
            noiseSuppression: false,
            autoGainControl: false
          }
        });
        this.source = this.audioCtx.createMediaStreamSource(this.stream);
        this.source.connect(this.analyser);
      } else if (this.audioSourceType === 'system') {
        // High fidelity system / tab audio via getDisplayMedia
        this.stream = await navigator.mediaDevices.getDisplayMedia({
          video: true,
          audio: true
        });

        const audioTracks = this.stream.getAudioTracks();
        if (audioTracks.length === 0) {
          showToast('No audio track selected! Make sure "Share audio" is checked.');
          this.stop();
          return;
        }

        const videoTracks = this.stream.getVideoTracks();
        if (videoTracks.length > 0) {
          const videoTrack = videoTracks[0];
          if (videoTrack && videoTrack.label) {
            let label = videoTrack.label.replace(/ - YouTube.*$/i, '').replace(/ - Spotify.*$/i, '');
            let parts = label.split(' - ');
            let artist = 'Unknown';
            let title = label;
            if (parts.length >= 2) {
              artist = parts[0].trim();
              title = parts.slice(1).join(' - ').replace(/\(Official.*?\)/ig, '').replace(/\[Official.*?\]/ig, '').trim();
            }
            if (window.oledStudio) {
              window.oledStudio.setMediaTrack({
                title: title.substring(0, 32),
                artist: artist.substring(0, 24),
                app: videoTrack.label.toLowerCase().includes('spot') ? 'spotify' : 'youtube',
                playing: true
              }, true);
              window.oledStudio.fetchOnlineAlbumArt(title, artist);
            }
          }
        }

        // Stop video immediately to save GPU
        this.stream.getVideoTracks().forEach(t => t.stop());

        this.source = this.audioCtx.createMediaStreamSource(this.stream);
        this.source.connect(this.analyser);
      } else if (this.audioSourceType === 'demo') {
        this.startSynthDemo();
      }

      // Connect to destination through a gain node so Web Audio pulls frames unconditionally
      const sinkGain = this.audioCtx.createGain();
      sinkGain.gain.value = (this.audioSourceType === 'demo') ? 0.15 : 0; // audible for demo, silent for mic/system to avoid feedback
      this.analyser.connect(sinkGain);
      sinkGain.connect(this.audioCtx.destination);

      this.active = true;

      document.getElementById('btnStartMusicSync').classList.add('hide');
      document.getElementById('btnStopMusicSync').classList.remove('hide');
      document.getElementById('musicActiveBadge').classList.remove('hide');

      showToast(`Audio Sync Active (${this.audioSourceType.toUpperCase()})`);
      // Initialize WLED for real-time streaming: turn on, solid effect 0, unfreeze
      wled.send({
        on: true,
        bri: APP_STATE.brightness,
        transition: 0,
        seg: { fx: 0, frz: false }
      }, true);
      this.loop();
    } catch (err) {
      console.warn('Audio start error:', err);
      showToast('Could not start audio listener: ' + (err.message || 'Permission denied'));
      this.stop();
    }
  }

  startSynthDemo() {
    // Rich multi-oscillator synthwave loop covering bass, mids, and treble
    const masterGain = this.audioCtx.createGain();
    masterGain.gain.value = 0.8;
    masterGain.connect(this.analyser);

    let step = 0;
    const bpm = 128;
    const interval = (60 / bpm / 2) * 1000;

    const playBeat = () => {
      if (!this.active || this.audioSourceType !== 'demo') return;

      const now = this.audioCtx.currentTime;

      // 1. Heavy Sub-Bass Kick on beats 0, 2, 4, 6
      if (step % 2 === 0) {
        const osc = this.audioCtx.createOscillator();
        const gain = this.audioCtx.createGain();
        osc.frequency.setValueAtTime(160, now);
        osc.frequency.exponentialRampToValueAtTime(35, now + 0.18);
        gain.gain.setValueAtTime(1.0, now);
        gain.gain.exponentialRampToValueAtTime(0.001, now + 0.22);
        osc.connect(gain);
        gain.connect(masterGain);
        osc.start(now);
        osc.stop(now + 0.22);
      }

      // 2. Crisp Hi-Hat / Shaker (Treble 4kHz - 10kHz) on every 8th note
      {
        const osc = this.audioCtx.createOscillator();
        const gain = this.audioCtx.createGain();
        osc.type = 'sine';
        osc.frequency.setValueAtTime(6500 + Math.random() * 2000, now);
        gain.gain.setValueAtTime(0.35, now);
        gain.gain.exponentialRampToValueAtTime(0.001, now + 0.06);
        osc.connect(gain);
        gain.connect(masterGain);
        osc.start(now);
        osc.stop(now + 0.06);
      }

      // 3. Midrange Snare / Clap on beat 2 & 6
      if (step % 4 === 2) {
        const osc = this.audioCtx.createOscillator();
        const gain = this.audioCtx.createGain();
        osc.type = 'triangle';
        osc.frequency.setValueAtTime(320, now);
        osc.frequency.exponentialRampToValueAtTime(120, now + 0.15);
        gain.gain.setValueAtTime(0.6, now);
        gain.gain.exponentialRampToValueAtTime(0.01, now + 0.15);
        osc.connect(gain);
        gain.connect(masterGain);
        osc.start(now);
        osc.stop(now + 0.15);
      }

      // 4. Synth Melody / Arpeggio chords
      const melodyFreqs = [220, 261.63, 293.66, 329.63, 392.00, 440.00];
      const freq = melodyFreqs[step % melodyFreqs.length];
      const leadOsc = this.audioCtx.createOscillator();
      const leadGain = this.audioCtx.createGain();
      leadOsc.type = 'sawtooth';
      leadOsc.frequency.setValueAtTime(freq, now);
      leadGain.gain.setValueAtTime(0.25, now);
      leadGain.gain.exponentialRampToValueAtTime(0.01, now + 0.18);
      leadOsc.connect(leadGain);
      leadGain.connect(masterGain);
      leadOsc.start(now);
      leadOsc.stop(now + 0.18);

      step++;
      this.demoTimer = setTimeout(playBeat, interval);
    };

    playBeat();
  }

  stop() {
    this.active = false;
    clearTimeout(this.demoTimer);

    if (this.stream) {
      this.stream.getTracks().forEach(t => t.stop());
      this.stream = null;
    }
    if (this.audioCtx) {
      this.audioCtx.close().catch(() => {});
      this.audioCtx = null;
    }

    document.getElementById('btnStartMusicSync').classList.remove('hide');
    document.getElementById('btnStopMusicSync').classList.add('hide');
    document.getElementById('musicActiveBadge').classList.add('hide');
    document.getElementById('beatPill').classList.remove('flash');

    if (this.specCtx && this.specCanvas) this.specCtx.clearRect(0, 0, this.specCanvas.width, this.specCanvas.height);
    if (this.waveCtx && this.waveCanvas) this.waveCtx.clearRect(0, 0, this.waveCanvas.width, this.waveCanvas.height);

    // Unfreeze WLED and restore normal transition and state
    wled.send({
      transition: 7,
      v: false,
      on: APP_STATE.power,
      bri: APP_STATE.brightness,
      seg: {
        frz: false,
        col: APP_STATE.colors,
        fx: APP_STATE.currentFx
      }
    }, true);
  }

  loop() {
    if (!this.active) return;

    const bufferLength = this.analyser.frequencyBinCount; // 128 bins
    const freqData = new Uint8Array(bufferLength);
    const timeData = new Uint8Array(bufferLength);

    this.analyser.getByteFrequencyData(freqData);
    this.analyser.getByteTimeDomainData(timeData);

    this.renderVisualizer(freqData, timeData);
    this.processAudio(freqData);

    requestAnimationFrame(() => this.loop());
  }

  renderVisualizer(freqData, timeData) {
    if (!this.specCanvas || !this.specCtx || !this.waveCanvas || !this.waveCtx) {
      this.init();
    }
    if (!this.specCanvas || !this.specCtx || !this.waveCanvas || !this.waveCtx) return;

    const sw = this.specCanvas.width;
    const sh = this.specCanvas.height;
    this.specCtx.clearRect(0, 0, sw, sh);

    const barCount = 48;
    const barWidth = (sw / barCount) - 2;

    if (!this.peaks || this.peaks.length !== barCount) {
      this.peaks = new Array(barCount).fill(0);
    }

    for (let i = 0; i < barCount; i++) {
      // Logarithmic sampling for natural human ear frequency response
      const logIdx = Math.floor(Math.pow(i / barCount, 1.5) * (freqData.length - 1));
      const val = Math.min(255, (freqData[logIdx] || 0) * this.gain);
      const barHeight = Math.max(3, (val / 255) * (sh - 12));

      // Gravity decay on peak caps
      this.peaks[i] = Math.max(barHeight, (this.peaks[i] || 0) - 1.8);

      const [r, g, b] = samplePalette(this.paletteName, i / barCount);

      // Main bar gradient
      const grad = this.specCtx.createLinearGradient(0, sh, 0, sh - barHeight);
      grad.addColorStop(0, `rgba(${r}, ${g}, ${b}, 0.3)`);
      grad.addColorStop(1, `rgb(${r}, ${g}, ${b})`);

      this.specCtx.fillStyle = grad;
      this.specCtx.fillRect(i * (barWidth + 2), sh - barHeight, barWidth, barHeight);

      // Floating neon peak cap
      this.specCtx.fillStyle = '#ffffff';
      this.specCtx.shadowColor = `rgb(${r}, ${g}, ${b})`;
      this.specCtx.shadowBlur = 6;
      this.specCtx.fillRect(i * (barWidth + 2), sh - this.peaks[i] - 3, barWidth, 2);
      this.specCtx.shadowBlur = 0;
    }

    // Waveform Oscilloscope
    const ww = this.waveCanvas.width;
    const wh = this.waveCanvas.height;
    this.waveCtx.clearRect(0, 0, ww, wh);

    this.waveCtx.lineWidth = 2;
    this.waveCtx.strokeStyle = '#06b6d4';
    this.waveCtx.shadowColor = '#06b6d4';
    this.waveCtx.shadowBlur = 8;
    this.waveCtx.beginPath();

    const sliceWidth = ww / timeData.length;
    let x = 0;
    for (let i = 0; i < timeData.length; i++) {
      const v = timeData[i] / 128.0;
      const y = (v * wh) / 2;
      if (i === 0) this.waveCtx.moveTo(x, y);
      else this.waveCtx.lineTo(x, y);
      x += sliceWidth;
    }
    this.waveCtx.stroke();
    this.waveCtx.shadowBlur = 0;
  }

  processAudio(freqData) {
    const ledCount = APP_STATE.ledCount;

    // 1. Calculate Frequency Energy Bands
    // Bass: bins 1 - 6 (~20 - 200 Hz)
    let bass = 0;
    for (let i = 1; i <= 6; i++) bass += freqData[i];
    bass = (bass / 6) * this.gain;

    // Mid: bins 7 - 24 (~200 - 1500 Hz)
    let mid = 0;
    for (let i = 7; i <= 24; i++) mid += freqData[i];
    mid = (mid / 18) * this.gain;

    // Treble: bins 25 - 60 (~1500 - 8000 Hz)
    let treble = 0;
    for (let i = 25; i <= 60; i++) treble += freqData[i];
    treble = (treble / 36) * this.gain;

    // Apply Noise Gate
    if (bass < this.noiseGate) bass = 0;
    if (mid < this.noiseGate) mid = 0;
    if (treble < this.noiseGate) treble = 0;

    // Update Energy Fill Bars
    document.getElementById('meterBass').style.width = `${Math.min(100, (bass / 255) * 100)}%`;
    document.getElementById('meterMid').style.width = `${Math.min(100, (mid / 255) * 100)}%`;
    document.getElementById('meterTreble').style.width = `${Math.min(100, (treble / 255) * 100)}%`;

    // Dynamic Beat Detection
    const avgBass = this.bassEnergyHistory.reduce((a, b) => a + b, 0) / this.bassEnergyHistory.length;
    this.bassEnergyHistory.shift();
    this.bassEnergyHistory.push(bass);

    const isBeat = bass > 45 && bass > (avgBass * this.beatThreshold);
    const beatPill = document.getElementById('beatPill');

    if (isBeat) {
      beatPill.classList.add('flash');
      this.currentPulseBri = 255;
    } else {
      beatPill.classList.remove('flash');
      this.currentPulseBri *= this.decaySpeed;
    }

    // Master Brightness Factor
    const masterBriFactor = APP_STATE.brightness / 255;

    // ====================================================================
    // SPECTRUM COLOR PROCESSING & DISPATCH
    // ====================================================================
    const ledColors = [];

    if (this.mode === 'fullSpectrum') {
      // 1. Full 60-LED Equalizer: maps logarithmic frequency bands to each LED
      for (let i = 0; i < ledCount; i++) {
        const normPos = i / (ledCount - 1);
        const binIdx = Math.floor(Math.pow(normPos, 1.5) * (freqData.length - 1));
        const rawAmp = (freqData[binIdx] || 0) * this.gain;
        const amp = rawAmp > this.noiseGate ? Math.min(255, rawAmp) : 0;

        this.ledLevels[i] = Math.max(amp, (this.ledLevels[i] || 0) * this.decaySpeed);
        const intensity = (this.ledLevels[i] / 255) * masterBriFactor;

        const [baseR, baseG, baseB] = samplePalette(this.paletteName, normPos);

        ledColors.push([
          Math.round(baseR * intensity),
          Math.round(baseG * intensity),
          Math.round(baseB * intensity)
        ]);
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'symmetricalMirror') {
      // 7. Symmetrical Dual Equalizer: Center bass, mirrored out to edges
      const half = Math.floor(ledCount / 2);
      const halfColors = [];
      for (let d = 0; d < half; d++) {
        const norm = d / (half - 1);
        const binIdx = Math.floor(Math.pow(norm, 1.4) * (freqData.length - 1));
        const rawAmp = (freqData[binIdx] || 0) * this.gain;
        const amp = rawAmp > this.noiseGate ? Math.min(255, rawAmp) : 0;
        this.ledLevels[d] = Math.max(amp, (this.ledLevels[d] || 0) * this.decaySpeed);
        const intensity = (this.ledLevels[d] / 255) * masterBriFactor;
        const [r, g, b] = samplePalette(this.paletteName, norm);
        halfColors.push([Math.round(r * intensity), Math.round(g * intensity), Math.round(b * intensity)]);
      }

      for (let i = 0; i < ledCount; i++) {
        if (i < half) {
          ledColors[i] = halfColors[half - 1 - i];
        } else {
          ledColors[i] = halfColors[i - half] || [0, 0, 0];
        }
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'thermalHeatmap') {
      // 8. Dynamic Thermal Heatmap: Energy density spectral thermal dissipation
      for (let i = 0; i < ledCount; i++) {
        const norm = i / (ledCount - 1);
        const binIdx = Math.floor(Math.pow(norm, 1.3) * (freqData.length - 1));
        const rawAmp = (freqData[binIdx] || 0) * this.gain;
        const amp = rawAmp > this.noiseGate ? (rawAmp / 255) : 0;
        
        this.thermalBuffer[i] = Math.max(amp, this.thermalBuffer[i] * 0.90);
        const heat = Math.min(1.0, this.thermalBuffer[i]);

        let r = 0, g = 0, b = 0;
        if (heat < 0.25) {
          b = Math.round(heat * 4 * 255);
        } else if (heat < 0.5) {
          const t = (heat - 0.25) * 4;
          g = Math.round(t * 255);
          b = Math.round((1 - t) * 255);
        } else if (heat < 0.75) {
          const t = (heat - 0.5) * 4;
          r = Math.round(t * 255);
          g = 255;
        } else {
          const t = (heat - 0.75) * 4;
          r = 255;
          g = Math.round((1 - t * 0.5) * 255);
          b = Math.round(t * 255);
        }

        ledColors.push([
          Math.round(r * masterBriFactor),
          Math.round(g * masterBriFactor),
          Math.round(b * masterBriFactor)
        ]);
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'frequencyWave') {
      // 9. Traveling Wave Ripple: Acoustic ripples propagate down strip
      for (let i = ledCount - 1; i > 0; i--) {
        this.waveBuffer[i] = this.waveBuffer[i - 1] * 0.94;
      }
      const kickImpulse = isBeat ? Math.min(1.0, (bass / 255) * 1.3) : (bass > this.noiseGate ? (bass / 255) * 0.6 : 0);
      this.waveBuffer[0] = Math.max(this.waveBuffer[0], kickImpulse);

      for (let i = 0; i < ledCount; i++) {
        const norm = i / (ledCount - 1);
        const [r, g, b] = samplePalette(this.paletteName, norm);
        const amp = Math.min(1.0, this.waveBuffer[i] * masterBriFactor);
        ledColors.push([
          Math.round(r * amp),
          Math.round(g * amp),
          Math.round(b * amp)
        ]);
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'kineticPulse') {
      // 10. Kinetic Dance Blitz: Club strobe with dynamic drops
      if (isBeat) {
        this.kineticHue = (this.kineticHue + 60) % 360;
        this.currentPulseBri = 255;
      }
      const activeBri = Math.max(8, Math.round(this.currentPulseBri * masterBriFactor));
      const [r, g, b] = hsvToRgb(this.kineticHue, 1.0, 1.0);
      const [rAlt, gAlt, bAlt] = hsvToRgb((this.kineticHue + 180) % 360, 1.0, 1.0);

      for (let i = 0; i < ledCount; i++) {
        const isAlt = (i % 4 < 2);
        const [curR, curG, curB] = isAlt ? [r, g, b] : [rAlt, gAlt, bAlt];
        const fade = activeBri / 255;
        ledColors.push([
          Math.round(curR * fade),
          Math.round(curG * fade),
          Math.round(curB * fade)
        ]);
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'starfield') {
      // 11. Audio Starfield Sparkle: Twinkling starlight constellations
      for (let i = 0; i < ledCount; i++) {
        this.starfieldStars[i] = (this.starfieldStars[i] || 0) * 0.84;
      }
      if (treble > 40 || mid > 70) {
        const sparks = Math.floor(Math.random() * 3) + 1;
        for (let s = 0; s < sparks; s++) {
          const idx = Math.floor(Math.random() * ledCount);
          this.starfieldStars[idx] = 255;
        }
      }

      const ambientLevel = 0.15 * masterBriFactor;
      const [baseR, baseG, baseB] = samplePalette(this.paletteName, 0.5);

      for (let i = 0; i < ledCount; i++) {
        const starVal = (this.starfieldStars[i] / 255) * masterBriFactor;
        const r = Math.min(255, Math.round(baseR * ambientLevel + 255 * starVal));
        const g = Math.min(255, Math.round(baseG * ambientLevel + 255 * starVal));
        const b = Math.min(255, Math.round(baseB * ambientLevel + 255 * starVal));
        ledColors.push([r, g, b]);
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'bpmChase') {
      // 12. Tempo Chase Comet: Accelerating reactive rhythm comet
      const speed = Math.max(0.4, ((bass * 0.6 + mid * 0.4) / 180) * 3.0);
      this.cometPos = (this.cometPos + speed) % ledCount;

      for (let i = 0; i < ledCount; i++) {
        let dist = this.cometPos - i;
        if (dist < 0) dist += ledCount;

        if (dist < 10) {
          const tailFade = Math.pow(1 - (dist / 10), 1.8);
          const [r, g, b] = samplePalette(this.paletteName, dist / 10);
          ledColors.push([
            Math.round(r * tailFade * masterBriFactor),
            Math.round(g * tailFade * masterBriFactor),
            Math.round(b * tailFade * masterBriFactor)
          ]);
        } else {
          ledColors.push([0, 0, 0]);
        }
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'centerPulse') {
      // 2. Center-Out Bass Explosion: bass in center expanding outwards
      const half = Math.floor(ledCount / 2);
      for (let i = 0; i < ledCount; i++) {
        const distFromCenter = Math.abs(i - half) / half;
        let amp;

        if (distFromCenter < 0.35) {
          amp = bass;
        } else if (distFromCenter < 0.7) {
          amp = mid;
        } else {
          amp = treble;
        }

        this.ledLevels[i] = Math.max(amp, (this.ledLevels[i] || 0) * this.decaySpeed);
        const intensity = Math.min(1.0, (this.ledLevels[i] / 255) * masterBriFactor);

        const [baseR, baseG, baseB] = samplePalette(this.paletteName, distFromCenter);

        ledColors.push([
          Math.round(baseR * intensity),
          Math.round(baseG * intensity),
          Math.round(baseB * intensity)
        ]);
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'vuMeter') {
      // 3. Studio VU Peak Meter: fills the strip by total energy
      const totalVolume = Math.min(1.0, (bass * 0.5 + mid * 0.35 + treble * 0.15) / 255);
      const litLeds = Math.round(totalVolume * ledCount);

      for (let i = 0; i < ledCount; i++) {
        const norm = i / (ledCount - 1);
        if (i <= litLeds) {
          const [r, g, b] = samplePalette(this.paletteName, norm);
          ledColors.push([
            Math.round(r * masterBriFactor),
            Math.round(g * masterBriFactor),
            Math.round(b * masterBriFactor)
          ]);
        } else {
          ledColors.push([0, 0, 0]);
        }
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'beatStrobe') {
      // 4. Bass Kick Strobe + Treble Sparkle
      const activeBri = Math.max(5, Math.round(this.currentPulseBri * masterBriFactor));
      const [mainR, mainG, mainB] = samplePalette(this.paletteName, 0.2);

      for (let i = 0; i < ledCount; i++) {
        if (treble > 80 && Math.random() < 0.12) {
          ledColors.push([
            Math.round(255 * masterBriFactor),
            Math.round(255 * masterBriFactor),
            Math.round(255 * masterBriFactor)
          ]);
        } else {
          const fade = activeBri / 255;
          ledColors.push([
            Math.round(mainR * fade),
            Math.round(mainG * fade),
            Math.round(mainB * fade)
          ]);
        }
      }

      virtualStrip.setMultiLed(ledColors);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ...ledColors] }
      });

    } else if (this.mode === 'freqRainbow') {
      // 5. Melody Pitch Chromagram
      let maxIdx = 1, maxVal = 0;
      for (let i = 1; i < 48; i++) {
        if (freqData[i] > maxVal) { maxVal = freqData[i]; maxIdx = i; }
      }
      this.targetHue = (this.targetHue + (maxIdx * 4)) % 360;
      const [r, g, b] = hsvToRgb(this.targetHue, 1.0, 1.0);
      const bri = Math.max(5, Math.round(Math.min(255, (bass + mid) * 0.75 * masterBriFactor)));

      virtualStrip.setUniformColor(r, g, b);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ledCount, [r, g, b]] }
      });

    } else if (this.mode === 'chillFlow') {
      // 6. Chill Ambient Breathe
      const energy = (bass * 0.4 + mid * 0.4 + treble * 0.2) / 255;
      const bri = Math.max(5, Math.round(energy * APP_STATE.brightness));
      const [r, g, b] = samplePalette(this.paletteName, Math.min(1.0, energy * 1.5));

      virtualStrip.setUniformColor(r, g, b);
      this.sendMusicPacket({
        transition: 0,
        seg: { i: [0, ledCount, [r, g, b]] }
      });
    }
  }
}

const musicSync = new MusicSyncEngine();


// ====================================================================
// UI Helpers & Event Listeners
// ====================================================================
function updateActiveColor(r, g, b, sendToDevice = false) {
  APP_STATE.colors[APP_STATE.activeSlot] = [r, g, b];
  updateColorSlotsUI();
  updateCenterPreview(r, g, b);

  document.getElementById('sliderR').value = r;
  document.getElementById('sliderG').value = g;
  document.getElementById('sliderB').value = b;
  document.getElementById('valR').textContent = r;
  document.getElementById('valG').textContent = g;
  document.getElementById('valB').textContent = b;
  document.getElementById('hexInput').value = rgbToHex(r, g, b);

  // Adaptive dynamic accent variables for Glassmorphism 2.0
  document.documentElement.style.setProperty('--dynamic-accent', `rgb(${r}, ${g}, ${b})`);
  document.documentElement.style.setProperty('--dynamic-glow', `rgba(${r}, ${g}, ${b}, 0.45)`);

  const islandRgbDot = document.getElementById('islandRgbDot');
  if (islandRgbDot) {
    islandRgbDot.style.backgroundColor = `rgb(${r}, ${g}, ${b})`;
    islandRgbDot.style.boxShadow = `0 0 10px rgba(${r}, ${g}, ${b}, 0.8)`;
  }

  virtualStrip.setUniformColor(r, g, b);

  if (sendToDevice) {
    if (APP_STATE.activeLedTarget === 'internal') {
      const hex = rgbToHex(r, g, b).replace('#', '');
      const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
      fetch(`http://${targetIp}/set?rgb_mode=4&rgb_hex=${hex}`).catch(() => {});
      const internalDot = document.getElementById('targetInternalSwatch');
      if (internalDot) {
        internalDot.style.backgroundColor = `rgb(${r}, ${g}, ${b})`;
        internalDot.style.boxShadow = `0 0 12px rgb(${r}, ${g}, ${b})`;
      }
      const picker = document.getElementById('pickerInternalRgb');
      if (picker) picker.value = '#' + hex;
      const hexIn = document.getElementById('hexInternalRgb');
      if (hexIn) hexIn.value = hex.toUpperCase();
      const dotCard = document.getElementById('dotInternalRgb');
      if (dotCard) {
        dotCard.style.backgroundColor = `rgb(${r}, ${g}, ${b})`;
        dotCard.style.boxShadow = `0 0 14px rgb(${r}, ${g}, ${b})`;
      }
    } else {
      wled.send({
        seg: { col: APP_STATE.colors, fx: 0 }
      });
    }
  }
}

function updateColorSlotsUI() {
  for (let i = 0; i < 3; i++) {
    const [r, g, b] = APP_STATE.colors[i] || [0, 0, 0];
    const swatch = document.getElementById(`slot${i}Swatch`);
    if (swatch) swatch.style.backgroundColor = `rgb(${r}, ${g}, ${b})`;
  }
}

function updateCenterPreview(r, g, b) {
  const preview = document.getElementById('wheelCenterPreview');
  if (preview) preview.style.backgroundColor = `rgb(${r}, ${g}, ${b})`;
}

function updatePowerUI(isOn) {
  const btn = document.getElementById('masterPowerBtn');
  const txt = document.getElementById('powerText');
  const fabBtn = document.getElementById('fabPowerBtn');
  const fabTxt = document.getElementById('fabPowerText');
  if (isOn) {
    btn?.classList.remove('off');
    if (txt) txt.textContent = 'ON';
    fabBtn?.classList.add('fab-active');
    if (fabTxt) fabTxt.textContent = 'ON';
  } else {
    btn?.classList.add('off');
    if (txt) txt.textContent = 'OFF';
    fabBtn?.classList.remove('fab-active');
    if (fabTxt) fabTxt.textContent = 'OFF';
  }
}

function updateBrightnessUI(val) {
  const pct = Math.round((val / 255) * 100);

  const masterSlider = document.getElementById('sliderMasterBri');
  if (masterSlider) masterSlider.value = val;
  const briValText = document.getElementById('briValueText');
  if (briValText) briValText.textContent = `${pct}% (${val})`;

  const headerSlider = document.getElementById('headerMasterBri');
  if (headerSlider) headerSlider.value = val;
  const headerBriText = document.getElementById('headerBriText');
  if (headerBriText) headerBriText.textContent = `${pct}%`;

  const movieSlider = document.getElementById('sliderMovieBri');
  if (movieSlider) movieSlider.value = val;
  const movieBriText = document.getElementById('movieBriValText');
  if (movieBriText) movieBriText.textContent = `${pct}% (${val})`;

  const musicSlider = document.getElementById('sliderMusicBri');
  if (musicSlider) musicSlider.value = val;
  const musicBriText = document.getElementById('musicBriValText');
  if (musicBriText) musicBriText.textContent = `${pct}% (${val})`;
}

function setGlobalBrightness(val, sourceId = '') {
  const bri = Math.max(0, Math.min(255, parseInt(val, 10)));
  APP_STATE.brightness = bri;
  updateBrightnessUI(bri);
  if (APP_STATE.activeLedTarget === 'internal') {
    const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
    fetch(`http://${targetIp}/set?rgb_bri=${bri}`).catch(() => {});
    const rgbBri = document.getElementById('sliderInternalBri');
    if (rgbBri) rgbBri.value = bri;
    const rgbVal = document.getElementById('valInternalBri');
    if (rgbVal) rgbVal.textContent = Math.round((bri / 255) * 100) + '%';
  } else {
    wled.send({ bri: bri });
  }
}

function updateSyncUI(send, recv) {
  const syncBtn = document.getElementById('headerSyncBtn');
  const syncText = document.getElementById('headerSyncText');
  const checkSend = document.getElementById('checkSyncSend');
  const checkRecv = document.getElementById('checkSyncRecv');

  if (syncBtn) {
    if (send) {
      syncBtn.classList.add('active');
      if (syncText) syncText.textContent = 'SYNC ACTIVE';
    } else {
      syncBtn.classList.remove('active');
      if (syncText) syncText.textContent = 'SYNC OFF';
    }
  }
  if (checkSend) checkSend.checked = !!send;
  if (checkRecv) checkRecv.checked = !!recv;
}

function renderDiscoveredNodes(nodes) {
  const container = document.getElementById('discoveredNodesList') || document.getElementById('discoveredNodesGrid');
  const countBadge = document.getElementById('nodesCountBadge');
  if (!container) return;
  container.innerHTML = '';

  const total = (nodes && nodes.length) ? nodes.length : 1;
  if (countBadge) countBadge.textContent = `${total} DEV`;

  const currentCard = document.createElement('div');
  currentCard.className = 'node-card active';
  currentCard.innerHTML = `
    <div class="node-status-bar">
      <span class="status-dot connected"></span>
      <span class="node-role-badge">PRIMARY ACTIVE</span>
    </div>
    <strong class="node-name">${APP_STATE.name || 'WLED Ambient Hub'}</strong>
    <span class="node-ip">${wled.ip}</span>
    <span class="node-arch">ESP32 • ${APP_STATE.ledCount} LEDs</span>
  `;
  container.appendChild(currentCard);

  if (nodes && nodes.length > 0) {
    nodes.forEach(node => {
      if (node.ip === wled.ip) return;
      const card = document.createElement('div');
      card.className = 'node-card';
      card.innerHTML = `
        <div class="node-status-bar">
          <span class="status-dot connected"></span>
          <span class="node-role-badge">SYNC NODE</span>
        </div>
        <strong class="node-name">${node.name || 'WLED Device'}</strong>
        <span class="node-ip">${node.ip}</span>
        <span class="node-arch">${node.type || 'ESP32/ESP8266'}</span>
        <button class="glass-btn btn-xs mt-2" data-switch-ip="${node.ip}">Switch to this Device</button>
      `;
      const btn = card.querySelector('button');
      if (btn) {
        btn.addEventListener('click', () => {
          wled.setIp(node.ip);
          showToast(`Switched target to ${node.ip}`);
        });
      }
      container.appendChild(card);
    });
  }
}

function updateStatus(text, isConnected) {
  const dot = document.getElementById('statusDot');
  const ipText = document.getElementById('displayIp');
  if (dot) {
    dot.className = isConnected ? 'status-dot connected' : 'status-dot disconnected';
  }
  if (ipText) ipText.textContent = APP_STATE.ip;
}

function showToast(msg) {
  const toast = document.getElementById('globalToast');
  const toastMsg = document.getElementById('toastMessage');
  if (!toast || !toastMsg) return;

  toastMsg.textContent = msg;
  toast.classList.remove('hide');
  clearTimeout(toast._timer);
  toast._timer = setTimeout(() => toast.classList.add('hide'), 3500);
}

// Render Effects Grid
function renderEffectsGrid(effects) {
  const container = document.getElementById('effectsGrid');
  if (!container) return;

  document.getElementById('effectCountBadge').textContent = `${effects.length} effects`;
  container.innerHTML = '';

  effects.forEach((name, idx) => {
    const btn = document.createElement('button');
    btn.className = `fx-item-btn ${idx === APP_STATE.currentFx ? 'active' : ''}`;
    btn.id = `fxItemBtn_${idx}`;
    btn.textContent = `${idx}: ${name}`;
    btn.title = name;
    btn.addEventListener('click', () => {
      APP_STATE.currentFx = idx;
      highlightActiveEffect(idx);
      wled.send({ seg: { fx: idx } }, true);
      showToast(`Effect: ${name}`);
    });
    container.appendChild(btn);
  });
}

function highlightActiveEffect(id) {
  document.querySelectorAll('.fx-item-btn').forEach(btn => btn.classList.remove('active'));
  const active = document.getElementById(`fxItemBtn_${id}`);
  if (active) active.classList.add('active');
}

// Render Palettes Grid
function renderPalettesGrid(palettes) {
  const container = document.getElementById('palettesGrid');
  if (!container) return;

  document.getElementById('paletteCountBadge').textContent = `${palettes.length} palettes`;
  container.innerHTML = '';

  palettes.forEach((name, idx) => {
    const btn = document.createElement('button');
    btn.className = `pal-item-btn ${idx === APP_STATE.currentPal ? 'active' : ''}`;
    btn.id = `palItemBtn_${idx}`;
    btn.textContent = name;
    btn.title = name;
    btn.addEventListener('click', () => {
      APP_STATE.currentPal = idx;
      highlightActivePalette(idx);
      wled.send({ seg: { pal: idx } }, true);
      showToast(`Palette: ${name}`);
    });
    container.appendChild(btn);
  });
}

function highlightActivePalette(id) {
  document.querySelectorAll('.pal-item-btn').forEach(btn => btn.classList.remove('active'));
  const active = document.getElementById(`palItemBtn_${id}`);
  if (active) active.classList.add('active');
}

// ====================================================================
// Preset Customization Studio, Hardware Cards & Quick Scenes
// ====================================================================
let currentRenamingSlot = null;

function highlightActivePreset(slotId) {
  document.querySelectorAll('.hardware-preset-card').forEach(c => {
    if (parseInt(c.dataset.slot, 10) === parseInt(slotId, 10)) {
      c.classList.add('active-hardware-preset');
    } else {
      c.classList.remove('active-hardware-preset');
    }
  });
}

function updatePresetSlotOptions(selectedSlot) {
  const select = document.getElementById('presetSlotSelect');
  if (!select) return;

  const presets = APP_STATE.presetsList || {};
  const existingSlots = Object.keys(presets)
    .map(Number)
    .filter(n => n > 0 && !isNaN(n));

  // Determine lowest free slot
  let nextFreeSlot = 1;
  while (existingSlots.includes(nextFreeSlot) && nextFreeSlot < 250) {
    nextFreeSlot++;
  }

  const activeSlot = selectedSlot || nextFreeSlot;
  select.innerHTML = '';

  const maxSlot = Math.max(30, ...existingSlots, activeSlot);
  for (let i = 1; i <= Math.min(maxSlot, 250); i++) {
    const isUsed = existingSlots.includes(i);
    const opt = document.createElement('option');
    opt.value = i;
    if (isUsed) {
      const p = presets[i];
      opt.textContent = `Slot #${i} — "${p.n || 'Preset ' + i}"`;
    } else {
      opt.textContent = `Slot #${i} (Free Slot)`;
    }
    select.appendChild(opt);
  }

  select.value = activeSlot;
  updatePresetSlotHint(activeSlot);
}

function updatePresetSlotHint(slot) {
  const hint = document.getElementById('presetSlotStatusHint');
  if (!hint) return;
  const presets = APP_STATE.presetsList || {};
  if (presets[slot]) {
    hint.textContent = `⚠️ Slot #${slot} already has "${presets[slot].n || 'Preset ' + slot}". Saving will overwrite it.`;
    hint.style.color = '#f59e0b';
  } else {
    hint.textContent = `✅ Slot #${slot} is available.`;
    hint.style.color = '#38bdf8';
  }
}

function openPresetCreator(defaultSlot) {
  const panel = document.getElementById('presetCreatorPanel');
  if (!panel) return;
  panel.style.display = 'block';

  // Live Snapshot Preview update
  const dot1 = document.getElementById('previewColorDot1');
  const dot2 = document.getElementById('previewColorDot2');
  const dot3 = document.getElementById('previewColorDot3');
  if (dot1 && APP_STATE.colors[0]) dot1.style.background = `rgb(${APP_STATE.colors[0].join(',')})`;
  if (dot2 && APP_STATE.colors[1]) dot2.style.background = `rgb(${APP_STATE.colors[1].join(',')})`;
  if (dot3 && APP_STATE.colors[2]) dot3.style.background = `rgb(${APP_STATE.colors[2].join(',')})`;

  const fxNameEl = document.getElementById('previewEffectName');
  const effName = (APP_STATE.effectsList && APP_STATE.effectsList[APP_STATE.currentFx]) || 'Solid';
  if (fxNameEl) fxNameEl.textContent = effName;

  const palNameEl = document.getElementById('previewPaletteName');
  if (palNameEl) palNameEl.textContent = (APP_STATE.palettesList && APP_STATE.palettesList[APP_STATE.currentPal]) || 'Default';

  const briEl = document.getElementById('previewBrightness');
  if (briEl) briEl.textContent = `${Math.round(APP_STATE.brightness / 2.55)}% (${APP_STATE.brightness}/255)`;

  const speedIntEl = document.getElementById('previewSpeedInt');
  if (speedIntEl) speedIntEl.textContent = `${APP_STATE.speed} / ${APP_STATE.intensity}`;

  updatePresetSlotOptions(defaultSlot);

  // Set default suggested name
  const nameInput = document.getElementById('presetNameInput');
  if (nameInput) {
    nameInput.value = `🌅 ${effName} Mood`;
    nameInput.focus();
    nameInput.select();
  }

  // Clear emoji active highlights
  document.querySelectorAll('.emoji-chip').forEach(c => c.classList.remove('active'));
  const firstEmoji = document.querySelector('.emoji-chip[data-emoji="🌅"]');
  if (firstEmoji) firstEmoji.classList.add('active');

  panel.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
}

function closePresetCreator() {
  const panel = document.getElementById('presetCreatorPanel');
  if (panel) panel.style.display = 'none';
}

function openRenamePresetModal(slotId, currentName) {
  currentRenamingSlot = slotId;
  const modal = document.getElementById('renamePresetModal');
  const desc = document.getElementById('renameModalDesc');
  const input = document.getElementById('modalRenamePresetInput');

  if (desc) desc.textContent = `Update name and title for Preset #${slotId}`;
  if (input) {
    input.value = currentName;
    setTimeout(() => {
      input.focus();
      input.select();
    }, 100);
  }
  if (modal) modal.classList.remove('hide');
}

function closeRenamePresetModal() {
  const modal = document.getElementById('renamePresetModal');
  if (modal) modal.classList.add('hide');
  currentRenamingSlot = null;
}

// Render Presets List
function renderPresetsList(presets = {}) {
  const container = document.getElementById('devicePresetsList');
  if (!container) return;
  container.innerHTML = '';

  const badge = document.getElementById('devicePresetsCountBadge');
  const searchInput = document.getElementById('searchPresetsInput');
  const query = (searchInput?.value || '').trim().toLowerCase();

  const allKeys = Object.keys(presets)
    .filter(k => k !== '0' && presets[k] && typeof presets[k] === 'object')
    .sort((a, b) => parseInt(a, 10) - parseInt(b, 10));

  if (badge) {
    badge.textContent = `${allKeys.length} Preset${allKeys.length === 1 ? '' : 's'}`;
  }

  // Filter keys by search query
  const filteredKeys = allKeys.filter(k => {
    if (!query) return true;
    const p = presets[k];
    const name = (p.n || `Preset ${k}`).toLowerCase();
    return name.includes(query) || k.includes(query);
  });

  if (allKeys.length === 0) {
    container.innerHTML = `
      <div class="presets-empty-state">
        <div class="empty-icon">🎨</div>
        <h4>No Hardware Presets Stored Yet</h4>
        <p>Save your current lighting colors and effects directly to your ESP32's onboard LittleFS memory to recall them anytime.</p>
        <button class="primary-btn glow-btn btn-small" id="btnEmptyCreatePreset">
          <span class="btn-icon">💾</span>
          <span>Save Current State as Preset #1</span>
        </button>
      </div>
    `;
    document.getElementById('btnEmptyCreatePreset')?.addEventListener('click', () => {
      openPresetCreator(1);
    });
    return;
  }

  if (filteredKeys.length === 0) {
    container.innerHTML = `<div class="empty-hint">No presets matching "${query}"</div>`;
    return;
  }

  filteredKeys.forEach(k => {
    const p = presets[k];
    const rawName = p.n || `Preset ${k}`;
    const slotNum = parseInt(k, 10);

    // Extract emoji from name if present
    const emojiMatch = rawName.match(/^([\uD800-\uDBFF][\uDC00-\uDFFF]|[\u2600-\u27BF]|\uD83C[\uDF00-\uDFFF]|\uD83D[\uDC00-\uDE4F]|\uD83D[\uDE80-\uDEFF]|\uD83E[\uDD00-\uDDFF])/);
    const emoji = emojiMatch ? emojiMatch[1] : '⭐';
    const cleanTitle = emojiMatch ? rawName.replace(emojiMatch[1], '').trim() : rawName;

    // Segment info & colors
    const seg = (p.seg && p.seg[0]) ? p.seg[0] : null;
    const fxName = (seg && APP_STATE.effectsList && APP_STATE.effectsList[seg.fx]) ? APP_STATE.effectsList[seg.fx] : 'Solid';
    const briPct = p.bri !== undefined ? `${Math.round(p.bri / 2.55)}%` : '100%';

    // Build swatches
    let swatchesHtml = '';
    if (seg && Array.isArray(seg.col)) {
      seg.col.slice(0, 3).forEach(c => {
        if (Array.isArray(c) && c.length >= 3) {
          swatchesHtml += `<span class="preset-dot" style="background: rgb(${c[0]}, ${c[1]}, ${c[2]});"></span>`;
        }
      });
    }

    const card = document.createElement('div');
    card.className = 'hardware-preset-card';
    card.dataset.slot = slotNum;

    card.innerHTML = `
      <div class="preset-card-top">
        <span class="preset-slot-tag">#${slotNum}</span>
        <div class="preset-swatches">${swatchesHtml}</div>
      </div>
      <div class="preset-card-body" title="Click to activate Preset #${slotNum}">
        <span class="preset-icon">${emoji}</span>
        <div class="preset-info">
          <span class="preset-name" title="${rawName}">${cleanTitle || rawName}</span>
          <span class="preset-submeta">${fxName} • Bri: ${briPct}</span>
        </div>
      </div>
      <div class="preset-card-actions">
        <button class="preset-action-btn apply-btn" title="Activate Preset">▶ Apply</button>
        <button class="preset-action-btn overwrite-btn" title="Overwrite slot with current live lighting">🔄 Overwrite</button>
        <button class="preset-action-btn rename-btn" title="Rename Preset">✏️</button>
        <button class="preset-action-btn delete-btn" title="Delete from ESP32 memory">🗑️</button>
      </div>
    `;

    // Click on body or apply button -> apply
    const applyAction = () => {
      wled.applyPreset(slotNum);
    };
    card.querySelector('.preset-card-body').addEventListener('click', applyAction);
    card.querySelector('.apply-btn').addEventListener('click', applyAction);

    // Overwrite button
    card.querySelector('.overwrite-btn').addEventListener('click', async (e) => {
      e.stopPropagation();
      if (confirm(`Overwrite Preset #${slotNum} ("${rawName}") with your current live lighting state?`)) {
        await wled.savePreset(slotNum, rawName, { ib: true, sb: false });
      }
    });

    // Rename button
    card.querySelector('.rename-btn').addEventListener('click', (e) => {
      e.stopPropagation();
      openRenamePresetModal(slotNum, rawName);
    });

    // Delete button
    card.querySelector('.delete-btn').addEventListener('click', async (e) => {
      e.stopPropagation();
      if (confirm(`Are you sure you want to delete Preset #${slotNum} ("${rawName}") from ESP32 memory?`)) {
        await wled.deletePreset(slotNum);
      }
    });

    container.appendChild(card);
  });
}

// Atmospheric Quick Scenes Pinning
function initPinnedScenes() {
  const customScenes = getPinnedScenes();
  renderPinnedScenes(customScenes);
}

function getPinnedScenes() {
  try {
    return JSON.parse(localStorage.getItem('wled_pinned_scenes') || '[]');
  } catch (e) {
    return [];
  }
}

function savePinnedScenes(scenes) {
  localStorage.setItem('wled_pinned_scenes', JSON.stringify(scenes));
}

function renderPinnedScenes(scenes) {
  const grid = document.getElementById('quickScenesGrid');
  if (!grid) return;

  // Remove existing pinned custom scene cards
  grid.querySelectorAll('.scene-card-custom').forEach(el => el.remove());

  scenes.forEach((scene, index) => {
    const btn = document.createElement('button');
    btn.className = 'scene-card scene-card-custom';
    btn.dataset.fx = scene.fx;
    btn.dataset.pal = scene.pal;
    btn.dataset.bri = scene.bri;
    btn.dataset.col = scene.col;

    btn.innerHTML = `
      <span class="scene-badge-custom">CUSTOM</span>
      <span class="scene-unpin-btn" title="Unpin scene">✕</span>
      <span class="scene-icon">${scene.icon || '✨'}</span>
      <span class="scene-name">${scene.name}</span>
      <span class="scene-desc">${scene.desc || 'Custom ambient look'}</span>
    `;

    // Click scene
    btn.addEventListener('click', (e) => {
      if (e.target.closest('.scene-unpin-btn')) return;
      const col = hexToRgb(scene.col);
      APP_STATE.colors[0] = col;
      updateActiveColor(...col, false);
      wled.send({
        bri: scene.bri,
        seg: {
          fx: scene.fx,
          pal: scene.pal,
          col: [col, [0, 0, 0], [0, 0, 0]]
        }
      }, true);
      showToast(`Custom Scene: ${scene.name}`);
    });

    // Unpin button
    btn.querySelector('.scene-unpin-btn').addEventListener('click', (e) => {
      e.stopPropagation();
      const updated = getPinnedScenes().filter((_, i) => i !== index);
      savePinnedScenes(updated);
      renderPinnedScenes(updated);
      showToast(`Unpinned scene: ${scene.name}`);
    });

    grid.appendChild(btn);
  });
}

function pinCurrentLookToScenes() {
  const fxName = (APP_STATE.effectsList && APP_STATE.effectsList[APP_STATE.currentFx]) || 'Custom';
  const name = prompt('Enter a name for this Quick Scene:', `✨ ${fxName} Ambient`);
  if (!name || !name.trim()) return;

  const hexCol = rgbToHex(...APP_STATE.colors[0]);
  const emojiMatch = name.match(/^([\uD800-\uDBFF][\uDC00-\uDFFF]|[\u2600-\u27BF]|\uD83C[\uDF00-\uDFFF]|\uD83D[\uDC00-\uDE4F]|\uD83D[\uDE80-\uDEFF]|\uD83E[\uDD00-\uDDFF])/);
  const icon = emojiMatch ? emojiMatch[1] : '✨';

  const newScene = {
    name: name.trim(),
    icon: icon,
    desc: `${fxName} • ${Math.round(APP_STATE.brightness / 2.55)}% Bri`,
    col: hexCol,
    fx: APP_STATE.currentFx,
    pal: APP_STATE.currentPal,
    bri: APP_STATE.brightness
  };

  const scenes = getPinnedScenes();
  scenes.push(newScene);
  savePinnedScenes(scenes);
  renderPinnedScenes(scenes);
  showToast(`Pinned "${name}" to Quick Scenes!`);
}

// Math & Color Utilities
function hsvToRgb(h, s, v) {
  let r, g, b;
  const i = Math.floor((h / 60) % 6);
  const f = (h / 60) - i;
  const p = v * (1 - s);
  const q = v * (1 - f * s);
  const t = v * (1 - (1 - f) * s);

  switch (i) {
    case 0: r = v; g = t; b = p; break;
    case 1: r = q; g = v; b = p; break;
    case 2: r = p; g = v; b = t; break;
    case 3: r = p; g = q; b = v; break;
    case 4: r = t; g = p; b = v; break;
    case 5: r = v; g = p; b = q; break;
  }
  return [Math.round(r * 255), Math.round(g * 255), Math.round(b * 255)];
}

function rgbToHsv(r, g, b) {
  r /= 255; g /= 255; b /= 255;
  const max = Math.max(r, g, b), min = Math.min(r, g, b);
  let h, s, v = max;
  const d = max - min;
  s = max === 0 ? 0 : d / max;

  if (max === min) {
    h = 0;
  } else {
    switch (max) {
      case r: h = (g - b) / d + (g < b ? 6 : 0); break;
      case g: h = (b - r) / d + 2; break;
      case b: h = (r - g) / d + 4; break;
    }
    h *= 60;
  }
  return [h, s, v];
}

function rgbToHex(r, g, b) {
  return '#' + [r, g, b].map(x => x.toString(16).padStart(2, '0')).join('').toUpperCase();
}

function hexToRgb(hex) {
  hex = hex.replace('#', '');
  if (hex.length === 3) {
    hex = hex.split('').map(c => c + c).join('');
  }
  const num = parseInt(hex, 16);
  return [(num >> 16) & 255, (num >> 8) & 255, num & 255];
}

function lerp(start, end, amt) {
  return start + (end - start) * amt;
}

function boostSaturation(r, g, b, factor) {
  const [h, s, v] = rgbToHsv(r, g, b);
  const newS = Math.min(1.0, s * factor);
  const newV = (newS > 0.15 && v < 0.90) ? Math.min(1.0, v * (1.0 + (factor - 1.0) * 0.35)) : v;
  return hsvToRgb(h, newS, newV);
}

// ====================================================================
// Wire Event Listeners & Initialize
// ====================================================================
function initEventListeners() {
  // Navigation Tabs
  document.querySelectorAll('.nav-tab-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      document.querySelectorAll('.nav-tab-btn').forEach(b => b.classList.remove('active'));
      document.querySelectorAll('.tab-panel').forEach(p => p.classList.remove('active'));

      btn.classList.add('active');
      const targetPanel = document.getElementById(btn.dataset.tab);
      if (targetPanel) targetPanel.classList.add('active');
      btn.scrollIntoView({ behavior: 'smooth', block: 'nearest', inline: 'center' });
    });
  });

  // Docs & Manual Header Shortcut & Live Search
  document.getElementById('btnHeaderDocs')?.addEventListener('click', () => {
    document.querySelector('.nav-tab-btn[data-tab="tabDocs"]')?.click();
  });

  initLedTargetSelector();

  const docsSearch = document.getElementById('docsSearchInput');
  docsSearch?.addEventListener('input', (e) => {
    const q = e.target.value.toLowerCase().trim();
    document.querySelectorAll('.docs-section-card').forEach(card => {
      const text = card.textContent.toLowerCase();
      card.style.display = (!q || text.includes(q)) ? 'block' : 'none';
    });
  });

  document.querySelectorAll('.docs-chip-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      document.querySelectorAll('.docs-chip-btn').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');
      const cat = btn.dataset.cat;
      document.querySelectorAll('.docs-section-card').forEach(card => {
        card.style.display = (cat === 'all' || card.dataset.cat === cat) ? 'block' : 'none';
      });
    });
  });

  // Master Power
  document.getElementById('masterPowerBtn')?.addEventListener('click', () => {
    APP_STATE.power = !APP_STATE.power;
    updatePowerUI(APP_STATE.power);
    if (APP_STATE.activeLedTarget === 'internal') {
      const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
      fetch(`http://${targetIp}/set?rgb_mode=${APP_STATE.power ? 4 : 7}`).catch(() => {});
      showToast(APP_STATE.power ? 'Onboard RGB Powered ON' : 'Onboard RGB Powered OFF');
    } else {
      wled.send({ on: APP_STATE.power }, true);
    }
  });

  // Universal Brightness Synchronization (Master, Header, Movie, Music)
  ['sliderMasterBri', 'headerMasterBri', 'sliderMovieBri', 'sliderMusicBri'].forEach(id => {
    const el = document.getElementById(id);
    if (el) {
      el.addEventListener('input', (e) => {
        setGlobalBrightness(e.target.value, id);
      });
    }
  });

  // Quick Atmosphere Scenes (Lighting Studio Bar)
  document.getElementById('btnAtmosNight')?.addEventListener('click', () => {
    setGlobalBrightness(26);
    const col = [255, 120, 20];
    APP_STATE.colors[0] = col;
    updateActiveColor(...col, false);
    wled.send({ bri: 26, seg: { fx: 0, col: [col, [0,0,0], [0,0,0]] } }, true);
    showToast('Atmosphere: Night Dim 10%');
  });

  document.getElementById('btnAtmosWarm')?.addEventListener('click', () => {
    setGlobalBrightness(102);
    const col = [255, 147, 41];
    APP_STATE.colors[0] = col;
    updateActiveColor(...col, false);
    wled.send({ bri: 102, seg: { fx: 100, sx: 40, ix: 120, col: [col, [255, 90, 0], [0,0,0]] } }, true);
    showToast('Atmosphere: Warm Candle Relax');
  });

  document.getElementById('btnAtmosStudio')?.addEventListener('click', () => {
    setGlobalBrightness(255);
    const col = [255, 255, 255];
    APP_STATE.colors[0] = col;
    updateActiveColor(...col, false);
    wled.send({ bri: 255, seg: { fx: 0, col: [col, [0,0,0], [0,0,0]] } }, true);
    showToast('Atmosphere: Pure Daylight 100%');
  });

  document.getElementById('btnAtmosParty')?.addEventListener('click', () => {
    setGlobalBrightness(255);
    const col = [255, 0, 128];
    APP_STATE.colors[0] = col;
    updateActiveColor(...col, false);
    wled.send({ bri: 255, seg: { fx: 78, sx: 220, ix: 240, col: [col, [0, 242, 254], [0,0,0]] } }, true);
    showToast('Atmosphere: Party Blitz Strobe');
  });

  // Sleep Timer Countdown Modal & Logic
  let sleepTimerInterval = null;
  let sleepTimeRemainingSec = 0;
  const modalSleep = document.getElementById('sleepTimerModal');

  document.getElementById('btnSleepTimer')?.addEventListener('click', () => {
    modalSleep?.classList.remove('hide');
  });

  document.getElementById('btnCloseSleepModal')?.addEventListener('click', () => {
    modalSleep?.classList.add('hide');
  });

  document.querySelectorAll('.timer-chip-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      const mins = parseInt(btn.dataset.min, 10);
      startSleepTimer(mins);
    });
  });

  function startSleepTimer(minutes) {
    clearInterval(sleepTimerInterval);
    sleepTimeRemainingSec = minutes * 60;
    const startBri = APP_STATE.brightness;
    const startTime = Date.now();
    const durationMs = minutes * 60 * 1000;

    const activeBox = document.getElementById('activeTimerBox');
    const display = document.getElementById('timerCountdownDisplay');
    const btnText = document.getElementById('sleepTimerText');
    if (activeBox) activeBox.classList.remove('hide');

    showToast(`Sleep Timer set for ${minutes} minutes`);

    sleepTimerInterval = setInterval(() => {
      sleepTimeRemainingSec--;
      const elapsed = Date.now() - startTime;
      const progress = Math.min(1, elapsed / durationMs);
      const newBri = Math.max(0, Math.round(startBri * (1 - progress)));

      setGlobalBrightness(newBri);

      const m = Math.floor(sleepTimeRemainingSec / 60);
      const s = sleepTimeRemainingSec % 60;
      const str = `${m.toString().padStart(2, '0')}:${s.toString().padStart(2, '0')}`;
      if (display) display.textContent = str;
      if (btnText) btnText.textContent = str;

      if (sleepTimeRemainingSec <= 0) {
        clearInterval(sleepTimerInterval);
        sleepTimerInterval = null;
        wled.send({ on: false }, true);
        if (activeBox) activeBox.classList.add('hide');
        if (btnText) btnText.textContent = 'Sleep Timer';
        showToast('Sleep Timer: Lights turned off. Goodnight!');
      }
    }, 1000);
  }

  document.getElementById('btnCancelSleepTimer')?.addEventListener('click', () => {
    clearInterval(sleepTimerInterval);
    sleepTimerInterval = null;
    document.getElementById('activeTimerBox')?.classList.add('hide');
    const btnText = document.getElementById('sleepTimerText');
    if (btnText) btnText.textContent = 'Sleep Timer';
    showToast('Sleep Timer canceled');
  });

  // Color Slots
  document.querySelectorAll('.color-slot-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      document.querySelectorAll('.color-slot-btn').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');
      APP_STATE.activeSlot = parseInt(btn.dataset.slot, 10);
      const [r, g, b] = APP_STATE.colors[APP_STATE.activeSlot] || [255, 0, 85];
      colorWheel.setColorRGB(r, g, b);
      updateActiveColor(r, g, b, false);
    });
  });

  // RGB Sliders
  ['sliderR', 'sliderG', 'sliderB'].forEach(id => {
    document.getElementById(id)?.addEventListener('input', () => {
      const r = parseInt(document.getElementById('sliderR').value, 10);
      const g = parseInt(document.getElementById('sliderG').value, 10);
      const b = parseInt(document.getElementById('sliderB').value, 10);
      colorWheel.setColorRGB(r, g, b);
      updateActiveColor(r, g, b, true);
    });
  });

  // Hex Input & Apply
  document.getElementById('applyHexBtn')?.addEventListener('click', () => {
    const hex = document.getElementById('hexInput').value;
    if (/^#[0-9A-Fa-f]{6}$/.test(hex)) {
      const [r, g, b] = hexToRgb(hex);
      colorWheel.setColorRGB(r, g, b);
      updateActiveColor(r, g, b, true);
    } else {
      showToast('Invalid Hex Code');
    }
  });

  // Quick Swatches
  document.querySelectorAll('.swatch-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      const [r, g, b] = hexToRgb(btn.dataset.hex);
      colorWheel.setColorRGB(r, g, b);
      updateActiveColor(r, g, b, true);
    });
  });

  // Effect Speed & Intensity
  document.getElementById('sliderSpeed')?.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    APP_STATE.speed = val;
    document.getElementById('speedValText').textContent = val;
    wled.send({ seg: { sx: val } });
  });

  document.getElementById('sliderIntensity')?.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    APP_STATE.intensity = val;
    document.getElementById('intensityValText').textContent = val;
    wled.send({ seg: { ix: val } });
  });

  // Search
  document.getElementById('searchEffectsInput')?.addEventListener('input', (e) => {
    const q = e.target.value.toLowerCase();
    document.querySelectorAll('.fx-item-btn').forEach(btn => {
      btn.style.display = btn.textContent.toLowerCase().includes(q) ? 'block' : 'none';
    });
  });

  document.getElementById('searchPalettesInput')?.addEventListener('input', (e) => {
    const q = e.target.value.toLowerCase();
    document.querySelectorAll('.pal-item-btn').forEach(btn => {
      btn.style.display = btn.textContent.toLowerCase().includes(q) ? 'block' : 'none';
    });
  });

  // Movie Sync (Ambilight)
  document.getElementById('btnStartMovieSync')?.addEventListener('click', () => movieSync.start());
  document.getElementById('btnStopMovieSync')?.addEventListener('click', () => movieSync.stop());

  // Monitor Zone Layout mode selector buttons (delegation)
  const ambilightModeSelect = document.getElementById('ambilightModeSelect');
  if (ambilightModeSelect) {
    ambilightModeSelect.addEventListener('click', (e) => {
      const btn = e.target.closest('.zone-mode-btn');
      if (btn && btn.dataset.mode) {
        e.preventDefault();
        movieSync.setMode(btn.dataset.mode);
      }
    });
  }



  document.getElementById('sliderMovieSmoothing')?.addEventListener('input', (e) => {
    const val = parseFloat(e.target.value);
    movieSync.smoothing = val;
    let label = 'Smooth';
    if (val <= 0.15) label = 'Ultra Soft';
    else if (val <= 0.3) label = 'Cinematic';
    else if (val <= 0.55) label = 'Responsive';
    else if (val <= 0.8) label = 'Fast';
    else label = 'Instant (Gaming)';
    const textEl = document.getElementById('smoothingValText');
    if (textEl) textEl.textContent = `${label} (${val.toFixed(2)})`;
  });

  document.getElementById('checkAntiFlicker')?.addEventListener('change', (e) => {
    movieSync.antiFlickerEnabled = e.target.checked;
    try { localStorage.setItem('ambilight_anti_flicker', e.target.checked ? 'true' : 'false'); } catch (err) {}
    showToast(e.target.checked ? '🛡️ Anti-Flicker Enabled (Noise Gate Active)' : '⚠️ Anti-Flicker Disabled');
  });

  document.getElementById('sliderDeadband')?.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    movieSync.deadbandThreshold = val;
    try { localStorage.setItem('ambilight_deadband', val.toString()); } catch (err) {}
    movieSync.updateDeadbandText(val);
  });

  document.getElementById('checkSceneCutSnap')?.addEventListener('change', (e) => {
    movieSync.sceneCutSnapEnabled = e.target.checked;
    try { localStorage.setItem('ambilight_scene_cut_snap', e.target.checked ? 'true' : 'false'); } catch (err) {}
    showToast(e.target.checked ? '⚡ Instant Scene-Cut Snap Enabled' : 'Scene-Cut Snap Disabled');
  });

  document.getElementById('sliderMovieSaturation')?.addEventListener('input', (e) => {
    const val = parseFloat(e.target.value);
    movieSync.saturation = val;
    let label = '';
    if (val <= 1.0) label = 'Natural';
    else if (val <= 1.3) label = 'Enhanced';
    else if (val <= 1.8) label = 'Vivid';
    else label = 'Hyper-Saturated';
    const textEl = document.getElementById('saturationValText');
    if (textEl) textEl.textContent = `${val.toFixed(1)}x (${label})`;
  });

  document.getElementById('sliderBlackFloor')?.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    movieSync.blackFloor = val;
    const textEl = document.getElementById('blackFloorValText');
    if (textEl) textEl.textContent = val === 0 ? '0 (True Black)' : `${val} (Ambient Floor)`;
  });

  document.getElementById('checkLetterboxFilter')?.addEventListener('change', (e) => {
    movieSync.letterboxFilter = e.target.checked;
    if (!e.target.checked) {
      document.getElementById('cropGuideTop')?.classList.add('hide');
      document.getElementById('cropGuideBottom')?.classList.add('hide');
    }
  });

  document.getElementById('sliderLetterboxSens')?.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    movieSync.letterboxSensitivity = val;
    try { localStorage.setItem('ambilight_letterbox_sens', val.toString()); } catch (err) {}
    const textEl = document.getElementById('letterboxSensValText');
    if (textEl) textEl.textContent = `Adaptive (${val})`;
  });

  document.getElementById('checkDangerStrobe')?.addEventListener('change', (e) => {
    movieSync.dangerStrobeEnabled = e.target.checked;
    try { localStorage.setItem('ambilight_danger_strobe', e.target.checked ? 'true' : 'false'); } catch (err) {}
  });

  document.getElementById('sliderDangerSens')?.addEventListener('input', (e) => {
    const val = parseFloat(e.target.value);
    movieSync.dangerSensitivity = val;
    try { localStorage.setItem('ambilight_danger_sens', val.toString()); } catch (err) {}
    let label = 'Medium';
    if (val <= 1.4) label = 'Sensitive';
    else if (val >= 2.0) label = 'Strict';
    const textEl = document.getElementById('dangerSensValText');
    if (textEl) textEl.textContent = `${label} (${val.toFixed(1)}x)`;
  });

  document.getElementById('sliderDangerHz')?.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    movieSync.dangerHz = val;
    try { localStorage.setItem('ambilight_danger_hz', val.toString()); } catch (err) {}
    const textEl = document.getElementById('dangerHzValText');
    if (textEl) textEl.textContent = `${val} Hz (Pulse Rate)`;
  });

  document.getElementById('checkFastEdgeBoost')?.addEventListener('change', (e) => {
    movieSync.fastEdgeBoost = e.target.checked;
    try { localStorage.setItem('ambilight_fast_edge', e.target.checked ? 'true' : 'false'); } catch (err) {}
    showToast(`Fast Edge FPS Boost: ${e.target.checked ? 'Enabled' : 'Disabled'}`);
  });

  // Music Reactive Sync
  document.querySelectorAll('.btn-source').forEach(btn => {
    btn.addEventListener('click', () => {
      musicSync.setSource(btn.dataset.source);
    });
  });

  document.getElementById('btnStartMusicSync')?.addEventListener('click', () => musicSync.start());
  document.getElementById('btnStopMusicSync')?.addEventListener('click', () => musicSync.stop());

  // Spectrum Palettes Selector
  document.querySelectorAll('#spectrumPalettesGrid .spec-pal-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      document.querySelectorAll('#spectrumPalettesGrid .spec-pal-btn').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');
      musicSync.paletteName = btn.dataset.pal;
      showToast(`Spectrum Palette: ${btn.querySelector('.pal-name')?.textContent || btn.dataset.pal}`);
    });
  });

  // Custom 3-Stop Spectrum Palette Builder
  const updateCustomPalPreview = () => {
    const c0 = document.getElementById('customColor0')?.value || '#ff0055';
    const c1 = document.getElementById('customColor1')?.value || '#00f2fe';
    const c2 = document.getElementById('customColor2')?.value || '#a855f7';
    const bar = document.getElementById('customPalPreviewBar');
    if (bar) bar.style.background = `linear-gradient(to right, ${c0}, ${c1}, ${c2})`;
    const swatch = document.getElementById('customPalPreviewSwatch');
    if (swatch) swatch.style.background = `linear-gradient(135deg, ${c0}, ${c1}, ${c2})`;
    SPECTRUM_PALETTES.custom = [hexToRgb(c0), hexToRgb(c1), hexToRgb(c2)];
  };

  ['customColor0', 'customColor1', 'customColor2'].forEach(id => {
    document.getElementById(id)?.addEventListener('input', updateCustomPalPreview);
  });

  document.getElementById('btnRandomCustomPal')?.addEventListener('click', () => {
    const randHex = () => '#' + Math.floor(Math.random() * 16777215).toString(16).padStart(6, '0');
    const c0 = document.getElementById('customColor0');
    const c1 = document.getElementById('customColor1');
    const c2 = document.getElementById('customColor2');
    if (c0) c0.value = randHex();
    if (c1) c1.value = randHex();
    if (c2) c2.value = randHex();
    updateCustomPalPreview();
    showToast('Generated random 3-stop spectrum theme!');
  });

  const activateCustomPal = () => {
    updateCustomPalPreview();
    document.querySelectorAll('#spectrumPalettesGrid .spec-pal-btn').forEach(b => b.classList.remove('active'));
    document.getElementById('btnCustomPalSelect')?.classList.add('active');
    musicSync.paletteName = 'custom';
    showToast('Custom Spectrum Theme Activated!');
  };

  document.getElementById('btnApplyCustomPal')?.addEventListener('click', activateCustomPal);
  document.getElementById('btnCustomPalSelect')?.addEventListener('click', activateCustomPal);

  // Spectrum Mode Selector
  document.querySelectorAll('#musicModeGrid .mode-card').forEach(card => {
    card.addEventListener('click', () => {
      document.querySelectorAll('#musicModeGrid .mode-card').forEach(c => c.classList.remove('active'));
      card.classList.add('active');
      musicSync.mode = card.dataset.mode;
    });
  });

  document.getElementById('sliderMicGain')?.addEventListener('input', (e) => {
    musicSync.gain = parseFloat(e.target.value);
    document.getElementById('micGainValText').textContent = `${e.target.value}x`;
  });

  document.getElementById('sliderNoiseGate')?.addEventListener('input', (e) => {
    musicSync.noiseGate = parseInt(e.target.value, 10);
    document.getElementById('noiseGateValText').textContent = e.target.value;
  });

  document.getElementById('sliderBeatThreshold')?.addEventListener('input', (e) => {
    musicSync.beatThreshold = parseFloat(e.target.value);
    document.getElementById('beatThresholdValText').textContent = `${e.target.value}x`;
  });

  document.getElementById('sliderDecaySpeed')?.addEventListener('input', (e) => {
    musicSync.decaySpeed = parseFloat(e.target.value);
    document.getElementById('decaySpeedValText').textContent = e.target.value;
  });

  // Presets & Scenes
  document.querySelectorAll('.scene-card').forEach(card => {
    card.addEventListener('click', () => {
      const fx = parseInt(card.dataset.fx, 10);
      const pal = parseInt(card.dataset.pal, 10);
      const bri = parseInt(card.dataset.bri, 10);
      const col = hexToRgb(card.dataset.col);

      APP_STATE.colors[0] = col;
      updateActiveColor(...col, false);

      wled.send({
        bri: bri,
        seg: {
          fx: fx,
          pal: pal,
          col: [col, [0,0,0], [0,0,0]]
        }
      }, true);

      showToast(`Scene: ${card.querySelector('.scene-name')?.textContent || 'Preset'}`);
    });
  });

  // Multi-Device Hub & UDP Sync
  let isUdpSyncActive = false;
  const syncBtn = document.getElementById('headerSyncBtn');
  const syncText = document.getElementById('headerSyncText');
  const checkSend = document.getElementById('checkSyncSend');
  const checkRecv = document.getElementById('checkSyncRecv');

  syncBtn?.addEventListener('click', () => {
    isUdpSyncActive = !isUdpSyncActive;
    wled.setUdpSync(isUdpSyncActive, isUdpSyncActive);
    updateSyncUI(isUdpSyncActive, isUdpSyncActive);
  });

  checkSend?.addEventListener('change', (e) => {
    wled.setUdpSync(e.target.checked, checkRecv ? checkRecv.checked : true);
  });
  checkRecv?.addEventListener('change', (e) => {
    wled.setUdpSync(checkSend ? checkSend.checked : true, e.target.checked);
  });

  document.getElementById('btnTestSyncPulse')?.addEventListener('click', () => {
    wled.testSyncPulse();
  });

  document.getElementById('btnScanNetworkNodes')?.addEventListener('click', () => {
    showToast('Scanning network for WLED devices...');
    wled.fetchNodes();
  });

  document.getElementById('btnSwitchTargetIp')?.addEventListener('click', () => {
    const targetInput = document.getElementById('inputSwitchTargetIp') || document.getElementById('switchTargetIpInput');
    const targetIp = targetInput?.value.trim();
    if (targetIp) {
      wled.setIp(targetIp);
      const ipInput = document.getElementById('wledIpInput');
      if (ipInput) ipInput.value = targetIp;
      showToast(`Switched active controller to ${targetIp}`);
    }
  });

  document.getElementById('btnSaveWifiCredentials')?.addEventListener('click', () => {
    const ssid = document.getElementById('wifiSsidInput')?.value.trim() || 'pk';
    const pwd = document.getElementById('wifiPasswordInput')?.value.trim() || '00000000';
    wled.saveWifi(ssid, pwd);
  });

  document.getElementById('btnToggleWifiPwd')?.addEventListener('click', () => {
    const pwdInput = document.getElementById('wifiPasswordInput');
    if (pwdInput) {
      pwdInput.type = pwdInput.type === 'password' ? 'text' : 'password';
    }
  });

  // Add Custom Device Modal
  const modalAddDev = document.getElementById('addDeviceModal');
  const btnAddDev = document.getElementById('btnAddCustomDeviceModalBtn') || document.getElementById('btnAddCustomDevice');
  btnAddDev?.addEventListener('click', () => {
    modalAddDev?.classList.remove('hide');
  });
  document.getElementById('btnCloseAddDevModal')?.addEventListener('click', () => {
    modalAddDev?.classList.add('hide');
  });
  document.getElementById('btnConfirmAddDevice')?.addEventListener('click', () => {
    const devIp = document.getElementById('modalDevIpInput')?.value.trim();
    if (devIp) {
      modalAddDev?.classList.add('hide');
      wled.setIp(devIp);
      showToast(`Connected to custom device: ${devIp}`);
    }
  });

  // Settings
  document.getElementById('saveIpBtn')?.addEventListener('click', () => {
    const newIp = document.getElementById('wledIpInput').value.trim();
    if (newIp) {
      wled.setIp(newIp);
      document.getElementById('linkNativeWled').href = `http://${newIp}/`;
      document.getElementById('linkConfigWled').href = `http://${newIp}/settings`;
      document.getElementById('linkUiConfigWled').href = `http://${newIp}/settings/ui`;
      showToast(`Connecting to ${newIp}...`);
    }
  });

  document.getElementById('ledCountInput')?.addEventListener('change', (e) => {
    const count = parseInt(e.target.value, 10);
    if (count > 0) {
      APP_STATE.ledCount = count;
      localStorage.setItem('wled_led_count', count);
      document.getElementById('ledCountBadge').textContent = count;
      virtualStrip.resize(count);
      movieSync.renderDivisionControls();
      showToast(`LED Count: ${count}`);
    }
  });

  document.getElementById('btnRefreshDeviceStats')?.addEventListener('click', () => {
    wled.fetchInitialData();
    showToast('Refreshing telemetry...');
  });

  document.getElementById('refreshPresetsBtn')?.addEventListener('click', () => {
    wled.fetchInitialData();
    showToast('Refreshing presets from ESP32...');
  });

  // ==================================================================
  // Preset Customization Studio & Events
  // ==================================================================
  document.getElementById('btnOpenSavePresetModal')?.addEventListener('click', () => {
    openPresetCreator();
  });

  document.getElementById('btnClosePresetCreator')?.addEventListener('click', () => {
    closePresetCreator();
  });

  document.getElementById('btnCancelPresetCreator')?.addEventListener('click', () => {
    closePresetCreator();
  });

  document.getElementById('presetSlotSelect')?.addEventListener('change', (e) => {
    updatePresetSlotHint(parseInt(e.target.value, 10));
  });

  // Suggestion chips
  document.querySelectorAll('.sugg-chip').forEach(chip => {
    chip.addEventListener('click', () => {
      const nameInput = document.getElementById('presetNameInput');
      if (nameInput) {
        nameInput.value = chip.textContent.trim();
        nameInput.focus();
      }
    });
  });

  // Emoji picker chips
  document.querySelectorAll('.emoji-chip').forEach(chip => {
    chip.addEventListener('click', () => {
      document.querySelectorAll('.emoji-chip').forEach(c => c.classList.remove('active'));
      chip.classList.add('active');
      const emoji = chip.dataset.emoji;
      const nameInput = document.getElementById('presetNameInput');
      if (nameInput) {
        let val = nameInput.value.trim();
        const emojiRegex = /^([\uD800-\uDBFF][\uDC00-\uDFFF]|[\u2600-\u27BF]|\uD83C[\uDF00-\uDFFF]|\uD83D[\uDC00-\uDE4F]|\uD83D[\uDE80-\uDEFF]|\uD83E[\uDD00-\uDDFF])\s*/;
        if (emojiRegex.test(val)) {
          val = val.replace(emojiRegex, `${emoji} `);
        } else {
          val = `${emoji} ${val}`;
        }
        nameInput.value = val;
        nameInput.focus();
      }
    });
  });

  // Confirm Save Preset
  document.getElementById('btnSavePresetConfirm')?.addEventListener('click', async () => {
    const slot = parseInt(document.getElementById('presetSlotSelect').value, 10) || 1;
    const name = document.getElementById('presetNameInput').value.trim() || `Preset ${slot}`;
    const ib = document.getElementById('presetOptIncludeBri')?.checked ?? true;
    const sb = document.getElementById('presetOptSaveBounds')?.checked ?? false;

    const ok = await wled.savePreset(slot, name, { ib, sb });
    if (ok) {
      closePresetCreator();
    }
  });

  // Search Presets Filter
  document.getElementById('searchPresetsInput')?.addEventListener('input', () => {
    renderPresetsList(APP_STATE.presetsList);
  });

  // Pin Current Look to Atmospheric Quick Scenes
  document.getElementById('btnPinCurrentScene')?.addEventListener('click', () => {
    pinCurrentLookToScenes();
  });

  // Rename Preset Modal
  document.getElementById('btnCloseRenamePresetModal')?.addEventListener('click', closeRenamePresetModal);
  document.getElementById('btnCancelRenamePreset')?.addEventListener('click', closeRenamePresetModal);
  document.getElementById('btnConfirmRenamePreset')?.addEventListener('click', async () => {
    if (!currentRenamingSlot) return;
    const newName = document.getElementById('modalRenamePresetInput').value.trim();
    if (newName) {
      await wled.savePreset(currentRenamingSlot, newName, { ib: true, sb: false });
      closeRenamePresetModal();
    }
  });

  // Dynamic Island & Drawer Systems
  initDrawerSystem();
  initDynamicIsland();
}

// ====================================================================
// Glassmorphism 2.0 Dual Slide-Over Drawer System
// ====================================================================
function initDrawerSystem() {
  const drawerStudio = document.getElementById('drawerStudio');
  const drawerHardware = document.getElementById('drawerHardware');
  const backdrop = document.getElementById('drawerBackdrop');

  function openDrawer(drawer) {
    if (!drawer) return;
    if (drawer === drawerStudio) {
      drawerHardware?.classList.remove('open');
    } else {
      drawerStudio?.classList.remove('open');
    }
    drawer.classList.add('open');
    backdrop?.classList.add('open');
  }

  function closeAllDrawers() {
    drawerStudio?.classList.remove('open');
    drawerHardware?.classList.remove('open');
    backdrop?.classList.remove('open');
  }

  document.getElementById('fabOpenStudioBtn')?.addEventListener('click', () => {
    if (drawerStudio?.classList.contains('open')) {
      closeAllDrawers();
    } else {
      openDrawer(drawerStudio);
    }
  });

  document.getElementById('fabOpenHardwareBtn')?.addEventListener('click', () => {
    if (drawerHardware?.classList.contains('open')) {
      closeAllDrawers();
    } else {
      openDrawer(drawerHardware);
    }
  });

  document.getElementById('btnCloseStudioDrawer')?.addEventListener('click', closeAllDrawers);
  document.getElementById('btnCloseHardwareDrawer')?.addEventListener('click', closeAllDrawers);
  backdrop?.addEventListener('click', closeAllDrawers);

  // Keyboard shortcut: Escape closes drawers and collapses dynamic island
  document.addEventListener('keydown', (e) => {
    if (e.key === 'Escape') {
      closeAllDrawers();
      document.getElementById('dynamicIsland')?.classList.remove('expanded');
    }
  });

  // Drawer Sub-Pill Quick Switcher
  document.querySelectorAll('.drawer-subpill').forEach(btn => {
    btn.addEventListener('click', () => {
      const targetTabId = btn.dataset.targettab;
      if (!targetTabId) return;

      btn.closest('.drawer-pill-nav')?.querySelectorAll('.drawer-subpill').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');

      const mainTabBtn = document.querySelector(`.nav-tab-btn[data-tab="${targetTabId}"]`);
      if (mainTabBtn) {
        mainTabBtn.click();
      } else {
        document.querySelectorAll('.tab-panel').forEach(p => p.classList.remove('active'));
        document.getElementById(targetTabId)?.classList.add('active');
      }
    });
  });

  // Quick jump to GPIO Pin table
  document.getElementById('drawerJumpPinsBtn')?.addEventListener('click', () => {
    const settingsTabBtn = document.querySelector(`.nav-tab-btn[data-tab="tabSettings"]`);
    if (settingsTabBtn) settingsTabBtn.click();
    closeAllDrawers();
    setTimeout(() => {
      const pinMap = document.getElementById('customPinMapContainer') || document.querySelector('.modern-pin-container');
      if (pinMap) pinMap.scrollIntoView({ behavior: 'smooth', block: 'center' });
    }, 150);
  });

  // Quick Effect Selector
  document.querySelectorAll('.quick-fx-btn').forEach(btn => {
    btn.addEventListener('click', () => {
      const fx = parseInt(btn.dataset.fx, 10);
      if (isNaN(fx)) return;
      document.querySelectorAll('.quick-fx-btn').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');
      wled.send({ on: true, seg: { fx } }, true);
      showToast(`Quick Effect: ${btn.textContent.trim()}`);
    });
  });

  // White Balance shortcuts
  document.getElementById('drawerWbAntiGreen')?.addEventListener('click', () => {
    const col = [255, 185, 230];
    APP_STATE.colors[0] = col;
    updateActiveColor(...col, false);
    wled.send({ seg: { col: [col, [0,0,0], [0,0,0]], fx: 0 } }, true);
    showToast('Applied Anti-Green Tint Filter');
  });

  document.getElementById('drawerWbWarm')?.addEventListener('click', () => {
    const col = [255, 147, 41];
    APP_STATE.colors[0] = col;
    updateActiveColor(...col, false);
    wled.send({ seg: { col: [col, [0,0,0], [0,0,0]], fx: 0 } }, true);
    showToast('Applied Warm 3000K Sunlight Calibration');
  });

  document.getElementById('drawerWbCool')?.addEventListener('click', () => {
    const col = [200, 225, 255];
    APP_STATE.colors[0] = col;
    updateActiveColor(...col, false);
    wled.send({ seg: { col: [col, [0,0,0], [0,0,0]], fx: 0 } }, true);
    showToast('Applied Cool 6500K Polar Calibration');
  });

  // FAB Core Controls
  document.getElementById('fabPowerBtn')?.addEventListener('click', () => {
    APP_STATE.power = !APP_STATE.power;
    updatePowerUI(APP_STATE.power);
    wled.send({ on: APP_STATE.power }, true);
  });

  document.getElementById('fabPlayPauseBtn')?.addEventListener('click', () => {
    if (window._oledStudio) {
      window._oledStudio.togglePlayback();
    }
  });
}

// ====================================================================
// Compact Floating Dynamic Island & Smooth Expansion Media Suite
// ====================================================================
function initDynamicIsland() {
  const island = document.getElementById('dynamicIsland');
  const islandPill = document.getElementById('islandPill');
  const collapseBtn = document.getElementById('islandCollapseBtn');
  const playPausePillBtn = document.getElementById('islandPlayPauseBtn');
  const suitePlayPauseBtn = document.getElementById('suitePlayPauseBtn');
  const suitePrevBtn = document.getElementById('suitePrevBtn');
  const suiteNextBtn = document.getElementById('suiteNextBtn');
  const scrubber = document.getElementById('suiteTrackScrubber');
  const waveCanvas = document.getElementById('islandWaveCanvas');

  // Toggle expand / collapse
  islandPill?.addEventListener('click', (e) => {
    if (e.target.closest('#islandPlayPauseBtn')) return;
    island?.classList.toggle('expanded');
  });

  collapseBtn?.addEventListener('click', (e) => {
    e.stopPropagation();
    island?.classList.remove('expanded');
  });

  // Media Transport
  playPausePillBtn?.addEventListener('click', (e) => {
    e.stopPropagation();
    if (window._oledStudio) {
      window._oledStudio.togglePlayback();
    }
  });

  suitePlayPauseBtn?.addEventListener('click', () => {
    if (window._oledStudio) {
      window._oledStudio.togglePlayback();
    }
  });

  suitePrevBtn?.addEventListener('click', () => {
    if (window._oledStudio) {
      window._oledStudio.prevTrack();
    }
  });

  suiteNextBtn?.addEventListener('click', () => {
    if (window._oledStudio) {
      window._oledStudio.nextTrack();
    }
  });

  scrubber?.addEventListener('input', (e) => {
    const val = parseInt(e.target.value, 10);
    if (window._oledStudio) {
      window._oledStudio.isDraggingScrubber = true;
      const timeEl = document.getElementById('suiteTrackTime');
      if (timeEl) {
        timeEl.textContent = `${window._oledStudio.formatTime(val)} / ${window._oledStudio.formatTime(window._oledStudio.media.dur)}`;
      }
    }
  });

  scrubber?.addEventListener('change', (e) => {
    const val = parseInt(e.target.value, 10);
    if (window._oledStudio) {
      window._oledStudio.isDraggingScrubber = false;
      window._oledStudio.seekPlayback(val);
    }
  });

  // Mini live waveform animation on island canvas
  if (waveCanvas) {
    const ctx = waveCanvas.getContext('2d');
    const barCount = 5;
    const barWidth = 4;
    const gap = 4;
    let waveTick = 0;

    function renderWaveform() {
      waveTick += 0.08;
      ctx.clearRect(0, 0, waveCanvas.width, waveCanvas.height);

      const isPlaying = !!(window._oledStudio && window._oledStudio.media && window._oledStudio.media.playing);
      const accent = getComputedStyle(document.documentElement).getPropertyValue('--dynamic-accent') || '#00f3ff';
      ctx.fillStyle = isPlaying ? (accent.trim() || '#00f3ff') : 'rgba(255, 255, 255, 0.2)';

      for (let i = 0; i < barCount; i++) {
        const x = i * (barWidth + gap) + 4;
        let h = 2;
        if (isPlaying) {
          const sine = Math.sin(waveTick * 1.8 + i * 1.2);
          const cosine = Math.cos(waveTick * 2.5 - i * 0.9);
          h = Math.max(3, Math.min(14, Math.floor(8 + sine * 4 + cosine * 3)));
        } else {
          h = 2;
        }
        const y = waveCanvas.height - h;
        ctx.beginPath();
        if (ctx.roundRect) {
          ctx.roundRect(x, y, barWidth, h, 2);
        } else {
          ctx.rect(x, y, barWidth, h);
        }
        ctx.fill();
      }

      requestAnimationFrame(renderWaveform);
    }

    renderWaveform();
  }
}

// ====================================================================
// Web Portal Multi-Theme Engine
// ====================================================================
const PORTAL_THEMES = {
  aurora: {
    id: 'aurora',
    name: 'Cyberpunk Aurora',
    icon: '🌌',
    desc: 'Deep cosmic indigo & cyan neon mesh with frosted acrylics',
    palette: ['#070913', '#6366f1', '#06b6d4', '#ec4899']
  },
  oled: {
    id: 'oled',
    name: 'OLED Void Black',
    icon: '⬛',
    desc: 'True #000000 pitch black with ultra-deep cinema contrast',
    palette: ['#000000', '#14151a', '#38bdf8', '#ffffff']
  },
  synthwave: {
    id: 'synthwave',
    name: 'Synthwave 80s',
    icon: '🌆',
    desc: 'Neon magenta, retro violet & warm glowing arcade sunset',
    palette: ['#0d061c', '#f43f5e', '#c084fc', '#fbbf24']
  },
  matrix: {
    id: 'matrix',
    name: 'Emerald Matrix',
    icon: '🟩',
    desc: 'Cybernetic bio-hacker, obsidian black & electric mint',
    palette: ['#030d08', '#0e3020', '#10b981', '#2dd4bf']
  },
  ember: {
    id: 'ember',
    name: 'Solar Ember',
    icon: '🔥',
    desc: 'Molten lava, warm dark charcoal & golden hearth embers',
    palette: ['#120906', '#3a1c12', '#f97316', '#ef4444']
  },
  nordic: {
    id: 'nordic',
    name: 'Nordic Frost',
    icon: '❄️',
    desc: 'Crystalline polar slate, arctic blue & glacial glass highlights',
    palette: ['#080f1a', '#1a2e4c', '#38bdf8', '#818cf8']
  },
  zen: {
    id: 'zen',
    name: 'Zen Minimalist',
    icon: '⚪',
    desc: 'Dieter Rams & Bauhaus purity. Deep matte carbon with crisp porcelain white and whisper-quiet micro-contrasts',
    palette: ['#0a0b0d', '#181a1f', '#e2e8f0', '#94a3b8']
  },
  champagne: {
    id: 'champagne',
    name: 'Champagne Atelier',
    icon: '✨',
    desc: 'Warm obsidian silk with satin champagne gold & warm ivory. Understated luxury boutique aesthetic',
    palette: ['#0c0b09', '#241f18', '#d4af37', '#fef3c7']
  },
  titanium: {
    id: 'titanium',
    name: 'Titanium Minimal',
    icon: '🏛️',
    desc: 'Apple Space Black & architectural slate. Precision cool-grey tones with hairline platinum accents',
    palette: ['#0b0d10', '#1c222c', '#cbd5e1', '#64748b']
  },
  sage: {
    id: 'sage',
    name: 'Alpine Botanical',
    icon: '🌿',
    desc: 'Organic eucalyptus sage & Japanese matcha slate. Serene, calming, and soothing to the eyes',
    palette: ['#070c09', '#142219', '#6ee7b7', '#a7f3d0']
  },
  midnight: {
    id: 'midnight',
    name: 'Velvet Midnight',
    icon: '🌙',
    desc: 'Bespoke Savile Row midnight navy with soft royal sapphire & pearl white accents',
    palette: ['#040711', '#0e1832', '#3b82f6', '#c7d2fe']
  }
};

function applyPortalTheme(themeId, notify = true) {
  const theme = PORTAL_THEMES[themeId] || PORTAL_THEMES.aurora;
  document.documentElement.setAttribute('data-theme', theme.id);
  localStorage.setItem('wled_ui_theme', theme.id);

  // Update header button
  const iconEl = document.getElementById('headerThemeIcon');
  const textEl = document.getElementById('headerThemeText');
  if (iconEl) iconEl.textContent = theme.icon;
  if (textEl) textEl.textContent = theme.name.split(' ')[0] || theme.name;

  // Update active state in dropdown
  document.querySelectorAll('.theme-option-btn').forEach(btn => {
    if (btn.dataset.theme === theme.id) {
      btn.classList.add('active');
    } else {
      btn.classList.remove('active');
    }
  });

  // Update active badge in Settings tab
  const badgeEl = document.getElementById('activeThemeBadge');
  if (badgeEl) badgeEl.textContent = `${theme.icon} ${theme.name} (Active)`;

  // Update active class on studio cards
  document.querySelectorAll('.theme-studio-card-item').forEach(card => {
    if (card.dataset.theme === theme.id) {
      card.classList.add('active');
      const tag = card.querySelector('.theme-active-tag');
      if (tag) tag.style.display = 'inline-block';
    } else {
      card.classList.remove('active');
      const tag = card.querySelector('.theme-active-tag');
      if (tag) tag.style.display = 'none';
    }
  });

  if (notify) {
    showToast(`Portal Theme: ${theme.icon} ${theme.name}`);
  }
}

function renderThemeStudioCards() {
  const container = document.getElementById('themeStudioCards');
  if (!container) return;
  container.innerHTML = '';

  const activeThemeId = localStorage.getItem('wled_ui_theme') || 'aurora';

  Object.values(PORTAL_THEMES).forEach(theme => {
    const card = document.createElement('div');
    card.className = `theme-studio-card-item ${theme.id === activeThemeId ? 'active' : ''}`;
    card.dataset.theme = theme.id;

    const paletteHtml = theme.palette.map(c => `<span style="background: ${c};"></span>`).join('');

    card.innerHTML = `
      <div class="theme-card-top-row">
        <div class="theme-card-title-box">
          <span class="theme-card-icon">${theme.icon}</span>
          <span class="theme-card-name">${theme.name}</span>
        </div>
        <span class="theme-active-tag" style="${theme.id === activeThemeId ? '' : 'display: none;'}">Active</span>
      </div>
      <p class="theme-card-desc">${theme.desc}</p>
      <div class="theme-palette-preview">
        ${paletteHtml}
      </div>
    `;

    card.addEventListener('click', () => {
      applyPortalTheme(theme.id);
    });

    container.appendChild(card);
  });
}

function initPortalTheme() {
  const savedTheme = localStorage.getItem('wled_ui_theme') || 'aurora';
  applyPortalTheme(savedTheme, false);
  renderThemeStudioCards();

  // Header Dropdown Toggle
  const headerBtn = document.getElementById('headerThemeBtn');
  const dropdownWrapper = document.querySelector('.theme-dropdown-wrapper');
  const dropdownMenu = document.getElementById('themeDropdownMenu');

  headerBtn?.addEventListener('click', (e) => {
    e.stopPropagation();
    dropdownMenu?.classList.toggle('hide');
    dropdownWrapper?.classList.toggle('open');
  });

  // Close dropdown when clicking outside
  document.addEventListener('click', (e) => {
    if (!e.target.closest('.theme-dropdown-wrapper')) {
      dropdownMenu?.classList.add('hide');
      dropdownWrapper?.classList.remove('open');
    }
  });

  // Header Dropdown options
  document.querySelectorAll('.theme-option-btn').forEach(btn => {
    btn.addEventListener('click', (e) => {
      e.stopPropagation();
      const themeId = btn.dataset.theme;
      applyPortalTheme(themeId);
      dropdownMenu?.classList.add('hide');
      dropdownWrapper?.classList.remove('open');
    });
  });
}

function initLedTargetSelector() {
  const btnInternal = document.getElementById('btnSelectInternalRgb');
  const btnExternal = document.getElementById('btnSelectExternalStrip');
  const pill = document.getElementById('activeLedTargetPill');
  const modesPanel = document.getElementById('internalRgbModesPanel');

  const setTarget = (target, save = true) => {
    APP_STATE.activeLedTarget = target;
    if (save) {
      try { localStorage.setItem('lumios_led_target', target); } catch(e) {}
    }
    if (target === 'internal') {
      btnInternal?.classList.add('active');
      btnExternal?.classList.remove('active');
      if (pill) {
        pill.textContent = '💡 INTERNAL RGB ACTIVE (SINGLE LED)';
        pill.style.background = 'rgba(16, 185, 129, 0.25)';
        pill.style.color = '#34d399';
        pill.style.borderColor = 'rgba(52, 211, 153, 0.4)';
      }
      if (modesPanel) modesPanel.style.display = 'block';
      if (save) showToast('🎯 Target: Onboard RGB LED (GPIO 48)');
    } else {
      btnExternal?.classList.add('active');
      btnInternal?.classList.remove('active');
      if (pill) {
        pill.textContent = '🌈 EXTERNAL STRIP ACTIVE (WS2812B)';
        pill.style.background = 'rgba(59, 130, 246, 0.25)';
        pill.style.color = '#60a5fa';
        pill.style.borderColor = 'rgba(96, 165, 250, 0.4)';
      }
      if (modesPanel) modesPanel.style.display = 'none';
      if (save) showToast('🎯 Target: External Desk LED Strip');
    }
  };

  btnInternal?.addEventListener('click', () => setTarget('internal'));
  btnExternal?.addEventListener('click', () => setTarget('external'));

  // Load saved preference (defaults to 'internal' as requested by user)
  let saved = 'internal';
  try {
    const s = localStorage.getItem('lumios_led_target');
    if (s === 'external' || s === 'internal') saved = s;
  } catch(e) {}
  setTarget(saved, false);

  // Wire internal RGB mode buttons inside Lighting Studio
  document.querySelectorAll('#internalRgbModeBtnsGroup button').forEach(btn => {
    btn.addEventListener('click', () => {
      document.querySelectorAll('#internalRgbModeBtnsGroup button').forEach(b => b.classList.remove('active'));
      btn.classList.add('active');
      const mode = parseInt(btn.dataset.rgbmode, 10);
      const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
      fetch(`http://${targetIp}/set?rgb_mode=${mode}`).catch(() => {});
      const badge = document.getElementById('currentRgbModeText');
      if (badge) badge.textContent = btn.textContent.toUpperCase();
      showToast(`Onboard RGB Mode: ${btn.textContent}`);
    });
  });
}


// ====================================================================
// TAB: OLED HARDWARE HUD & DISPLAY STUDIO CONTROLLER
// ====================================================================
class OledStudioManager {
  constructor() {
    this.canvas = null;
    this.ctx = null;
    this.animId = null;
    this.frameCount = 0;
    this.simFps = 30;
    this.lastFpsUpdate = performance.now();
    this.scrollOffset = 0;
    this.bannerOffset = -112;
    this.animWave = 0;
    this.vinylAngle = 0;
    this.peakBars = new Array(32).fill(2);
    this.peakHold = new Array(32).fill(2);
    this.peakHoldSpeed = new Array(32).fill(0);
    this.pollTimer = null;
    this.sendThrottleTimer = null;

    // Hardware State Mirror
    this.state = {
      mode: 1,        // Default: 1 = Clock & Modern Watch Face (0: Music HUD, 2: Spectrum, 3: Ambient, 4: Banner)
      face: 0,        // 0: Studio Minimalist, 1: Chronos Duo, 2: Bauhaus Typography, 3: Cyber Orbit HUD
      artPos: 0,      // 0: Left, 1: Right, 2: Hidden
      vis: 1,         // 0: Bars, 1: Wave (Default: Oscilloscope Sine Wave), 2: Peak Dots, 3: Off
      icon: true,
      prog: true,
      div: false,     // Default: Seamless borderless clean gap
      bri: 255,
      inv: false,
      flip: false,
      pwr: true,
      auto: true,     // Default: Smart Auto-Switching ENABLED (auto-shows Album Art & Music HUD when playing)
      text: "LumiOS Smart Desk"
    };

    this.uploadedArtCanvas = null;

    // Live Media Cache from ESP32 /status or media sync daemon
    this.media = {
      title: "Waiting for Media...",
      artist: "LumiOS Ready",
      app: "spotify",
      pos: 0,
      dur: 0,
      playing: false,
      hasArt: false
    };

    this.playbackTicker = null;
    this.isDraggingScrubber = false;
    this.popularPresets = [
      { title: "Starboy", artist: "The Weeknd ft. Daft Punk", dur: 230, app: "spotify" },
      { title: "Blinding Lights", artist: "The Weeknd", dur: 200, app: "spotify" },
      { title: "Get Lucky", artist: "Daft Punk ft. Pharrell Williams", dur: 248, app: "spotify" },
      { title: "Bohemian Rhapsody", artist: "Queen", dur: 354, app: "youtube" },
      { title: "Interstellar Theme", artist: "Hans Zimmer", dur: 245, app: "apple" }
    ];
    this.currentPresetIdx = 0;

    // Telemetry Cache
    this.telemetry = {
      rssi: -58,
      ssid: "ichaos",
      temp: 42,
      heap: 184,
      uptime: "02:14:35",
      lightBri: 85
    };
  }

  init() {
    this.canvas = document.getElementById('oledVirtualCanvas');
    if (!this.canvas) return;
    this.ctx = this.canvas.getContext('2d');
    this.ctx.imageSmoothingEnabled = false;

    this.bindEvents();
    this.syncMediaControlsUI();
    this.startPlaybackTicker();
    this.startRenderingLoop();
    this.startStatusPolling();
    this.fetchSettings();
  }

  bindEvents() {
    // Mode selector cards
    document.querySelectorAll('.oled-mode-card').forEach(card => {
      card.addEventListener('click', () => {
        const mode = parseInt(card.dataset.mode, 10);
        this.setMode(mode);
      });
    });

    // Art position chips
    document.querySelectorAll('#oledArtPosChips .chip-sub-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        const pos = parseInt(btn.dataset.artpos, 10);
        this.setArtPos(pos);
      });
    });

    // Visualizer style chips
    document.querySelectorAll('#oledVisStyleChips .chip-sub-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        const vis = parseInt(btn.dataset.vis, 10);
        this.setVisStyle(vis);
      });
    });

    // Toggle checkboxes
    document.getElementById('oledToggleIcon')?.addEventListener('change', (e) => {
      this.state.icon = e.target.checked;
      this.sendUpdate({ icon: this.state.icon });
    });

    document.getElementById('oledToggleProgress')?.addEventListener('change', (e) => {
      this.state.prog = e.target.checked;
      this.sendUpdate({ prog: this.state.prog });
    });

    document.getElementById('oledToggleDivider')?.addEventListener('change', (e) => {
      this.state.div = e.target.checked;
      this.sendUpdate({ div: this.state.div });
    });

    // Contrast / Brightness slider
    const contrastSlider = document.getElementById('oledContrastSlider');
    const contrastVal = document.getElementById('oledContrastVal');
    contrastSlider?.addEventListener('input', (e) => {
      const val = parseInt(e.target.value, 10);
      this.state.bri = val;
      if (contrastVal) contrastVal.textContent = `${Math.round((val / 255) * 100)}%`;
      this.updateScreenBrightnessVisual();
      this.throttleSend({ bri: val });
    });

    // Smart Auto Switching
    document.getElementById('oledAutoSwitchToggle')?.addEventListener('change', (e) => {
      this.state.auto = e.target.checked;
      this.sendUpdate({ auto: this.state.auto });
      showToast(this.state.auto ? "Smart Auto-Switching ENABLED" : "Smart Auto-Switching DISABLED");
    });

    // Quick action buttons
    document.getElementById('oledInvertBtn')?.addEventListener('click', () => {
      this.toggleInvert();
    });

    document.getElementById('oledFlipBtn')?.addEventListener('click', () => {
      this.toggleFlip();
    });

    document.getElementById('oledTogglePowerBtn')?.addEventListener('click', () => {
      this.togglePower();
    });

    // Banner Text
    document.getElementById('oledUpdateBannerBtn')?.addEventListener('click', () => {
      this.updateBannerText();
    });
    document.getElementById('oledBannerTextInput')?.addEventListener('keydown', (e) => {
      if (e.key === 'Enter') this.updateBannerText();
    });

    // Quick presets
    document.getElementById('oledPresetMusicDefault')?.addEventListener('click', () => {
      this.applyPreset({ mode: 0, artPos: 0, vis: 0, icon: true, prog: true, div: true }, "Music Standard");
    });
    document.getElementById('oledPresetClockMinimal')?.addEventListener('click', () => {
      this.applyPreset({ mode: 1 }, "Desk Clock Minimal");
    });
    document.getElementById('oledPresetWideSpectrum')?.addEventListener('click', () => {
      this.applyPreset({ mode: 2 }, "Wide 128px Spectrum");
    });
    document.getElementById('oledPresetAmbientMirror')?.addEventListener('click', () => {
      this.applyPreset({ mode: 3 }, "Ambient LED Mirror");
    });

    // Save & Push to ESP32
    document.getElementById('oledSaveSettingsBtn')?.addEventListener('click', () => {
      this.pushFullSettings();
    });

    // Modern Watch Face Selector Cards
    document.querySelectorAll('#oledWatchFaceGrid .watchface-card').forEach(card => {
      card.addEventListener('click', () => {
        this.setWatchFace(card.dataset.face);
      });
    });

    // Album Art File Uploader & Dither Converter
    const artFileInput = document.getElementById('oledArtFileInput');
    document.getElementById('oledUploadArtBtn')?.addEventListener('click', () => {
      artFileInput?.click();
    });
    artFileInput?.addEventListener('change', (e) => {
      const file = e.target.files?.[0];
      if (file) this.handleArtUpload(file);
    });
    document.getElementById('oledResetArtBtn')?.addEventListener('click', () => {
      this.resetArtToDefault();
    });

    // Now Playing Track & Playback Controller Event Bindings
    const titleInput = document.getElementById('mediaInputTitle');
    const artistInput = document.getElementById('mediaInputArtist');

    const handleTrackInputChange = () => {
      const title = titleInput?.value.trim() || 'Waiting for Media...';
      const artist = artistInput?.value.trim() || 'LumiOS Ready';
      const isIdle = (title === 'Waiting for Media...');
      this.setMediaTrack({ title, artist, playing: !isIdle }, true);
      if (!isIdle) {
        this.fetchOnlineAlbumArt(title, artist);
      } else {
        this.resetArtToDefault();
      }
    };

    titleInput?.addEventListener('change', handleTrackInputChange);
    artistInput?.addEventListener('change', handleTrackInputChange);

    // Auto-Fetch Online Album Art
    document.getElementById('btnMediaFetchOnlineArt')?.addEventListener('click', () => {
      const title = titleInput?.value.trim() || this.media.title;
      const artist = artistInput?.value.trim() || this.media.artist;
      this.fetchOnlineAlbumArt(title, artist);
    });

    // Quick Track Presets
    document.querySelectorAll('#quickTrackChips .media-preset-chip').forEach(chip => {
      chip.addEventListener('click', () => {
        const title = chip.dataset.title;
        const artist = chip.dataset.artist;
        const dur = parseInt(chip.dataset.dur, 10) || 200;
        const app = chip.dataset.app || 'spotify';
        if (titleInput) titleInput.value = title;
        if (artistInput) artistInput.value = artist;
        this.setMediaTrack({ title, artist, dur, pos: 0, app, playing: true }, true);
        this.fetchOnlineAlbumArt(title, artist);
      });
    });

    // Media Source Chips
    document.querySelectorAll('#mediaSourceChips .chip-sub-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        document.querySelectorAll('#mediaSourceChips .chip-sub-btn').forEach(b => b.classList.remove('active'));
        btn.classList.add('active');
        const source = btn.dataset.source;
        this.setMediaTrack({ app: source }, true);
      });
    });

    // Playback Transport Buttons
    document.getElementById('btnMediaPlayPause')?.addEventListener('click', () => {
      this.togglePlayback();
    });

    document.getElementById('btnMediaPrev')?.addEventListener('click', () => {
      this.prevTrack();
    });

    document.getElementById('btnMediaNext')?.addEventListener('click', () => {
      this.nextTrack();
    });

    // Scrubber Slider
    const scrubber = document.getElementById('mediaScrubberSlider');
    if (scrubber) {
      scrubber.addEventListener('mousedown', () => { this.isDraggingScrubber = true; });
      scrubber.addEventListener('touchstart', () => { this.isDraggingScrubber = true; });
      scrubber.addEventListener('input', (e) => {
        const pos = parseInt(e.target.value, 10);
        this.media.pos = pos;
        const timeEl = document.getElementById('mediaTimeReadout');
        if (timeEl) timeEl.textContent = `${this.formatTime(pos)} / ${this.formatTime(this.media.dur)}`;
      });
      scrubber.addEventListener('change', (e) => {
        this.isDraggingScrubber = false;
        this.seekPlayback(parseInt(e.target.value, 10));
      });
    }
  }

  setWatchFace(face) {
    this.state.face = parseInt(face, 10);
    this.state.mode = 1; // Ensure clock mode is active
    this.syncUI();
    const faceNames = [
      "Studio Minimalist",
      "Chronos Duo Horology",
      "Bauhaus Swiss Typography",
      "Cyber Orbit HUD",
      "Neo Horizon Diurnal",
      "Aviator Flieger Pilot",
      "Neo-Tokyo Cyber Matrix",
      "Zen Minimalist Horology"
    ];
    showToast(`Watch Face: ${faceNames[this.state.face] || face}`);
    this.sendUpdate({ mode: 1, face: this.state.face });
  }

  handleArtUpload(file) {
    if (!file || !file.type.startsWith('image/')) {
      showToast('Please select a valid image file');
      return;
    }
    const reader = new FileReader();
    reader.onload = (e) => {
      const img = new Image();
      img.onload = () => {
        this.applyAlbumArtFromImage(img);
        showToast('64×64 Album Art Uploaded Successfully!');
      };
      img.src = e.target.result;
    };
    reader.readAsDataURL(file);
  }

  applyAlbumArtFromImage(img) {
    const c = document.createElement('canvas');
    c.width = 64;
    c.height = 64;
    const ctx = c.getContext('2d');
    const minDim = Math.min(img.width, img.height);
    const sx = (img.width - minDim) / 2;
    const sy = (img.height - minDim) / 2;
    ctx.drawImage(img, sx, sy, minDim, minDim, 0, 0, 64, 64);

    const imgData = ctx.getImageData(0, 0, 64, 64);
    const d = imgData.data;
    const gray = new Float32Array(64 * 64);
    for (let i = 0; i < 64 * 64; i++) {
      const idx = i * 4;
      gray[i] = 0.299 * d[idx] + 0.587 * d[idx + 1] + 0.114 * d[idx + 2];
    }

    const bytes = new Uint8Array(512);
    for (let y = 0; y < 64; y++) {
      for (let x = 0; x < 64; x++) {
        const idx = y * 64 + x;
        const oldVal = gray[idx];
        const newVal = oldVal < 128 ? 0 : 255;
        const err = oldVal - newVal;

        if (x + 1 < 64) gray[idx + 1] += err * (7 / 16);
        if (y + 1 < 64) {
          if (x > 0) gray[(y + 1) * 64 + (x - 1)] += err * (3 / 16);
          gray[(y + 1) * 64 + x] += err * (5 / 16);
          if (x + 1 < 64) gray[(y + 1) * 64 + (x + 1)] += err * (1 / 16);
        }

        if (newVal > 128) {
          const byteIdx = y * 8 + Math.floor(x / 8);
          bytes[byteIdx] |= (1 << (x % 8));
        }
      }
    }

    let hex = '';
    for (let b = 0; b < 512; b++) {
      hex += bytes[b].toString(16).padStart(2, '0');
    }

    this.uploadedArtCanvas = c;
    this.media.hasArt = true;
    this.syncUI();

    const dataUrl = img.src || c.toDataURL();
    const islandThumb = document.getElementById('islandThumb');
    if (islandThumb) islandThumb.src = dataUrl;
    const suiteAlbumArt = document.getElementById('suiteAlbumArtImg');
    if (suiteAlbumArt) suiteAlbumArt.src = dataUrl;

    const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
    fetch(`http://${targetIp}/art`, {
      method: 'POST',
      headers: { 'Content-Type': 'text/plain' },
      body: hex
    }).catch(() => {});
  }

  async fetchOnlineAlbumArt(title, artist) {
    if (!title) return;
    const query = `${title} ${artist || ''}`.trim();
    showToast(`Searching online album art for: "${query}"...`);
    try {
      const url = `https://itunes.apple.com/search?term=${encodeURIComponent(query)}&entity=song&limit=1`;
      const res = await fetch(url, { signal: AbortSignal.timeout(4500) });
      if (!res.ok) throw new Error('Search failed');
      const data = await res.json();
      if (data.results && data.results.length > 0) {
        const item = data.results[0];
        let artUrl = item.artworkUrl100 || item.artworkUrl60;
        if (artUrl) {
          artUrl = artUrl.replace('100x100bb', '600x600bb').replace('60x60bb', '600x600bb');
          const img = new Image();
          img.crossOrigin = 'anonymous';
          img.onload = () => {
            this.applyAlbumArtFromImage(img);
            showToast(`Loaded Official Album Art for "${item.trackName || title}"!`);
          };
          img.onerror = () => {
            showToast('Unable to load artwork image stream');
          };
          img.src = artUrl;
          return;
        }
      }
      showToast('No online artwork match found. Using Default Album Cover.');
    } catch (e) {
      showToast('Online artwork search offline. Using Default Album Cover.');
    }
  }

  resetArtToDefault(notify = true) {
    this.uploadedArtCanvas = null;
    this.media.hasArt = false;
    this.syncUI();
    const defaultArt = "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='88' height='88' viewBox='0 0 24 24' fill='none' stroke='%2300f3ff' stroke-width='1.8' stroke-linecap='round' stroke-linejoin='round'><rect width='24' height='24' rx='6' fill='%23111827'/><path d='M9 18V5l12-2v13'/><circle cx='6' cy='18' r='3'/><circle cx='18' cy='16' r='3'/></svg>";
    const islandThumb = document.getElementById('islandThumb');
    if (islandThumb) islandThumb.src = defaultArt;
    const suiteAlbumArt = document.getElementById('suiteAlbumArtImg');
    if (suiteAlbumArt) suiteAlbumArt.src = defaultArt;
    if (notify) showToast('Album Artwork reset to Default Album Cover');
  }

  setMediaTrack(meta, pushToEsp32 = true) {
    if (meta.title !== undefined) this.media.title = meta.title;
    if (meta.artist !== undefined) this.media.artist = meta.artist;
    if (meta.app !== undefined) this.media.app = meta.app;
    if (meta.pos !== undefined) this.media.pos = meta.pos;
    if (meta.dur !== undefined) this.media.dur = meta.dur;
    if (meta.playing !== undefined) this.media.playing = !!meta.playing;

    APP_STATE.mediaTitle = this.media.title;
    APP_STATE.mediaArtist = this.media.artist;
    APP_STATE.mediaPlaying = this.media.playing;
    APP_STATE.mediaDur = this.media.dur;
    APP_STATE.mediaPos = this.media.pos;

    this.syncMediaControlsUI();
    this.startPlaybackTicker();

    if (pushToEsp32) {
      this.pushMediaToEsp32();
    }
  }

  pushMediaToEsp32() {
    const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
    const params = new URLSearchParams({
      title: this.media.title,
      artist: this.media.artist,
      app: this.media.app,
      pos: this.media.pos,
      dur: this.media.dur,
      status: this.media.playing ? 'playing' : 'paused'
    });
    fetch(`http://${targetIp}/media?${params.toString()}`).catch(() => {});
  }

  togglePlayback(forcePlay) {
    if (forcePlay !== undefined) {
      this.media.playing = forcePlay;
    } else {
      this.media.playing = !this.media.playing;
    }

    if (this.media.playing && this.state.auto && this.state.mode !== 0) {
      this.setMode(0);
    }

    this.syncMediaControlsUI();
    this.startPlaybackTicker();
    this.pushMediaToEsp32();
    showToast(this.media.playing ? '▶ Music Playing (Now Playing HUD)' : '⏸ Music Paused');
  }

  nextTrack() {
    this.currentPresetIdx = (this.currentPresetIdx + 1) % this.popularPresets.length;
    const next = this.popularPresets[this.currentPresetIdx];
    this.setMediaTrack({ title: next.title, artist: next.artist, dur: next.dur, pos: 0, app: next.app, playing: true }, true);
    this.fetchOnlineAlbumArt(next.title, next.artist);
    showToast(`Next Track: ${next.title}`);
  }

  prevTrack() {
    this.currentPresetIdx = (this.currentPresetIdx - 1 + this.popularPresets.length) % this.popularPresets.length;
    const prev = this.popularPresets[this.currentPresetIdx];
    this.setMediaTrack({ title: prev.title, artist: prev.artist, dur: prev.dur, pos: 0, app: prev.app, playing: true }, true);
    this.fetchOnlineAlbumArt(prev.title, prev.artist);
    showToast(`Previous Track: ${prev.title}`);
  }

  seekPlayback(pos) {
    this.media.pos = Math.max(0, Math.min(pos, this.media.dur || 240));
    this.syncMediaControlsUI();
    const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
    fetch(`http://${targetIp}/media?pos=${this.media.pos}`).catch(() => {});
  }

  syncMediaControlsUI() {
    const titleInput = document.getElementById('mediaInputTitle');
    const artistInput = document.getElementById('mediaInputArtist');
    if (titleInput && titleInput !== document.activeElement) titleInput.value = this.media.title;
    if (artistInput && artistInput !== document.activeElement) artistInput.value = this.media.artist;

    const playPauseBtn = document.getElementById('btnMediaPlayPause');
    if (playPauseBtn) {
      playPauseBtn.textContent = this.media.playing ? '⏸ Pause' : '▶ Play';
      playPauseBtn.className = this.media.playing ? 'glass-btn btn-danger' : 'glass-btn btn-prominent';
    }

    const statusBadge = document.getElementById('nowPlayingStatusBadge');
    if (statusBadge) {
      statusBadge.textContent = this.media.playing ? 'PLAYING' : 'PAUSED';
      statusBadge.className = 'badge ' + (this.media.playing ? 'badge-success' : 'badge-warning');
    }

    const appBadge = document.getElementById('nowPlayingAppBadge');
    if (appBadge) {
      appBadge.textContent = (this.media.app || 'SPOTIFY').toUpperCase();
    }

    const timeEl = document.getElementById('mediaTimeReadout');
    if (timeEl) {
      timeEl.textContent = `${this.formatTime(this.media.pos)} / ${this.formatTime(this.media.dur)}`;
    }

    const scrub = document.getElementById('mediaScrubberSlider');
    if (scrub && !this.isDraggingScrubber) {
      scrub.max = this.media.dur || 240;
      scrub.value = this.media.pos;
    }

    // Dynamic Island & Media Suite Sync
    const islandTitle = document.getElementById('islandTitle');
    if (islandTitle) islandTitle.textContent = this.media.title || 'Waiting for Media...';
    const islandArtist = document.getElementById('islandArtist');
    if (islandArtist) islandArtist.textContent = this.media.artist || 'LumiOS Ready';

    const islandPlayBtn = document.getElementById('islandPlayPauseBtn');
    if (islandPlayBtn) {
      islandPlayBtn.innerHTML = this.media.playing
        ? `<svg viewBox="0 0 24 24" width="14" height="14" fill="currentColor"><rect x="6" y="4" width="4" height="16"/><rect x="14" y="4" width="4" height="16"/></svg>`
        : `<svg viewBox="0 0 24 24" width="14" height="14" fill="currentColor"><polygon points="5 3 19 12 5 21 5 3"/></svg>`;
    }

    const fabPlayIcon = document.getElementById('fabPlayIcon');
    if (fabPlayIcon) {
      fabPlayIcon.textContent = this.media.playing ? '⏸' : '▶';
    }

    const suiteTitle = document.getElementById('suiteTrackTitle');
    if (suiteTitle) suiteTitle.textContent = this.media.title || 'Waiting for Media...';
    const suiteArtist = document.getElementById('suiteTrackArtist');
    if (suiteArtist) suiteArtist.textContent = this.media.artist || 'LumiOS Ready';

    const suiteBadge = document.getElementById('islandSourceBadge');
    if (suiteBadge) suiteBadge.textContent = (this.media.app || 'SPOTIFY').toUpperCase();

    const suitePlayBtn = document.getElementById('suitePlayPauseBtn');
    if (suitePlayBtn) {
      suitePlayBtn.textContent = this.media.playing ? '⏸ Pause' : '▶ Play';
      suitePlayBtn.className = this.media.playing ? 'glass-btn btn-danger' : 'glass-btn btn-prominent';
    }

    const suiteTime = document.getElementById('suiteTrackTime');
    if (suiteTime) {
      suiteTime.textContent = `${this.formatTime(this.media.pos)} / ${this.formatTime(this.media.dur)}`;
    }

    const suiteScrub = document.getElementById('suiteTrackScrubber');
    if (suiteScrub && !this.isDraggingScrubber) {
      suiteScrub.max = this.media.dur || 240;
      suiteScrub.value = this.media.pos;
    }
  }

  startPlaybackTicker() {
    if (this.media.playing) {
      if (!this.playbackTicker) {
        this.playbackTicker = setInterval(() => {
          if (this.media.playing) {
            if (this.media.dur > 0 && this.media.pos < this.media.dur) {
              this.media.pos++;
              const scrub = document.getElementById('mediaScrubberSlider');
              if (scrub && !this.isDraggingScrubber) scrub.value = this.media.pos;
              const timeEl = document.getElementById('mediaTimeReadout');
              if (timeEl) timeEl.textContent = `${this.formatTime(this.media.pos)} / ${this.formatTime(this.media.dur)}`;

              const suiteTime = document.getElementById('suiteTrackTime');
              if (suiteTime) suiteTime.textContent = `${this.formatTime(this.media.pos)} / ${this.formatTime(this.media.dur)}`;
              const suiteScrub = document.getElementById('suiteTrackScrubber');
              if (suiteScrub && !this.isDraggingScrubber) suiteScrub.value = this.media.pos;
            }
          }
        }, 1000);
      }
    } else {
      if (this.playbackTicker) {
        clearInterval(this.playbackTicker);
        this.playbackTicker = null;
      }
    }
  }

  setMode(mode) {
    this.state.mode = mode;
    this.syncUI();
    const modeNames = [
      "Now Playing Music HUD",
      "Digital Clock & Telemetry",
      "128px Audio Spectrum",
      "Ambient Lightbar Mirror",
      "Cyberpunk Banner Ticker",
      "Web Studio Mobile QR Code",
      "Wi-Fi Quick-Connect QR Code"
    ];
    showToast(`OLED Mode: ${modeNames[mode] || mode}`);
    this.sendUpdate({ mode: this.state.mode });
  }

  setArtPos(pos) {
    this.state.artPos = pos;
    this.syncUI();
    const posNames = ["Album Art: Left (Maximized)", "Album Art: Right Side", "Album Art: Hidden (Full Width)"];
    showToast(posNames[pos] || `Art Position: ${pos}`);
    this.sendUpdate({ artPos: this.state.artPos });
  }

  setVisStyle(vis) {
    this.state.vis = vis;
    this.syncUI();
    const visNames = ["Visualizer: Equalizer Bars", "Visualizer: Sine Waveform", "Visualizer: Floating Peak Dots", "Visualizer: Disabled"];
    showToast(visNames[vis] || `Vis Style: ${vis}`);
    this.sendUpdate({ vis: this.state.vis });
  }

  toggleInvert() {
    this.state.inv = !this.state.inv;
    this.syncUI();
    showToast(this.state.inv ? "OLED Colors Inverted (White Theme)" : "OLED Colors Restored (Dark Theme)");
    this.sendUpdate({ inv: this.state.inv });
  }

  toggleFlip() {
    this.state.flip = !this.state.flip;
    this.syncUI();
    showToast(this.state.flip ? "OLED Flipped 180° (Inverted Mount)" : "OLED Normal Orientation");
    this.sendUpdate({ flip: this.state.flip });
  }

  togglePower() {
    this.state.pwr = !this.state.pwr;
    this.syncUI();
    showToast(this.state.pwr ? "OLED Display Active (ON)" : "OLED Display Standby (SLEEP)");
    this.sendUpdate({ pwr: this.state.pwr });
  }

  updateBannerText() {
    const input = document.getElementById('oledBannerTextInput');
    const text = input ? input.value.trim() : "";
    if (text) {
      this.state.text = text;
      showToast(`OLED Banner Updated: "${text}"`);
      this.sendUpdate({ text: this.state.text });
    }
  }

  applyPreset(partial, name) {
    Object.assign(this.state, partial);
    this.syncUI();
    showToast(`Applied OLED Preset: ${name}`);
    this.sendUpdate(this.state);
  }

  updateScreenBrightnessVisual() {
    if (!this.canvas) return;
    const factor = Math.max(0.15, this.state.bri / 255);
    this.canvas.style.opacity = factor.toFixed(2);
    this.canvas.style.filter = `drop-shadow(0 0 ${(4 * factor).toFixed(1)}px rgba(0, 242, 254, ${(0.6 * factor).toFixed(2)}))`;
    if (this.state.inv) {
      this.canvas.classList.add('oled-inverted');
    } else {
      this.canvas.classList.remove('oled-inverted');
    }
  }

  syncUI() {
    // Mode cards
    document.querySelectorAll('.oled-mode-card').forEach(card => {
      const mode = parseInt(card.dataset.mode, 10);
      card.classList.toggle('active', mode === this.state.mode);
    });

    // Navigation tab badge
    const badge = document.getElementById('oledModeBadge');
    if (badge) {
      const labels = ["HUD", "CLOCK", "SPECTRUM", "AMBIENT", "BANNER", "QR WEB", "QR WIFI"];
      badge.textContent = labels[this.state.mode] || "OLED";
    }

    // Sub-customizer visibility
    const musicCust = document.getElementById('oledMusicCustomizer');
    const clockCust = document.getElementById('oledClockCustomizer');
    const bannerCust = document.getElementById('oledBannerCustomizer');
    if (musicCust) musicCust.classList.toggle('hide', this.state.mode !== 0);
    if (clockCust) clockCust.classList.toggle('hide', this.state.mode !== 1);
    if (bannerCust) bannerCust.classList.toggle('hide', this.state.mode !== 4);

    // Watch Face Cards
    document.querySelectorAll('#oledWatchFaceGrid .watchface-card').forEach(card => {
      const f = parseInt(card.dataset.face, 10);
      card.classList.toggle('active', f === (this.state.face || 0));
    });

    // Art position chips
    document.querySelectorAll('#oledArtPosChips .chip-sub-btn').forEach(btn => {
      const p = parseInt(btn.dataset.artpos, 10);
      btn.classList.toggle('active', p === this.state.artPos);
    });

    // Vis style chips
    document.querySelectorAll('#oledVisStyleChips .chip-sub-btn').forEach(btn => {
      const v = parseInt(btn.dataset.vis, 10);
      btn.classList.toggle('active', v === this.state.vis);
    });

    // Checkboxes
    const chkIcon = document.getElementById('oledToggleIcon');
    if (chkIcon) chkIcon.checked = !!this.state.icon;
    const chkProg = document.getElementById('oledToggleProgress');
    if (chkProg) chkProg.checked = !!this.state.prog;
    const chkDiv = document.getElementById('oledToggleDivider');
    if (chkDiv) chkDiv.checked = !!this.state.div;
    const chkAuto = document.getElementById('oledAutoSwitchToggle');
    if (chkAuto) chkAuto.checked = !!this.state.auto;

    // Contrast Slider
    const contrastSlider = document.getElementById('oledContrastSlider');
    const contrastVal = document.getElementById('oledContrastVal');
    if (contrastSlider) contrastSlider.value = this.state.bri;
    if (contrastVal) contrastVal.textContent = `${Math.round((this.state.bri / 255) * 100)}%`;

    // Banner Text Input
    const bannerInput = document.getElementById('oledBannerTextInput');
    if (bannerInput && this.state.text) bannerInput.value = this.state.text;

    // Quick Actions
    const pwrIcon = document.getElementById('oledPwrIcon');
    const pwrText = document.getElementById('oledPwrText');
    const pwrBtn = document.getElementById('oledTogglePowerBtn');
    if (pwrIcon) pwrIcon.textContent = this.state.pwr ? "⚡" : "💤";
    if (pwrText) pwrText.textContent = this.state.pwr ? "Display ON" : "Display SLEEP";
    if (pwrBtn) pwrBtn.classList.toggle('active-accent', !this.state.pwr);

    // Canvas filters
    if (this.canvas) {
      this.canvas.classList.toggle('oled-inverted', !!this.state.inv);
      this.canvas.classList.toggle('oled-flipped', !!this.state.flip);
      this.updateScreenBrightnessVisual();
    }
  }

  async fetchSettings() {
    try {
      const targetIp = APP_STATE.ip || defaultTargetIp;
      const res = await fetch(`http://${targetIp}/oled`, { cache: 'no-store' });
      if (res.ok) {
        const data = await res.json();
        Object.assign(this.state, data);
        this.syncUI();
      }
    } catch (e) {
      // Offline fallback
    }
  }

  async sendUpdate(partial) {
    Object.assign(this.state, partial);
    this.syncUI();
    try {
      const targetIp = APP_STATE.ip || defaultTargetIp;
      await fetch(`http://${targetIp}/oled`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(this.state)
      });
    } catch (e) {
      // Ignore network errors in demo/local mode
    }
  }

  throttleSend(partial) {
    Object.assign(this.state, partial);
    if (this.sendThrottleTimer) return;
    this.sendThrottleTimer = setTimeout(() => {
      this.sendThrottleTimer = null;
      this.sendUpdate(partial);
    }, 60);
  }

  async pushFullSettings() {
    try {
      const targetIp = APP_STATE.ip || defaultTargetIp;
      showToast("Synchronizing OLED Studio to ESP32...");
      const res = await fetch(`http://${targetIp}/oled`, {
        method: 'POST',
        headers: { 'Content-Type': 'application/json' },
        body: JSON.stringify(this.state)
      });
      if (res.ok) {
        showToast("OLED HUD synchronized to ESP32!");
      } else {
        showToast("Settings sent to ESP32");
      }
    } catch (e) {
      showToast("OLED parameters applied locally");
    }
  }

  startStatusPolling() {
    if (this.pollTimer) clearInterval(this.pollTimer);
    this.pollTimer = setInterval(async () => {
      try {
        const targetIp = APP_STATE.ip || defaultTargetIp;
        const res = await fetch(`http://${targetIp}/status`, { cache: 'no-store' });
        if (res.ok) {
          const data = await res.json();
          if (data.media_title !== undefined) {
            const titleChanged = (this.media.title !== data.media_title);
            this.media.title = data.media_title;
            this.media.artist = data.media_artist || (data.media_title === 'Waiting for Media...' ? 'LumiOS Ready' : 'Unknown Artist');
            if (titleChanged) {
              if (data.media_title === 'Waiting for Media...') {
                this.resetArtToDefault(false);
              } else {
                this.fetchOnlineAlbumArt(this.media.title, this.media.artist);
              }
            }
          }
          if (data.media_app) this.media.app = data.media_app.toLowerCase();
          if (data.media_pos !== undefined && !this.isDraggingScrubber) this.media.pos = data.media_pos;
          if (data.media_dur !== undefined) this.media.dur = data.media_dur;
          if (data.media_playing !== undefined) this.media.playing = data.media_playing;
          if (data.has_art !== undefined) this.media.hasArt = data.has_art;
          this.syncMediaControlsUI();

          if (data.oled_mode !== undefined && this.state.mode !== data.oled_mode) {
            this.state.mode = data.oled_mode;
            this.syncUI();
          }
          if (data.oled_face !== undefined && this.state.face !== data.oled_face) {
            this.state.face = data.oled_face;
            this.syncUI();
          }
          if (data.oled_bri !== undefined && Math.abs(this.state.bri - data.oled_bri) > 2) {
            this.state.bri = data.oled_bri;
            this.syncUI();
          }
        }
      } catch (e) {}
    }, 2500);
  }

  startRenderingLoop() {
    const loop = (now) => {
      this.frameCount++;
      if (now - this.lastFpsUpdate >= 500) {
        this.simFps = Math.round((this.frameCount * 1000) / (now - this.lastFpsUpdate));
        this.frameCount = 0;
        this.lastFpsUpdate = now;
        const fpsEl = document.getElementById('oledSimFps');
        if (fpsEl) fpsEl.textContent = `${this.simFps} FPS`;
      }

      this.updateAnimations();
      this.render();
      this.animId = requestAnimationFrame(loop);
    };
    this.animId = requestAnimationFrame(loop);
  }

  updateAnimations() {
    this.animWave += 0.08;
    this.vinylAngle += 0.035;
    this.scrollOffset += 0.45;
    this.bannerOffset += 0.65;
    if (this.bannerOffset > 240) this.bannerOffset = -112;

    // Peak Hold Physics for Spectrum Mode
    for (let i = 0; i < 32; i++) {
      if (this.peakBars[i] >= this.peakHold[i]) {
        this.peakHold[i] = this.peakBars[i];
        this.peakHoldSpeed[i] = 0;
      } else {
        this.peakHoldSpeed[i] += 0.08;
        this.peakHold[i] = Math.max(2, this.peakHold[i] - this.peakHoldSpeed[i]);
      }
    }
  }

  render() {
    const ctx = this.ctx;
    if (!ctx) return;
    const w = 128;
    const h = 64;

    // High contrast black background
    ctx.fillStyle = '#010409';
    ctx.fillRect(0, 0, w, h);

    // If power is OFF
    if (!this.state.pwr) {
      ctx.fillStyle = '#0f172a';
      ctx.font = 'bold 8px monospace';
      ctx.textAlign = 'center';
      ctx.fillText('STANDBY // SLEEP', 64, 32);
      ctx.font = '6px monospace';
      ctx.fillText('DISPLAY POWER OFF', 64, 42);
      const blink = Math.floor(performance.now() / 600) % 2 === 0;
      ctx.fillStyle = blink ? '#00f2fe' : '#1e293b';
      ctx.fillRect(62, 48, 4, 2);
      return;
    }

    let activeMode = this.state.mode;
    if (this.state.auto && this.state.mode !== 5 && this.state.mode !== 6) {
      activeMode = this.media.playing ? 0 : this.state.mode;
    }

    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    switch (activeMode) {
      case 1:
        this.renderClockTelemetryHUD(ctx);
        break;
      case 2:
        this.renderFullSpectrumHUD(ctx);
        break;
      case 3:
        this.renderAmbientMirrorHUD(ctx);
        break;
      case 4:
        this.renderCustomBannerHUD(ctx);
        break;
      case 5:
        this.renderQRCodeScreenSim(ctx, false);
        break;
      case 6:
        this.renderQRCodeScreenSim(ctx, true);
        break;
      case 0:
      default:
        this.renderMusicPlayerHUD(ctx);
        break;
    }
  }

  renderQRCodeScreenSim(ctx, isWifi) {
    // Clear display buffer with OLED deep black
    ctx.fillStyle = '#010409';
    ctx.fillRect(0, 0, 128, 64);

    // Draw crisp white backing box for QR code on left (x=3..57, y=5..59)
    ctx.fillStyle = '#ffffff';
    ctx.fillRect(3, 5, 54, 54);

    // Render simulated QR modules inside the box
    ctx.fillStyle = '#000000';
    // Position detection patterns (top-left, top-right, bottom-left)
    const drawFinder = (fx, fy) => {
      ctx.fillRect(fx, fy, 14, 14);
      ctx.fillStyle = '#ffffff';
      ctx.fillRect(fx + 2, fy + 2, 10, 10);
      ctx.fillStyle = '#000000';
      ctx.fillRect(fx + 4, fy + 4, 6, 6);
    };
    drawFinder(6, 8);
    drawFinder(39, 8);
    drawFinder(6, 41);

    // Deterministic pseudo-QR pattern
    const seed = isWifi ? 0xbeef : 0xcafe;
    for (let qy = 0; qy < 23; qy++) {
      for (let qx = 0; qx < 23; qx++) {
        // Skip finder zones
        if ((qx < 8 && qy < 8) || (qx > 14 && qy < 8) || (qx < 8 && qy > 14)) continue;
        const v = ((qx * 37 + qy * 19 + seed) ^ (qx * qy)) % 7;
        if (v < 3) {
          ctx.fillRect(6 + qx * 2, 8 + qy * 2, 2, 2);
        }
      }
    }

    // Right Side HUD (x=64..127)
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // Header Pill
    ctx.strokeRect(64, 4, 60, 12);
    ctx.font = 'bold 7px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(isWifi ? "WIFI JOIN" : "WEB LINK", 94, 13);

    // Content details
    ctx.font = '6px monospace';
    ctx.textAlign = 'left';
    if (isWifi) {
      ctx.fillStyle = '#94a3b8';
      ctx.fillText("SSID: v20p", 64, 26);
      ctx.fillText("PASS: honululu", 64, 36);
      ctx.fillStyle = '#38bdf8';
      ctx.fillText("WPA2 AUTO", 64, 46);
    } else {
      const ipStr = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || "10.187.80.233";
      ctx.fillStyle = '#94a3b8';
      ctx.fillText("IP ADDR:", 64, 25);
      ctx.fillStyle = '#38bdf8';
      ctx.font = 'bold 7px monospace';
      ctx.fillText(ipStr, 64, 35);
      ctx.font = '6px monospace';
      ctx.fillStyle = '#94a3b8';
      ctx.fillText("PORT: 80 / HTTP", 64, 45);
    }

    // Exit prompt footer
    ctx.fillStyle = '#64748b';
    ctx.font = '6px monospace';
    ctx.fillText("TAP BTN: EXIT", 64, 57);
  }

  renderMusicPlayerHUD(ctx) {
    const artPos = this.state.artPos;
    const showDiv = this.state.div;
    const showIcon = this.state.icon;
    const showProg = this.state.prog;
    const vis = this.state.vis;

    // CASE A: Album Art Left (Maximized 64x64 Album Cover - Borderless Flush)
    if (artPos === 0) {
      if (this.uploadedArtCanvas && this.media.hasArt) {
        ctx.drawImage(this.uploadedArtCanvas, 0, 0, 64, 64);
      } else {
        this.drawDefaultAlbumCover(ctx, 0, 0, 64);
      }
      // Zero borders / flush to screen edges!
      this.drawTrackMetadata(ctx, 66, 61, showIcon, showProg, vis);
    }
    // CASE B: Album Art Right (64x64 Album Cover)
    else if (artPos === 1) {
      this.drawTrackMetadata(ctx, 2, 59, showIcon, showProg, vis);
      if (showDiv) {
        this.drawDottedVLine(ctx, 63, 0, 64);
      }
      if (this.uploadedArtCanvas && this.media.hasArt) {
        ctx.drawImage(this.uploadedArtCanvas, 64, 0, 64, 64);
      } else {
        this.drawDefaultAlbumCover(ctx, 64, 0, 64);
      }
    }
    // CASE C: Album Art Hidden (Full Width 128px)
    else {
      this.drawFullWidthMusic(ctx, 4, 120, showIcon, showProg, vis);
    }
  }

  drawDefaultAlbumCover(ctx, x, y, size = 64) {
    ctx.save();
    // Outer album jacket sleeve border
    ctx.strokeStyle = '#00f2fe';
    ctx.lineWidth = 1;
    ctx.strokeRect(x + 1, y + 1, size - 2, size - 2);
    ctx.strokeRect(x + 3, y + 3, size - 6, size - 6);

    // Diagonal corner bevels
    ctx.beginPath();
    ctx.moveTo(x + 1, y + 6); ctx.lineTo(x + 6, y + 1);
    ctx.moveTo(x + size - 6, y + 1); ctx.lineTo(x + size - 1, y + 6);
    ctx.moveTo(x + 1, y + size - 6); ctx.lineTo(x + 6, y + size - 1);
    ctx.moveTo(x + size - 6, y + size - 1); ctx.lineTo(x + size - 1, y + size - 6);
    ctx.stroke();

    // Top Header Banner
    ctx.fillStyle = '#00f2fe';
    ctx.fillRect(x + 6, y + 5, size - 12, 9);
    ctx.fillStyle = '#010409';
    ctx.font = 'bold 6px monospace';
    ctx.textAlign = 'center';
    ctx.fillText("ALBUM ART", x + size / 2, y + 12);

    // Center Graphic: Sun with cutout blinds
    ctx.strokeStyle = '#00f2fe';
    ctx.beginPath();
    ctx.arc(x + 32, y + 25, 8, 0, Math.PI * 2);
    ctx.stroke();
    // Cutout blinds
    ctx.fillStyle = '#010409';
    ctx.fillRect(x + 24, y + 23, 16, 1);
    ctx.fillRect(x + 25, y + 26, 14, 1);
    ctx.fillRect(x + 27, y + 29, 10, 1);

    // Mountain soundwave peaks
    ctx.strokeStyle = '#00f2fe';
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(x + 7, y + 43);
    ctx.lineTo(x + 23, y + 27);
    ctx.lineTo(x + 35, y + 39);
    ctx.lineTo(x + 49, y + 25);
    ctx.lineTo(x + 57, y + 43);
    ctx.stroke();

    // Horizon line
    ctx.beginPath();
    ctx.moveTo(x + 6, y + 43);
    ctx.lineTo(x + 58, y + 43);
    ctx.stroke();

    // Perspective floor lines
    [12, 20, 28, 36, 44, 52].forEach(px => {
      ctx.beginPath();
      ctx.moveTo(x + px, y + 43);
      ctx.lineTo(x + 32 + (px - 32) * 1.5, y + 52);
      ctx.stroke();
    });
    ctx.strokeRect(x + 6, y + 47, size - 12, 1);

    // Bottom Hi-Fi Badge
    ctx.fillStyle = '#00f2fe';
    ctx.fillRect(x + 7, y + 53, size - 14, 6);
    ctx.fillStyle = '#010409';
    ctx.font = 'bold 5px monospace';
    ctx.textAlign = 'center';
    ctx.fillText("HI-FI STEREO", x + size / 2, y + 58);

    ctx.restore();
  }

  drawDottedVLine(ctx, x, y1, y2) {
    ctx.fillStyle = 'rgba(0, 242, 254, 0.55)';
    for (let y = y1; y < y2; y += 2) {
      ctx.fillRect(x, y, 1, 1);
    }
  }

  drawTrackMetadata(ctx, x, w, showIcon, showProg, vis) {
    ctx.textAlign = 'left';
    ctx.fillStyle = '#00f2fe';

    // Header Row: App Icon & State
    let textX = x;
    if (showIcon) {
      if (this.media.app.includes('spot')) {
        this.drawSpotifyIcon(ctx, x, 0);
      } else if (this.media.app.includes('you') || this.media.app.includes('tube')) {
        this.drawYouTubeIcon(ctx, x, 0);
      } else {
        this.drawMusicNoteIcon(ctx, x, 0);
      }
      textX = x + 10;
    }

    ctx.font = '6px monospace';
    ctx.fillText(this.media.playing ? "PLAYING" : "PAUSED", textX, 7);
    ctx.textAlign = 'right';
    ctx.fillText(APP_STATE.power ? `${Math.round(APP_STATE.brightness / 2.55)}%` : "OFF", x + w, 7);
    ctx.textAlign = 'left';

    // Title (Compact & sharp font)
    ctx.font = 'bold 8px monospace';
    const titleWidth = ctx.measureText(this.media.title).width;
    ctx.save();
    ctx.beginPath();
    ctx.rect(x, 9, w, 11);
    ctx.clip();
    if (titleWidth > w) {
      const scrollPos = (this.scrollOffset % (titleWidth + 16));
      ctx.fillText(this.media.title, x - scrollPos, 18);
    } else {
      ctx.fillText(this.media.title, x, 18);
    }
    ctx.restore();

    // Artist (Compact sub-line)
    ctx.font = '6px monospace';
    let artistStr = this.media.artist || "Unknown Artist";
    if (ctx.measureText(artistStr).width > w) {
      while (artistStr.length > 3 && ctx.measureText(artistStr + "..").width > w) {
        artistStr = artistStr.slice(0, -1);
      }
      artistStr += "..";
    }
    ctx.fillText(artistStr, x, 26);

    // Progress Bar (Sleek modern 2px track)
    if (showProg) {
      ctx.fillStyle = 'rgba(0, 242, 254, 0.3)';
      ctx.fillRect(x, 29, w, 2);
      ctx.fillStyle = '#00f2fe';
      const dur = this.media.dur > 0 ? this.media.dur : 240;
      const pos = Math.min(this.media.pos, dur);
      const barW = Math.max(1, Math.round((w * pos) / dur));
      ctx.fillRect(x, 28, barW, 3);

      ctx.font = '6px monospace';
      const timeStr = `${this.formatTime(pos)}/${this.formatTime(dur)}`;
      ctx.fillText(timeStr, x, 37);
    }

    // Rich Flowing Sine Waveform Oscilloscope (y = 40..63 — 24px height!)
    if (vis === 1) {
      const centerY = 51;
      const amp = this.media.playing ? 9.0 : 1.0;

      // Subtle dashed baseline
      ctx.fillStyle = 'rgba(0, 242, 254, 0.25)';
      for (let bx = x; bx < x + w; bx += 4) {
        ctx.fillRect(bx, centerY, 1, 1);
      }

      // Smooth Continuous Waveform
      ctx.strokeStyle = '#00f2fe';
      ctx.lineWidth = 1.2;
      ctx.beginPath();
      for (let px = 0; px <= w; px++) {
        const w1 = Math.sin((px * 0.26) + this.animWave);
        const w2 = Math.sin((px * 0.12) - (this.animWave * 1.3)) * 0.45;
        const wy = centerY + (w1 + w2) * amp;
        const clampedY = Math.max(40, Math.min(63, wy));
        if (px === 0) ctx.moveTo(x + px, clampedY);
        else ctx.lineTo(x + px, clampedY);
      }
      ctx.stroke();
    } else if (vis === 0) {
      // Dynamic Equalizer Bars
      const numBars = Math.floor(w / 4);
      for (let b = 0; b < numBars; b++) {
        const bx = x + b * 4;
        const h = this.media.playing
          ? Math.max(2, Math.min(22, Math.round(Math.abs(Math.sin(b * 0.45 + this.animWave) * 18) + 2)))
          : 2;
        ctx.fillRect(bx, 63 - h, 3, h);
      }
    } else if (vis === 2) {
      // Floating Peak Dots
      const numDots = Math.floor(w / 4);
      for (let d = 0; d < numDots; d++) {
        const dx = x + d * 4;
        const h = this.media.playing
          ? Math.max(2, Math.min(20, Math.round(Math.abs(Math.sin(d * 0.5 + this.animWave * 1.2) * 16) + 2)))
          : 2;
        ctx.fillRect(dx, 63 - h, 2, 2);
      }
    }
  }

  drawFullWidthMusic(ctx, x, w, showIcon, showProg, vis) {
    ctx.textAlign = 'left';
    ctx.fillStyle = '#00f2fe';

    // Top Header
    let tx = x;
    if (showIcon) {
      this.drawSpotifyIcon(ctx, x, 0);
      tx = x + 11;
    }
    ctx.font = '6px monospace';
    ctx.fillText(this.media.playing ? "NOW PLAYING" : "PAUSED", tx, 7);
    ctx.textAlign = 'right';
    ctx.fillText(`LIGHT: ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : 'OFF'}`, 126, 7);
    ctx.textAlign = 'left';
    ctx.fillRect(0, 9, 128, 1);

    // Title (Large clean font)
    ctx.font = 'bold 10px monospace';
    const titleWidth = ctx.measureText(this.media.title).width;
    ctx.save();
    ctx.beginPath();
    ctx.rect(x, 11, w, 14);
    ctx.clip();
    if (titleWidth > w) {
      const scrollPos = (this.scrollOffset % (titleWidth + 24));
      ctx.fillText(this.media.title, x - scrollPos, 22);
    } else {
      ctx.fillText(this.media.title, x, 22);
    }
    ctx.restore();

    // Artist
    ctx.font = '6px monospace';
    ctx.fillText("ARTIST: " + (this.media.artist || "Unknown"), x, 30);

    // Full Width Progress Bar (2px sleek line)
    if (showProg) {
      ctx.fillStyle = 'rgba(0, 242, 254, 0.3)';
      ctx.fillRect(x, 34, w, 2);
      ctx.fillStyle = '#00f2fe';
      const dur = this.media.dur > 0 ? this.media.dur : 240;
      const pos = Math.min(this.media.pos, dur);
      const barW = Math.max(1, Math.round((w * pos) / dur));
      ctx.fillRect(x, 33, barW, 3);

      ctx.font = '6px monospace';
      ctx.fillText(`${this.formatTime(pos)} / ${this.formatTime(dur)}`, x, 42);
    }

    // Full Width Oscilloscope Waveform (y = 44..63)
    if (vis === 1) {
      const centerY = 53;
      const amp = this.media.playing ? 9.0 : 1.0;
      ctx.fillStyle = 'rgba(0, 242, 254, 0.25)';
      for (let bx = 0; bx < 128; bx += 4) ctx.fillRect(bx, centerY, 1, 1);

      ctx.strokeStyle = '#00f2fe';
      ctx.lineWidth = 1.2;
      ctx.beginPath();
      for (let px = 0; px <= 128; px++) {
        const w1 = Math.sin((px * 0.18) + this.animWave);
        const w2 = Math.sin((px * 0.08) - (this.animWave * 1.2)) * 0.45;
        const wy = centerY + (w1 + w2) * amp;
        const clampedY = Math.max(44, Math.min(63, wy));
        if (px === 0) ctx.moveTo(px, clampedY);
        else ctx.lineTo(px, clampedY);
      }
      ctx.stroke();
    } else if (vis === 0) {
      for (let bx = 0; bx < 128; bx += 4) {
        const h = this.media.playing
          ? Math.max(2, Math.min(18, Math.round(Math.abs(Math.sin(bx * 0.22 + this.animWave) * 16) + 2)))
          : 2;
        ctx.fillRect(bx, 63 - h, 3, h);
      }
    } else if (vis === 2) {
      for (let dx = 0; dx < 128; dx += 4) {
        const h = this.media.playing
          ? Math.max(2, Math.min(18, Math.round(Math.abs(Math.sin(dx * 0.25 + this.animWave * 1.3) * 16) + 2)))
          : 2;
        ctx.fillRect(dx, 63 - h, 2, 2);
      }
    }
  }

  renderClockTelemetryHUD(ctx) {
    switch (this.state.face) {
      case 1:
        this.renderWatchFaceChronos(ctx);
        break;
      case 2:
        this.renderWatchFaceBauhaus(ctx);
        break;
      case 3:
        this.renderWatchFaceCyberHUD(ctx);
        break;
      case 4:
        this.renderWatchFaceNeoHorizon(ctx);
        break;
      case 5:
        this.renderWatchFaceAviator(ctx);
        break;
      case 6:
        this.renderWatchFaceNeoTokyo(ctx);
        break;
      case 7:
        this.renderWatchFaceZenMinimal(ctx);
        break;
      case 0:
      default:
        this.renderWatchFaceStudio(ctx);
        break;
    }
  }

  getClockTimeComponents() {
    const now = new Date();
    const hr = now.getHours();
    const mn = now.getMinutes();
    const sc = now.getSeconds();
    const days = ["SUN", "MON", "TUE", "WED", "THU", "FRI", "SAT"];
    const months = ["JAN", "FEB", "MAR", "APR", "MAY", "JUN", "JUL", "AUG", "SEP", "OCT", "NOV", "DEC"];
    const dayStr = days[now.getDay()];
    const monStr = months[now.getMonth()];
    const dateNum = String(now.getDate()).padStart(2, '0');
    const hrStr = String(hr).padStart(2, '0');
    const mnStr = String(mn).padStart(2, '0');
    const scStr = String(sc).padStart(2, '0');
    return {
      hr, mn, sc,
      timeStr: `${hrStr}:${mnStr}`,
      secStr: scStr,
      fullTimeStr: `${hrStr}:${mnStr}:${scStr}`,
      dateStr: `${dayStr}, ${dateNum} ${monStr}`,
      dayStr,
      monStr,
      fullDateStr: `${dateNum}.${String(now.getMonth() + 1).padStart(2, '0')}.${now.getFullYear()}`
    };
  }

  renderWatchFaceStudio(ctx) {
    const t = this.getClockTimeComponents();
    ctx.textAlign = 'left';
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // Top status bar
    ctx.font = '6px monospace';
    ctx.fillText("WIFI 94%", 2, 7);
    ctx.textAlign = 'right';
    ctx.fillText(`DESK: ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : 'OFF'}`, 126, 7);
    ctx.fillRect(0, 8, 128, 1);

    // Large Condensed Modern Numerals
    ctx.font = 'bold 22px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(t.timeStr, 54, 34);

    // Superscript seconds
    ctx.font = 'bold 9px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(t.secStr, 92, 23);
    ctx.beginPath();
    ctx.arc(98, 30, 2, 0, Math.PI * 2);
    ctx.fill();

    // 60-Second Timeline Track
    ctx.fillRect(16, 42, 96, 1);
    const secFill = (t.sc * 96) / 60;
    if (secFill > 0) ctx.fillRect(16, 41, secFill, 3);
    ctx.beginPath();
    ctx.arc(16 + secFill, 42, 2, 0, Math.PI * 2);
    ctx.fill();

    // Date
    ctx.font = 'bold 8px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(t.dateStr, 64, 55);

    // Telemetry footer
    ctx.font = '6px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(`${this.telemetry.temp}°C`, 2, 63);
    ctx.textAlign = 'right';
    ctx.fillText(this.telemetry.uptime, 126, 63);
  }

  renderWatchFaceChronos(ctx) {
    const t = this.getClockTimeComponents();
    const cx = 31, cy = 31, r = 28;
    ctx.textAlign = 'left';
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // Dial ring
    ctx.beginPath();
    ctx.arc(cx, cy, r, 0, Math.PI * 2);
    ctx.stroke();

    // 12 ticks
    ctx.fillRect(cx - 0.5, cy - r + 2, 1, 3);
    ctx.fillRect(cx - 0.5, cy + r - 5, 1, 3);
    ctx.fillRect(cx + r - 5, cy - 0.5, 3, 1);
    ctx.fillRect(cx - r + 2, cy - 0.5, 3, 1);

    // Hour hand
    const hAngle = (t.hr % 12 + t.mn / 60) * 30 * (Math.PI / 180) - Math.PI / 2;
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(hAngle) * 14, cy + Math.sin(hAngle) * 14);
    ctx.stroke();

    // Minute hand
    const mAngle = (t.mn + t.sc / 60) * 6 * (Math.PI / 180) - Math.PI / 2;
    ctx.lineWidth = 1.2;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(mAngle) * 22, cy + Math.sin(mAngle) * 22);
    ctx.stroke();

    // Second pip
    const sAngle = t.sc * 6 * (Math.PI / 180) - Math.PI / 2;
    ctx.beginPath();
    ctx.arc(cx + Math.cos(sAngle) * 23, cy + Math.sin(sAngle) * 23, 2, 0, Math.PI * 2);
    ctx.fill();

    // Center pivot
    ctx.beginPath();
    ctx.arc(cx, cy, 2, 0, Math.PI * 2);
    ctx.fill();

    // Dashed divider
    for (let y = 2; y < 62; y += 3) ctx.fillRect(64, y, 1, 1);

    // Right digital stack
    ctx.fillRect(68, 4, 56, 12);
    ctx.fillStyle = '#010409';
    ctx.font = 'bold 8px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(`${t.dayStr} ${t.secStr}`, 96, 13);

    ctx.fillStyle = '#00f2fe';
    ctx.font = 'bold 14px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(t.timeStr, 69, 32);

    ctx.font = '8px monospace';
    ctx.fillText(`:${t.secStr} ${t.monStr}`, 69, 44);
    ctx.fillRect(68, 48, 56, 1);

    ctx.font = '6px monospace';
    ctx.fillText(`TMP ${this.telemetry.temp}°C`, 69, 56);
    ctx.fillText(`DESK ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : 'OFF'}`, 69, 63);
  }

  renderWatchFaceBauhaus(ctx) {
    const t = this.getClockTimeComponents();
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // Left giant numerals
    ctx.font = 'bold 22px monospace';
    ctx.textAlign = 'left';
    const hrStr = String(t.hr).padStart(2, '0');
    const mnStr = String(t.mn).padStart(2, '0');
    ctx.fillText(hrStr, 4, 26);
    ctx.fillText(mnStr, 4, 56);

    // Vertical rule
    ctx.fillRect(48, 3, 2, 58);

    // Inverted day badge
    ctx.fillRect(54, 4, 70, 13);
    ctx.fillStyle = '#010409';
    ctx.font = 'bold 8px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(`• ${t.dayStr} •`, 89, 14);

    ctx.fillStyle = '#00f2fe';
    ctx.font = 'bold 9px monospace';
    ctx.fillText(t.fullDateStr, 89, 29);

    // Seconds bar
    ctx.strokeRect(54, 35, 70, 7);
    const sW = (t.sc * 66) / 60;
    if (sW > 0) ctx.fillRect(56, 37, sW, 3);

    ctx.font = '6px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(`SECOND ${t.secStr}/60`, 54, 51);
    ctx.fillText(`LIGHT ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : 'OFF'}`, 54, 61);
    ctx.textAlign = 'right';
    ctx.fillText(`${this.telemetry.temp}°C`, 124, 61);
  }

  renderWatchFaceCyberHUD(ctx) {
    const t = this.getClockTimeComponents();
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // 4 tactical brackets
    ctx.fillRect(0, 0, 8, 1);
    ctx.fillRect(0, 0, 1, 8);
    ctx.fillRect(120, 0, 8, 1);
    ctx.fillRect(127, 0, 1, 8);
    ctx.fillRect(0, 63, 8, 1);
    ctx.fillRect(0, 56, 1, 8);
    ctx.fillRect(120, 63, 8, 1);
    ctx.fillRect(127, 56, 1, 8);

    // Header
    ctx.font = '6px monospace';
    ctx.textAlign = 'left';
    ctx.fillText("SYS:ONLINE", 12, 6);
    ctx.textAlign = 'right';
    ctx.fillText("WIFI:94%", 116, 6);

    // Center framed viewport
    ctx.strokeRect(10, 10, 108, 28);
    ctx.strokeRect(12, 12, 104, 24);

    ctx.font = 'bold 13px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(t.fullTimeStr, 64, 28);

    // Dual meters
    ctx.font = '6px monospace';
    ctx.textAlign = 'left';
    ctx.fillText("RAM", 10, 45);
    ctx.strokeRect(28, 41, 40, 5);
    ctx.fillRect(29, 42, 28, 3);

    ctx.fillText("TMP", 72, 45);
    ctx.strokeRect(90, 41, 28, 5);
    ctx.fillRect(91, 42, 18, 3);

    ctx.fillRect(10, 50, 108, 1);
    ctx.fillText(t.dateStr, 12, 59);
    ctx.textAlign = 'right';
    ctx.fillText(`LED: ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : 'OFF'}`, 116, 59);
  }

  renderWatchFaceNeoHorizon(ctx) {
    const t = this.getClockTimeComponents();
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // Top Status Bar: Day Badge + Full Date + Lighting
    ctx.fillRect(2, 1, 30, 9);
    ctx.fillStyle = '#010409';
    ctx.font = 'bold 7px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(t.dayStr, 17, 8);
    ctx.fillStyle = '#00f2fe';

    ctx.font = '7px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(t.fullDateStr, 36, 8);

    ctx.textAlign = 'right';
    ctx.fillText(`LED ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : 'OFF'}`, 126, 8);

    // Horizon line
    ctx.fillRect(2, 11, 124, 1);

    // Center Big Numerals
    ctx.font = 'bold 22px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(t.timeStr, 4, 34);

    // Stacked Seconds & 24H Indicator
    const rightX = 82;
    ctx.font = 'bold 10px monospace';
    ctx.fillText(t.secStr, rightX, 24);
    ctx.beginPath();
    ctx.arc(rightX + 18, 21, 2, 0, Math.PI * 2);
    ctx.fill();

    ctx.strokeRect(rightX, 27, 26, 9);
    ctx.font = '6px monospace';
    ctx.fillText("24HR", rightX + 4, 34);

    // 24-Hour Diurnal Progress Horizon
    const dayProgress = (t.hr * 3600 + t.mn * 60 + t.sc) / 86400;
    const barW = 120;
    const progFill = Math.min(barW, Math.max(0, Math.round(dayProgress * barW)));

    ctx.strokeRect(4, 42, barW, 6);
    if (progFill > 0) ctx.fillRect(4, 42, progFill, 6);
    ctx.beginPath();
    ctx.arc(4 + progFill, 45, 2, 0, Math.PI * 2);
    ctx.fill();

    // Milestones (Dawn, Noon, Dusk)
    ctx.fillRect(4 + Math.round((barW * 6) / 24), 48, 1, 2);
    ctx.fillRect(4 + Math.round((barW * 12) / 24), 48, 1, 3);
    ctx.fillRect(4 + Math.round((barW * 18) / 24), 48, 1, 2);

    // Bottom Telemetry
    ctx.font = '6px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(`CHIP ${this.telemetry.temp}°C`, 4, 60);
    ctx.textAlign = 'center';
    ctx.fillText(`DAY ${Math.round(dayProgress * 100)}%`, 64, 60);
    ctx.textAlign = 'right';
    ctx.fillText(`WIFI 94%`, 126, 60);
  }

  renderWatchFaceAviator(ctx) {
    const t = this.getClockTimeComponents();
    const cx = 31, cy = 31, r = 28;
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // Outer & Inner dial rings
    ctx.beginPath();
    ctx.arc(cx, cy, r, 0, Math.PI * 2);
    ctx.stroke();
    ctx.beginPath();
    ctx.arc(cx, cy, 20, 0, Math.PI * 2);
    ctx.stroke();

    // 12 o'clock Aviator Triangle
    ctx.beginPath();
    ctx.moveTo(cx, cy - r + 2);
    ctx.lineTo(cx - 3, cy - r + 7);
    ctx.lineTo(cx + 3, cy - r + 7);
    ctx.closePath();
    ctx.fill();
    ctx.fillRect(cx - 5, cy - r + 4, 1, 1);
    ctx.fillRect(cx + 4, cy - r + 4, 1, 1);

    // Cardinal ticks at 3, 6, 9
    ctx.fillRect(cx + r - 5, cy - 0.5, 4, 1);
    ctx.fillRect(cx - r + 1, cy - 0.5, 4, 1);
    ctx.fillRect(cx - 0.5, cy + r - 5, 1, 4);

    // Hour hand
    const hAngle = (t.hr % 12 + t.mn / 60) * 30 * (Math.PI / 180) - Math.PI / 2;
    ctx.lineWidth = 2;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(hAngle) * 13, cy + Math.sin(hAngle) * 13);
    ctx.stroke();

    // Minute hand
    const mAngle = (t.mn + t.sc / 60) * 6 * (Math.PI / 180) - Math.PI / 2;
    ctx.lineWidth = 1.2;
    ctx.beginPath();
    ctx.moveTo(cx, cy);
    ctx.lineTo(cx + Math.cos(mAngle) * 22, cy + Math.sin(mAngle) * 22);
    ctx.stroke();

    // Sweeping second hand with tail
    const sAngle = t.sc * 6 * (Math.PI / 180) - Math.PI / 2;
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(cx - Math.cos(sAngle) * 6, cy - Math.sin(sAngle) * 6);
    ctx.lineTo(cx + Math.cos(sAngle) * 24, cy + Math.sin(sAngle) * 24);
    ctx.stroke();
    ctx.beginPath();
    ctx.arc(cx + Math.cos(sAngle) * 24, cy + Math.sin(sAngle) * 24, 1.5, 0, Math.PI * 2);
    ctx.fill();
    ctx.beginPath();
    ctx.arc(cx, cy, 2, 0, Math.PI * 2);
    ctx.fill();

    // Crosshair border line at x = 63
    for (let y = 0; y < 64; y += 4) {
      ctx.fillRect(63, y, 1, 2);
    }

    // Right Side HUD Stack (x = 66..127)
    ctx.fillRect(66, 2, 60, 11);
    ctx.fillStyle = '#010409';
    ctx.font = 'bold 8px monospace';
    ctx.textAlign = 'center';
    ctx.fillText(`${t.dayStr} ${t.secStr}`, 96, 10);
    ctx.fillStyle = '#00f2fe';

    // Big Chrono Digits "HH:MM:SS"
    ctx.font = 'bold 12px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(t.fullTimeStr, 67, 25);

    ctx.fillRect(66, 29, 60, 1);

    ctx.font = '6px monospace';
    ctx.fillText(`CHIP-ALT ${this.telemetry.temp}°C`, 67, 38);
    ctx.fillText(`LUX ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : '0%'}`, 67, 47);

    // 3-Bar Signal Staircase
    ctx.fillRect(116, 45, 2, 2);
    ctx.fillRect(120, 43, 2, 4);
    ctx.fillRect(124, 41, 2, 6);

    ctx.fillRect(66, 51, 60, 1);
    ctx.fillText(`UP ${this.telemetry.uptime}`, 67, 60);
  }

  renderWatchFaceNeoTokyo(ctx) {
    const t = this.getClockTimeComponents();
    ctx.fillStyle = '#00f2fe';
    ctx.strokeStyle = '#00f2fe';

    // Chamfered Bezel
    ctx.beginPath();
    ctx.moveTo(3, 0); ctx.lineTo(124, 0); ctx.lineTo(127, 3);
    ctx.lineTo(127, 60); ctx.lineTo(124, 63); ctx.lineTo(3, 63);
    ctx.lineTo(0, 60); ctx.lineTo(0, 3); ctx.closePath();
    ctx.stroke();

    // Top Bar: TOKYO // 01 + 10-Tick Decade Seconds
    ctx.fillRect(5, 3, 44, 8);
    ctx.fillStyle = '#010409';
    ctx.font = 'bold 6px monospace';
    ctx.textAlign = 'left';
    ctx.fillText("TOKYO // 01", 8, 9);
    ctx.fillStyle = '#00f2fe';

    const pulse = t.sc % 10;
    for (let b = 0; b < 10; b++) {
      const bx = 56 + b * 6;
      if (b <= pulse) {
        ctx.fillRect(bx, 4, 4, 6);
      } else {
        ctx.strokeRect(bx, 4, 4, 6);
      }
    }

    ctx.fillRect(4, 13, 120, 1);

    // Main Digital Numerals
    ctx.font = 'bold 22px monospace';
    ctx.textAlign = 'left';
    ctx.fillText(t.timeStr, 6, 38);

    // Micro Seconds Box & Calendar Matrix
    const secBoxX = 86;
    ctx.strokeRect(secBoxX, 16, 36, 17);
    ctx.font = 'bold 10px monospace';
    ctx.fillText(t.secStr, secBoxX + 5, 29);
    ctx.beginPath();
    ctx.arc(secBoxX + 26, 24, 2, 0, Math.PI * 2);
    ctx.fill();

    ctx.font = '7px monospace';
    ctx.fillText(`${t.dayStr} ${t.secStr}`, secBoxX, 42);

    // Bottom Status Ribbon
    ctx.fillRect(4, 46, 120, 1);
    ctx.font = '6px monospace';
    ctx.fillText("SYS.OK", 6, 54);
    ctx.fillText("HEAP 94K", 44, 54);
    ctx.fillText(`TMP ${this.telemetry.temp}°C`, 86, 54);

    ctx.fillText(`DESK: ${APP_STATE.power ? Math.round(APP_STATE.brightness / 2.55) + '%' : 'OFF'}`, 6, 61);
    ctx.textAlign = 'right';
    ctx.fillText(t.fullDateStr, 122, 61);
  }

  renderWatchFaceZenMinimal(ctx) {
    const t = this.getClockTimeComponents();
    ctx.textAlign = 'center';
    ctx.fillStyle = '#ffffff';

    // Top Minimal Header: Centered date with subtle bullets
    ctx.font = '8px monospace';
    ctx.fillText(`${t.dayStr}  ·  ${t.dateNum} ${t.monStr}`, 64, 11);

    // Hairline subtle divider
    ctx.fillRect(36, 14, 56, 1);

    // Large Elegant Centered Time
    ctx.font = 'bold 24px monospace';
    ctx.fillText(t.timeStr, 64, 42);

    // Breathing second beacon
    const tw = ctx.measureText(t.timeStr).width;
    const dotX = 64 + (tw / 2) + 6;
    if (t.second % 2 === 0) {
      ctx.beginPath();
      ctx.arc(dotX, 34, 2.5, 0, Math.PI * 2);
      ctx.fill();
    } else {
      ctx.beginPath();
      ctx.arc(dotX, 34, 2.5, 0, Math.PI * 2);
      ctx.strokeStyle = '#ffffff';
      ctx.lineWidth = 1;
      ctx.stroke();
    }

    // Bottom Zen Telemetry
    ctx.font = '6px monospace';
    const temp = this.telemetry?.temp || 24;
    const desk = APP_STATE.power ? `${Math.round(APP_STATE.brightness / 2.55)}%` : 'OFF';
    ctx.fillText(`${temp}°C   ·   ${desk}   ·   ${t.secStr}s`, 64, 58);
  }

  renderFullSpectrumHUD(ctx) {
    ctx.textAlign = 'left';
    ctx.fillStyle = '#00f2fe';
    ctx.font = '6px monospace';
    ctx.fillText("128-PX FULL SPECTRUM AUDIO ANALYZER", 2, 7);
    ctx.textAlign = 'right';
    ctx.fillText(this.media.playing ? "[ACTIVE]" : "[IDLE]", 126, 7);
    ctx.textAlign = 'left';
    ctx.fillRect(0, 9, 128, 1);

    // 32-Band Equalizer across full 128px
    const startY = 62;
    for (let i = 0; i < 32; i++) {
      const bx = i * 4;
      let h = 2;
      if (this.media.playing) {
        const f1 = Math.sin(i * 0.35 + this.animWave) * 16;
        const f2 = Math.cos(i * 0.18 - this.animWave * 1.4) * 10;
        const f3 = Math.sin(i * 0.62 + this.animWave * 0.8) * 8;
        h = Math.max(2, Math.min(48, Math.round(Math.abs(f1 + f2 + f3) + 2)));
      }
      this.peakBars[i] = h;

      // Draw Bar (3px wide)
      ctx.fillRect(bx, startY - h, 3, h);

      // Draw Floating Peak Dot (3px wide, 1px high)
      const peakY = Math.round(this.peakHold[i]);
      if (peakY > 3) {
        ctx.fillRect(bx, startY - peakY - 2, 3, 1);
      }
    }
  }

  renderAmbientMirrorHUD(ctx) {
    ctx.textAlign = 'left';
    ctx.fillStyle = '#00f2fe';
    ctx.font = '6px monospace';
    ctx.fillText("DESK LIGHTING AMBIENT MIRROR", 2, 7);
    ctx.fillRect(0, 9, 128, 1);

    // FX Name
    const effNames = ["Solid Glow", "Rainbow Flow", "Cyber Breathe", "Color Chase", "Fire Flicker", "Party Strobe"];
    const activeFxName = APP_STATE.effectsList[APP_STATE.currentFx] || effNames[APP_STATE.currentFx % effNames.length] || "Dynamic FX";
    ctx.font = 'bold 9px monospace';
    ctx.fillText(`FX: ${activeFxName}`, 4, 21);

    // 59-LED Strip Simulated Lightbar
    ctx.strokeStyle = '#00f2fe';
    ctx.strokeRect(2, 26, 124, 9);
    if (APP_STATE.power && APP_STATE.brightness > 5) {
      for (let l = 0; l < 59; l += 2) {
        const px = 4 + l * 2;
        if (px < 122) {
          ctx.fillRect(px, 28, 2, 5);
        }
      }
    }

    // RGB & Hex
    ctx.font = '6px monospace';
    const c = APP_STATE.colors[0] || [255, 0, 85];
    ctx.fillText(`RGB: (${c[0]},${c[1]},${c[2]})`, 4, 44);
    const hex = `#${((1 << 24) + (c[0] << 16) + (c[1] << 8) + c[2]).toString(16).slice(1).toUpperCase()}`;
    ctx.textAlign = 'right';
    ctx.fillText(hex, 124, 44);
    ctx.textAlign = 'left';

    // Brightness Gauge Bar
    ctx.strokeStyle = '#00f2fe';
    ctx.strokeRect(4, 52, 85, 6);
    const bW = APP_STATE.power ? Math.round((83 * APP_STATE.brightness) / 255) : 0;
    if (bW > 0) ctx.fillRect(5, 53, bW, 4);

    ctx.fillText(APP_STATE.power ? `${Math.round((APP_STATE.brightness / 255) * 100)}%` : "OFF", 94, 58);
  }

  renderCustomBannerHUD(ctx) {
    ctx.strokeStyle = '#00f2fe';
    ctx.strokeRect(0, 0, 128, 64);
    ctx.strokeRect(2, 2, 124, 60);

    // Cyberpunk Corner Markers
    ctx.fillStyle = '#00f2fe';
    ctx.fillRect(0, 0, 5, 5);
    ctx.fillRect(123, 0, 5, 5);
    ctx.fillRect(0, 59, 5, 5);
    ctx.fillRect(123, 59, 5, 5);

    // Tech Labels
    ctx.font = '6px monospace';
    ctx.textAlign = 'center';
    ctx.fillText("★ LUMIOS HUD ★", 64, 9);
    ctx.fillText("• DESK STUDIO •", 64, 58);

    // Center Marquee Text
    ctx.font = 'bold 10px monospace';
    const bannerText = this.state.text || "LumiOS Smart Desk";
    const msgW = ctx.measureText(bannerText).width;

    if (msgW <= 112) {
      ctx.fillText(bannerText, 64, 36);
    } else {
      ctx.save();
      ctx.beginPath();
      ctx.rect(5, 14, 118, 36);
      ctx.clip();
      ctx.textAlign = 'left';
      ctx.fillText(bannerText, 6 - Math.round(this.bannerOffset), 36);
      ctx.restore();
    }
  }

  drawSpotifyIcon(ctx, x, y) {
    ctx.fillStyle = '#00f2fe';
    ctx.beginPath();
    ctx.arc(x + 4, y + 4, 4, 0, Math.PI * 2);
    ctx.fill();
    ctx.fillStyle = '#010409';
    ctx.fillRect(x + 2, y + 2, 4, 1);
    ctx.fillRect(x + 2, y + 4, 4, 1);
    ctx.fillRect(x + 3, y + 6, 2, 1);
    ctx.fillStyle = '#00f2fe';
  }

  drawYouTubeIcon(ctx, x, y) {
    ctx.fillStyle = '#00f2fe';
    ctx.fillRect(x, y + 1, 8, 6);
    ctx.fillStyle = '#010409';
    ctx.beginPath();
    ctx.moveTo(x + 3, y + 2);
    ctx.lineTo(x + 6, y + 4);
    ctx.lineTo(x + 3, y + 6);
    ctx.closePath();
    ctx.fill();
    ctx.fillStyle = '#00f2fe';
  }

  drawMusicNoteIcon(ctx, x, y) {
    ctx.fillStyle = '#00f2fe';
    ctx.fillRect(x + 1, y + 1, 6, 1);
    ctx.fillRect(x + 1, y + 1, 1, 5);
    ctx.fillRect(x + 6, y + 1, 1, 5);
    ctx.fillRect(x, y + 5, 2, 2);
    ctx.fillRect(x + 5, y + 5, 2, 2);
  }

  formatTime(sec) {
    if (!sec || isNaN(sec) || sec < 0) return "00:00";
    const m = Math.floor(sec / 60);
    const s = Math.floor(sec % 60);
    return `${m < 10 ? '0' : ''}${m}:${s < 10 ? '0' : ''}${s}`;
  }
}

const oledStudio = new OledStudioManager();


// ====================================================================
// Hardware LED Calibration & Color Order Studio
// ====================================================================
const colorCalibrationStudio = {
  currentOrder: 'GRB',
  calibG: 195,

  init() {
    this.bindEvents();
    this.fetchSettings();
  },

  async fetchSettings() {
    try {
      const res = await fetch(`http://${APP_STATE.ip}/status`, { signal: AbortSignal.timeout(2500) });
      const data = await res.json();
      if (data.order) {
        this.currentOrder = data.order.toUpperCase();
        this.updateOrderUI(this.currentOrder);
      }
      if (data.calib_g !== undefined) {
        this.calibG = data.calib_g;
        this.updateCalibGUI(this.calibG);
      }
    } catch (e) {
      console.warn('Could not fetch hardware calibration status:', e);
    }
  },

  updateOrderUI(order) {
    this.currentOrder = order;
    document.querySelectorAll('#colorOrderSelector .order-pill-btn').forEach(btn => {
      if (btn.dataset.order === order) {
        btn.classList.add('active');
      } else {
        btn.classList.remove('active');
      }
    });
  },

  updateCalibGUI(val) {
    this.calibG = val;
    const slider = document.getElementById('sliderCalibG');
    const label = document.getElementById('calibGValueText');
    if (slider) slider.value = val;
    if (label) {
      const pct = Math.round((val / 255) * 100);
      if (val >= 250) {
        label.textContent = `${pct}% (Raw 1:1 Unfiltered)`;
      } else if (val <= 165) {
        label.textContent = `${pct}% (Warm Candle 3200K)`;
      } else {
        label.textContent = `${pct}% (Anti-Green SMD5050)`;
      }
    }

    document.querySelectorAll('.wb-presets-row button').forEach(btn => {
      const s = parseInt(btn.dataset.scale, 10);
      if (Math.abs(s - val) <= 5) {
        btn.classList.add('active');
      } else {
        btn.classList.remove('active');
      }
    });
  },

  bindEvents() {
    // 1. Color Order Buttons
    document.querySelectorAll('#colorOrderSelector .order-pill-btn').forEach(btn => {
      btn.addEventListener('click', async () => {
        const ord = btn.dataset.order;
        this.updateOrderUI(ord);
        try {
          await fetch(`http://${APP_STATE.ip}/set?order=${ord}`);
          showToast(`Color Order set to ${ord}`);
        } catch (e) {
          showToast(`Failed to set color order: ${e.message}`, 2500);
        }
      });
    });

    // 2. Hardware Test Buttons
    const testButtons = [
      { id: 'btnTestRed', r: 255, g: 0, b: 0, name: 'Red' },
      { id: 'btnTestGreen', r: 0, g: 255, b: 0, name: 'Green' },
      { id: 'btnTestBlue', r: 0, g: 0, b: 255, name: 'Blue' },
      { id: 'btnTestWhite', r: 255, g: 255, b: 255, name: 'White' }
    ];

    testButtons.forEach(t => {
      document.getElementById(t.id)?.addEventListener('click', async () => {
        try {
          await fetch(`http://${APP_STATE.ip}/set?r=${t.r}&g=${t.g}&b=${t.b}&fx=0`);
          APP_STATE.power = true;
          updatePowerUI(true);
          showToast(`Testing ${t.name}: LED strip should be ${t.name}!`);
        } catch (e) {
          showToast(`Test error: ${e.message}`);
        }
      });
    });

    // 3. Green Balance Slider
    const sliderG = document.getElementById('sliderCalibG');
    if (sliderG) {
      sliderG.addEventListener('input', (e) => {
        const val = parseInt(e.target.value, 10);
        this.updateCalibGUI(val);
      });
      sliderG.addEventListener('change', async (e) => {
        const val = parseInt(e.target.value, 10);
        try {
          await fetch(`http://${APP_STATE.ip}/set?calib_g=${val}`);
          showToast(`Green Balance: ${Math.round((val / 255) * 100)}%`);
        } catch (e) {
          showToast(`Calibration error: ${e.message}`);
        }
      });
    }

    // 4. White Balance Presets
    document.querySelectorAll('.wb-presets-row button').forEach(btn => {
      btn.addEventListener('click', async () => {
        const scale = parseInt(btn.dataset.scale, 10);
        this.updateCalibGUI(scale);
        try {
          await fetch(`http://${APP_STATE.ip}/set?calib_g=${scale}`);
          showToast(`Anti-Green Filter: ${btn.textContent.trim()}`);
        } catch (e) {
          showToast(`Preset error: ${e.message}`);
        }
      });
    });
  }
};


/* ====================================================================
   LumiOS Sensor Hub & IoT Device Configurator (MVP-v2)
   Hardware Profiling, Dynamic Self-Optimization, Ultrasonic Radar, Air-Fader & Servo
   Dynamic GPIO Pin Customization & Remapping Engine
   ==================================================================== */

const PIN_MAP = [
  { id: 'pinInputLed', key: 'led', name: 'WS2812B Data', default: 1 },
  { id: 'pinInputTrig', key: 'trig', name: 'HC-SR04 Trig', default: 2 },
  { id: 'pinInputEcho', key: 'echo', name: 'HC-SR04 Echo', default: 3 },
  { id: 'pinInputBtnL', key: 'btn_l', name: 'Nav Left', default: 4 },
  { id: 'pinInputBtnR', key: 'btn_r', name: 'Nav Right', default: 5 },
  { id: 'pinInputBtnSel', key: 'btn_sel', name: 'Nav Select', default: 7 },
  { id: 'pinInputBtnBle', key: 'btn_ble', name: 'BLE Mode Switch', default: 9 },
  { id: 'pinInputTouch', key: 'touch', name: 'Touch Key', default: 13 },
  { id: 'pinInputServo', key: 'servo', name: 'Servo PWM', default: 12 },
  { id: 'pinInputSnd', key: 'snd', name: 'Piezo Speaker', default: 14 },
  { id: 'pinInputSda', key: 'sda', name: 'OLED SDA', default: 8 },
  { id: 'pinInputScl', key: 'scl', name: 'OLED SCL', default: 6 },
  { id: 'pinInputRgb', key: 'rgb', name: 'Onboard RGB LED', default: 48 }
];

class SensorStudio {
  constructor() {
    this.pollTimer = null;
    this.lastData = null;
    this.isDraggingServo = false;
    this.isDraggingPresDist = false;
    this.isDraggingRgbBri = false;
    this.selectedNavButtons = 3;
    this.userEditingPins = false;
  }

  init() {
    this.bindEvents();
    this.startPolling();
  }

  startPolling() {
    if (this.pollTimer) clearInterval(this.pollTimer);
    this.fetchStatus();
    this.pollTimer = setInterval(() => {
      // Avoid competing HTTP requests during high-frequency Ambilight streaming
      if (window._movieSync?.active || window._musicSync?.active) return;
      this.fetchStatus();
    }, 2000);
  }

  async fetchStatus() {
    try {
      const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
      const res = await fetch(`http://${targetIp}/status`, { signal: AbortSignal.timeout(2000) });
      if (!res.ok) return;
      const data = await res.json();
      this.lastData = data;
      this.updateUI(data);
    } catch (e) {
      // Quiet fail if device offline
    }
  }

  updateUI(data) {
    // 1. Sonar Distance & Target Tracking
    const distEl = document.getElementById('sonarDistVal');
    const distBar = document.getElementById('sonarDistBar');
    const targetBadge = document.getElementById('sonarTargetBadge');

    if (distEl) {
      if (!data.dist_cm || data.dist_cm > 250) {
        distEl.textContent = 'Out of Range (-- cm)';
      } else {
        distEl.textContent = `${data.dist_cm.toFixed(1)} cm`;
      }
    }
    if (distBar) {
      const pct = Math.max(0, Math.min(100, ((data.dist_cm || 0) / 100) * 100));
      distBar.style.width = `${pct}%`;
    }

    if (targetBadge) {
      if (data.dist_cm && data.dist_cm <= 25) {
        targetBadge.textContent = '✋ HAND DETECTED (GESTURE)';
        targetBadge.className = 'badge badge-success';
      } else if (data.desk_presence) {
        targetBadge.textContent = '👤 DESK OCCUPIED (ACTIVE)';
        targetBadge.className = 'badge badge-info';
      } else {
        targetBadge.textContent = '💤 DESK EMPTY (ECO SLEEP)';
        targetBadge.className = 'badge badge-warning';
      }
    }

    // Gesture Toggle
    const gestBtn = document.getElementById('btnToggleGestures');
    if (gestBtn) {
      gestBtn.classList.toggle('active', !!data.gesture_on);
      gestBtn.textContent = data.gesture_on ? '👋 Gestures Active' : '👋 Gestures Muted';
    }

    // 2. Touchless Air-Fader & Smart Desk Presence Radar
    document.querySelectorAll('.air-fader-btn').forEach(btn => {
      const m = parseInt(btn.dataset.fader, 10);
      btn.classList.toggle('active', m === data.air_fader);
    });

    const faderDesc = document.getElementById('airFaderDesc');
    if (faderDesc) {
      if (data.air_fader === 1) {
        faderDesc.textContent = '💡 Air-Dimmer Active: Hover hand 5cm–35cm above sonar to smoothly fade LED brightness 5%–100%.';
      } else if (data.air_fader === 2) {
        faderDesc.textContent = '🔊 Air-Volume Active: Hover hand 5cm–35cm above sonar to adjust media volume smoothly via BLE HID.';
      } else {
        faderDesc.textContent = '✋ Gestures Only: Wave hand 3–18cm for Next Track; double-wave for Prev Track; hover >700ms for Play/Pause.';
      }
    }

    const presWakeToggle = document.getElementById('togglePresenceWake');
    if (presWakeToggle) presWakeToggle.checked = !!data.pres_wake;

    const presDistSlider = document.getElementById('sliderPresDist');
    const presDistVal = document.getElementById('presDistVal');
    if (presDistSlider && !this.isDraggingPresDist && data.pres_dist !== undefined) {
      presDistSlider.value = data.pres_dist;
    }
    if (presDistVal && !this.isDraggingPresDist && data.pres_dist !== undefined) {
      presDistVal.textContent = `${data.pres_dist} cm`;
    }

    const presBadge = document.getElementById('presenceStatusBadge');
    if (presBadge) {
      if (data.desk_presence) {
        presBadge.textContent = `PRESENT (<${data.pres_dist || 65}cm)`;
        presBadge.className = 'badge badge-success';
      } else {
        presBadge.textContent = 'AWAY (ECO SLEEP)';
        presBadge.className = 'badge badge-warning';
      }
    }

    // 3. Servo Actuator
    const servoVal = document.getElementById('servoAngleVal');
    const servoSlider = document.getElementById('sliderServoAngle');
    if (servoVal && !this.isDraggingServo) servoVal.textContent = `${data.servo_deg}°`;
    if (servoSlider && !this.isDraggingServo) servoSlider.value = data.servo_deg;

    document.querySelectorAll('.servo-mode-btn').forEach(btn => {
      const m = parseInt(btn.dataset.mode, 10);
      btn.classList.toggle('active', m === data.servo_mode);
    });

    // 4. Modular Services
    this.updateServiceToggle('btnToggleSrvLed', data.srv_led);
    this.updateServiceToggle('btnToggleSrvBle', data.srv_ble);
    this.updateServiceToggle('btnToggleSrvSnd', data.srv_snd);
    this.updateServiceToggle('btnToggleSrvSns', data.srv_sns);
    this.updateServiceToggle('btnToggleSrvSrv', data.srv_srv);
    this.updateServiceToggle('btnToggleSrvRgb', data.srv_rgb);

    // 4b. Onboard Internal RGB LED Controller
    if (data.srv_rgb !== undefined) {
      document.querySelectorAll('.internal-rgb-mode-btn').forEach(btn => {
        const m = parseInt(btn.dataset.mode, 10);
        btn.classList.toggle('active', m === data.rgb_mode);
      });
      const rgbSlider = document.getElementById('sliderInternalRgbBri');
      const rgbVal = document.getElementById('internalRgbBriVal');
      const drawerBriBadge = document.getElementById('drawerRgbBriBadge');
      if (rgbSlider && !this.isDraggingRgbBri && data.rgb_bri !== undefined) {
        rgbSlider.value = data.rgb_bri;
      }
      if (data.rgb_bri !== undefined) {
        const pct = `${Math.round((data.rgb_bri / 255) * 100)}%`;
        if (rgbVal) rgbVal.textContent = pct;
        if (drawerBriBadge) drawerBriBadge.textContent = pct;
      }
      const rgbDot = document.getElementById('internalRgbLiveDot');
      const drawerDot = document.getElementById('drawerRgbLiveDot');
      const islandDot = document.getElementById('islandRgbDot');
      if (data.rgb_r !== undefined) {
        const colStr = `rgb(${data.rgb_r}, ${data.rgb_g}, ${data.rgb_b})`;
        const glowStr = `0 0 12px rgba(${data.rgb_r}, ${data.rgb_g}, ${data.rgb_b}, 0.8)`;
        if (rgbDot) {
          rgbDot.style.backgroundColor = colStr;
          rgbDot.style.boxShadow = glowStr;
        }
        if (drawerDot) {
          drawerDot.style.backgroundColor = colStr;
          drawerDot.style.boxShadow = glowStr;
        }
        if (islandDot) {
          islandDot.style.backgroundColor = colStr;
          islandDot.style.boxShadow = glowStr;
        }
      }

      // Sync custom color picker & swatches
      if (data.rgb_custom_r !== undefined) {
        const r = data.rgb_custom_r.toString(16).padStart(2, '0');
        const g = data.rgb_custom_g.toString(16).padStart(2, '0');
        const b = data.rgb_custom_b.toString(16).padStart(2, '0');
        const hex = `#${r}${g}${b}`.toUpperCase();

        const picker = document.getElementById('pickerInternalRgb');
        const hexInput = document.getElementById('hexInternalRgb');
        const hexLabel = document.getElementById('internalRgbCurrentHex');

        if (picker && picker !== document.activeElement) picker.value = hex;
        if (hexInput && hexInput !== document.activeElement) hexInput.value = hex;
        if (hexLabel) hexLabel.textContent = hex;

        document.querySelectorAll('.internal-rgb-swatch-btn').forEach(btn => {
          btn.classList.toggle('active', btn.dataset.col.toUpperCase() === hex);
        });
      }
    }

    // 4c. Mini Games Arcade
    if (data.hs_snake !== undefined) {
      if (document.getElementById('hsValSnake')) document.getElementById('hsValSnake').textContent = data.hs_snake;
      if (document.getElementById('hsValPong')) document.getElementById('hsValPong').textContent = data.hs_pong;
      if (document.getElementById('hsValInv')) document.getElementById('hsValInv').textContent = data.hs_inv;
      if (document.getElementById('hsValFlap')) document.getElementById('hsValFlap').textContent = data.hs_flap;
      if (document.getElementById('arcadeActiveScore')) document.getElementById('arcadeActiveScore').textContent = data.game_score || 0;
      document.querySelectorAll('.arcade-game-select-btn').forEach(btn => {
        const gid = parseInt(btn.dataset.gameid, 10);
        btn.classList.toggle('active', gid === data.active_game);
      });
    }

    // 4d. BT-HID Diagnostics
    const btConnBadge = document.getElementById('btConnectedBadge');
    if (btConnBadge && data.bt_connected !== undefined) {
      if (data.bt_connected) {
        btConnBadge.textContent = 'CONNECTED';
        btConnBadge.className = 'badge badge-success';
      } else {
        btConnBadge.textContent = 'WAITING FOR HOST';
        btConnBadge.className = 'badge badge-warning';
      }
    }
    const btModeText = document.getElementById('btActiveModeText');
    if (btModeText && data.ble_mode !== undefined) {
      const modes = ['Media Dial (Play/Pause, Vol, Track)', 'Wireless Mouse (Click, Scroll)', 'Keyboard Shortcuts (Ctrl+C, V)'];
      btModeText.textContent = modes[data.ble_mode] || 'Media Dial';
    }

    // 5. Hardware Profile Checkboxes (Self-Optimization)
    if (data.hw && !this.userEditingHw) {
      this.syncCheckbox('hwCheckLeds', data.hw.led);
      this.syncCheckbox('hwCheckSonar', data.hw.sonar);
      this.syncCheckbox('hwCheckServo', data.hw.servo);
      this.syncCheckbox('hwCheckSpeaker', data.hw.snd);
      this.syncCheckbox('hwCheckAudioOut', data.hw.audio);
      this.syncCheckbox('hwCheckTouch', data.hw.touch);
      this.syncCheckbox('hwCheckBleBtn', data.hw.ble_btn);

      if (data.hw.btns !== undefined) {
        this.selectedNavButtons = data.hw.btns;
        document.querySelectorAll('#navButtonsPills .order-pill-btn').forEach(btn => {
          btn.classList.toggle('active', parseInt(btn.dataset.btns, 10) === data.hw.btns);
        });
      }
      this.updateOptimizationSummary(data.hw);
    }

    // 6. Diagnostics
    if (document.getElementById('diagTemp') && data.temp !== undefined) {
      document.getElementById('diagTemp').textContent = `${data.temp.toFixed(1)} °C`;
    }
    if (document.getElementById('diagFreeHeap') && data.free_heap !== undefined) {
      document.getElementById('diagFreeHeap').textContent = `${data.free_heap} KB`;
    }
    if (document.getElementById('diagFreePsram') && data.free_psram !== undefined) {
      document.getElementById('diagFreePsram').textContent = `${data.free_psram} KB`;
    }
    if (document.getElementById('diagUptime') && data.uptime) {
      document.getElementById('diagUptime').textContent = data.uptime;
    }

    // Drawer Hardware Telemetry Mirror
    const drawerTemp = document.getElementById('drawerMcuTemp');
    if (drawerTemp && data.temp !== undefined) {
      drawerTemp.textContent = `${data.temp.toFixed(1)}°C`;
    }
    const drawerRadar = document.getElementById('drawerRadarDist');
    if (drawerRadar) {
      if (!data.dist_cm || data.dist_cm > 250) {
        drawerRadar.textContent = '-- cm';
      } else {
        drawerRadar.textContent = `${data.dist_cm.toFixed(1)} cm`;
      }
    }
    const drawerBle = document.getElementById('drawerBleStatus');
    if (drawerBle) {
      drawerBle.textContent = data.bt_connected ? 'CONNECTED' : (data.bt_active ? 'PAIRING...' : 'DISCONNECTED');
      drawerBle.style.color = data.bt_connected ? '#34d399' : (data.bt_active ? '#fbbf24' : '#ef4444');
    }

    // 7. Dynamic GPIO Pinout
    if (data.pins && !this.userEditingPins) {
      PIN_MAP.forEach(p => {
        const input = document.getElementById(p.id);
        if (input && data.pins[p.key] !== undefined) {
          input.value = data.pins[p.key];
        }
      });
      this.validatePinout();
    }
  }

  validatePinout() {
    const alertBanner = document.getElementById('pinAlertBanner');
    const alertText = document.getElementById('pinAlertText');
    const statusText = document.getElementById('pinStatusText');

    // Reset inline error styles
    PIN_MAP.forEach(p => {
      const el = document.getElementById(p.id);
      if (el) {
        el.style.borderColor = '';
        el.style.background = '';
      }
    });

    const pinUsage = {};
    const conflicts = [];

    PIN_MAP.forEach(p => {
      const el = document.getElementById(p.id);
      if (!el) return;
      const val = parseInt(el.value, 10);
      if (isNaN(val) || val < 0 || val > 48) {
        conflicts.push(`Invalid GPIO ${el.value} for ${p.name}`);
        el.style.borderColor = '#ef4444';
        el.style.background = 'rgba(239, 68, 68, 0.15)';
        return;
      }
      if (!pinUsage[val]) {
        pinUsage[val] = [p];
      } else {
        pinUsage[val].push(p);
      }
    });

    for (const [pin, list] of Object.entries(pinUsage)) {
      if (list.length > 1) {
        conflicts.push(`GPIO ${pin} assigned to multiple peripherals: ${list.map(x => x.name).join(' & ')}`);
        list.forEach(p => {
          const el = document.getElementById(p.id);
          if (el) {
            el.style.borderColor = '#ef4444';
            el.style.background = 'rgba(239, 68, 68, 0.2)';
          }
        });
      }
    }

    if (conflicts.length > 0) {
      if (alertBanner && alertText) {
        alertText.innerHTML = `⚠️ <strong>Configuration Alert:</strong><br/>• ${conflicts.join('<br/>• ')}`;
        alertBanner.style.display = 'block';
      }
      if (statusText) {
        statusText.textContent = `⚠️ Please resolve ${conflicts.length} conflict(s) before saving.`;
        statusText.style.color = '#f87171';
      }
      return false;
    } else {
      if (alertBanner) alertBanner.style.display = 'none';
      if (statusText) {
        statusText.textContent = 'Current pinout is conflict-free and deployed.';
        statusText.style.color = 'var(--text-secondary)';
      }
      return true;
    }
  }

  showRebootModal(title, msg, seconds = 6) {
    const modal = document.getElementById('rebootOverlayModal');
    const titleEl = document.getElementById('rebootModalTitle');
    const msgEl = document.getElementById('rebootModalMsg');
    const countEl = document.getElementById('rebootCountdownNum');
    if (!modal) return;

    if (titleEl) titleEl.textContent = title;
    if (msgEl) msgEl.textContent = msg;
    if (countEl) countEl.textContent = seconds;
    modal.classList.remove('hide');

    let rem = seconds;
    const iv = setInterval(() => {
      rem--;
      if (countEl) countEl.textContent = rem;
      if (rem <= 0) {
        clearInterval(iv);
        window.location.reload();
      }
    }, 1000);
  }

  syncCheckbox(id, val) {
    const el = document.getElementById(id);
    if (el) el.checked = !!val;
  }

  updateServiceToggle(btnId, isActive) {
    const btn = document.getElementById(btnId);
    if (!btn) return;
    btn.classList.toggle('active', !!isActive);
    const label = btn.querySelector('.srv-status');
    if (label) label.textContent = isActive ? 'ONLINE' : 'MUTED';
  }

  updateOptimizationSummary(hw) {
    const sumEl = document.getElementById('optSummaryText');
    if (!sumEl) return;
    const detached = [];
    if (!hw.sonar) detached.push('Sonar radar detached');
    if (!hw.servo) detached.push('Servo PWM released');
    if (!hw.snd) detached.push('Sound engine muted');
    if (!hw.touch) detached.push('Touch polling freed');
    if (hw.btns === 0) detached.push('Nav buttons freed (Web-only)');

    if (detached.length === 0) {
      sumEl.textContent = 'All modules active. Sonar radar, Air-Fader, presence sleep, servo PWM, and audio online.';
    } else {
      sumEl.textContent = `Optimized: ${detached.join(', ')}. CPU & power clamped.`;
    }
  }

  async sendSet(param) {
    try {
      const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
      await fetch(`http://${targetIp}/set?${param}`, { signal: AbortSignal.timeout(2000) });
      setTimeout(() => this.fetchStatus(), 250);
    } catch (e) {
      console.warn('Failed to send /set:', param, e);
    }
  }

  bindEvents() {
    // IoT Sub-Navigation Pills (Smooth Scroll & Highlight Section)
    document.querySelectorAll('.iot-subnav-pill').forEach(pill => {
      pill.addEventListener('click', () => {
        document.querySelectorAll('.iot-subnav-pill').forEach(p => p.classList.remove('active'));
        pill.classList.add('active');
        const targetId = pill.dataset.scrollto;
        const targetEl = document.getElementById(targetId);
        if (targetEl) {
          targetEl.scrollIntoView({ behavior: 'smooth', block: 'start' });
          const origBorder = targetEl.style.borderColor;
          const origShadow = targetEl.style.boxShadow;
          targetEl.style.borderColor = 'rgba(99, 102, 241, 0.8)';
          targetEl.style.boxShadow = '0 0 28px rgba(99, 102, 241, 0.4)';
          setTimeout(() => {
            targetEl.style.borderColor = origBorder;
            targetEl.style.boxShadow = origShadow;
          }, 1500);
        }
      });
    });

    // Servo Slider
    const servoSlider = document.getElementById('sliderServoAngle');
    if (servoSlider) {
      servoSlider.addEventListener('mousedown', () => { this.isDraggingServo = true; });
      servoSlider.addEventListener('touchstart', () => { this.isDraggingServo = true; });
      servoSlider.addEventListener('input', (e) => {
        const valEl = document.getElementById('servoAngleVal');
        if (valEl) valEl.textContent = `${e.target.value}°`;
      });
      servoSlider.addEventListener('change', (e) => {
        this.isDraggingServo = false;
        this.sendSet(`servo_deg=${e.target.value}&servo_mode=3`);
        showToast(`Servo set to ${e.target.value}°`);
      });
    }

    // Servo Mode Buttons
    document.querySelectorAll('.servo-mode-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        const mode = btn.dataset.mode;
        this.sendSet(`servo_mode=${mode}`);
        showToast(`Servo mode: ${btn.textContent.trim()}`);
      });
    });

    // Gesture Toggle
    document.getElementById('btnToggleGestures')?.addEventListener('click', () => {
      const cur = this.lastData?.gesture_on ?? true;
      this.sendSet(`gesture_on=${cur ? 0 : 1}`);
      showToast(cur ? 'Ultrasonic gestures muted' : 'Ultrasonic gestures active');
    });

    // Air-Fader Mode Buttons (0: Gestures Only, 1: Air Brightness, 2: Air Volume)
    document.querySelectorAll('.air-fader-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        const mode = btn.dataset.fader;
        this.sendSet(`air_fader=${mode}`);
        showToast(`Air-Fader: ${btn.textContent.trim()}`);
      });
    });

    // Presence Radar Wake Toggle
    document.getElementById('togglePresenceWake')?.addEventListener('change', (e) => {
      const en = e.target.checked ? 1 : 0;
      this.sendSet(`presence_wake=${en}`);
      showToast(en ? 'Desk Presence & Eco-Sleep enabled' : 'Desk Presence Wake disabled');
    });

    // Presence Distance Slider
    const presDistSlider = document.getElementById('sliderPresDist');
    if (presDistSlider) {
      presDistSlider.addEventListener('mousedown', () => { this.isDraggingPresDist = true; });
      presDistSlider.addEventListener('touchstart', () => { this.isDraggingPresDist = true; });
      presDistSlider.addEventListener('input', (e) => {
        const valEl = document.getElementById('presDistVal');
        if (valEl) valEl.textContent = `${e.target.value} cm`;
      });
      presDistSlider.addEventListener('change', (e) => {
        this.isDraggingPresDist = false;
        this.sendSet(`presence_dist=${e.target.value}`);
        showToast(`Presence detection radius: ${e.target.value} cm`);
      });
    }

    // Modular Services Toggles
    const srvMap = [
      { id: 'btnToggleSrvLed', key: 'srv_led', name: 'LED Engine' },
      { id: 'btnToggleSrvBle', key: 'srv_ble', name: 'BLE HID Service' },
      { id: 'btnToggleSrvSnd', key: 'srv_snd', name: 'Sound FX Audio' },
      { id: 'btnToggleSrvSns', key: 'srv_sns', name: 'Sensors Hub' },
      { id: 'btnToggleSrvSrv', key: 'srv_srv', name: 'Servo Actuator' },
      { id: 'btnToggleSrvRgb', key: 'srv_rgb', name: 'Onboard RGB LED' }
    ];

    srvMap.forEach(s => {
      document.getElementById(s.id)?.addEventListener('click', () => {
        const cur = this.lastData?.[s.key] ?? true;
        this.sendSet(`${s.key}=${cur ? 0 : 1}`);
        showToast(`${s.name}: ${cur ? 'Disabled' : 'Enabled'}`);
      });
    });

    // Onboard RGB Mode Selection
    document.querySelectorAll('.internal-rgb-mode-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        const m = btn.dataset.mode;
        this.sendSet(`rgb_mode=${m}&srv_rgb=1`);
        showToast(`Internal RGB: ${btn.textContent.trim()}`);
      });
    });

    // Onboard RGB Brightness Slider
    const rgbBriSlider = document.getElementById('sliderInternalRgbBri');
    if (rgbBriSlider) {
      rgbBriSlider.addEventListener('mousedown', () => { this.isDraggingRgbBri = true; });
      rgbBriSlider.addEventListener('touchstart', () => { this.isDraggingRgbBri = true; });
      window.addEventListener('mouseup', () => { this.isDraggingRgbBri = false; });
      window.addEventListener('touchend', () => { this.isDraggingRgbBri = false; });
      rgbBriSlider.addEventListener('input', (e) => {
        const valEl = document.getElementById('internalRgbBriVal');
        if (valEl) valEl.textContent = `${Math.round((e.target.value / 255) * 100)}%`;
      });
      rgbBriSlider.addEventListener('change', (e) => {
        this.isDraggingRgbBri = false;
        this.sendSet(`rgb_bri=${e.target.value}`);
      });
    }

    // Onboard RGB Custom Color Picker & Hex Inputs
    const rgbPicker = document.getElementById('pickerInternalRgb');
    const rgbHexInput = document.getElementById('hexInternalRgb');
    const rgbHexLabel = document.getElementById('internalRgbCurrentHex');

    if (rgbPicker) {
      rgbPicker.addEventListener('input', (e) => {
        const hex = e.target.value.toUpperCase();
        if (rgbHexInput) rgbHexInput.value = hex;
        if (rgbHexLabel) rgbHexLabel.textContent = hex;
      });
      rgbPicker.addEventListener('change', (e) => {
        const hex = e.target.value.replace('#', '');
        this.sendSet(`rgb_hex=${hex}&rgb_mode=4&srv_rgb=1`);
        showToast(`Onboard LED Color: #${hex.toUpperCase()}`);
      });
    }

    if (rgbHexInput) {
      rgbHexInput.addEventListener('change', (e) => {
        let hex = e.target.value.trim().toUpperCase();
        if (!hex.startsWith('#')) hex = '#' + hex;
        if (/^#[0-9A-F]{6}$/i.test(hex)) {
          if (rgbPicker) rgbPicker.value = hex;
          if (rgbHexLabel) rgbHexLabel.textContent = hex;
          this.sendSet(`rgb_hex=${hex.replace('#','')}&rgb_mode=4&srv_rgb=1`);
          showToast(`Onboard LED Color: ${hex}`);
        }
      });
    }

    // Onboard RGB Preset Swatches (Studio & Drawer)
    document.querySelectorAll('.internal-rgb-swatch-btn, .drawer-rgb-quick-col').forEach(btn => {
      btn.addEventListener('click', () => {
        const hex = btn.dataset.col;
        if (hex) {
          if (rgbPicker) rgbPicker.value = hex;
          if (rgbHexInput) rgbHexInput.value = hex;
          if (rgbHexLabel) rgbHexLabel.textContent = hex;
          this.sendSet(`rgb_hex=${hex.replace('#','')}&rgb_mode=4&srv_rgb=1`);
          showToast(`Onboard LED Color: ${btn.textContent.trim()} (${hex})`);
        }
      });
    });

    // Arcade Mini Games Selector
    document.querySelectorAll('.arcade-game-select-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        const gid = btn.dataset.gameid;
        this.sendSet(`game_id=${gid}&carousel=6&os_state=1`);
        showToast(`Launched ${btn.textContent.trim()} on OLED Display!`);
      });
    });

    // Arcade Virtual Gamepad Remote Control (Hold any button to register multiple clicks repeatedly)
    document.querySelectorAll('.arcade-pad-btn').forEach(btn => {
      let holdTimer = null;
      let repeatTimer = null;

      const triggerAction = () => {
        const act = btn.dataset.action;
        if (act) this.sendSet(`game_action=${act}`);
      };

      const startHold = (e) => {
        if (e.type === 'mousedown' && e.button !== 0) return;
        triggerAction();
        clearTimeout(holdTimer);
        clearInterval(repeatTimer);
        holdTimer = setTimeout(() => {
          repeatTimer = setInterval(triggerAction, 85);
        }, 280);
      };

      const stopHold = () => {
        clearTimeout(holdTimer);
        clearInterval(repeatTimer);
      };

      btn.addEventListener('mousedown', startHold);
      btn.addEventListener('mouseup', stopHold);
      btn.addEventListener('mouseleave', stopHold);
      btn.addEventListener('touchstart', (e) => {
        e.preventDefault();
        startHold(e);
      }, { passive: false });
      btn.addEventListener('touchend', stopHold);
      btn.addEventListener('touchcancel', stopHold);
    });

    // BLE HID Quick Test Buttons (Hold any button to register multiple clicks repeatedly)
    document.querySelectorAll('.ble-test-key-btn').forEach(btn => {
      let holdTimer = null;
      let repeatTimer = null;

      const triggerAction = () => {
        const k = btn.dataset.key;
        if (k) this.sendSet(`ble_test=${k}`);
      };

      const startHold = (e) => {
        if (e.type === 'mousedown' && e.button !== 0) return;
        triggerAction();
        showToast(`Sent BLE Media Key: ${btn.dataset.key.toUpperCase()}`);
        clearTimeout(holdTimer);
        clearInterval(repeatTimer);
        holdTimer = setTimeout(() => {
          repeatTimer = setInterval(triggerAction, 120);
        }, 280);
      };

      const stopHold = () => {
        clearTimeout(holdTimer);
        clearInterval(repeatTimer);
      };

      btn.addEventListener('mousedown', startHold);
      btn.addEventListener('mouseup', stopHold);
      btn.addEventListener('mouseleave', stopHold);
      btn.addEventListener('touchstart', (e) => {
        e.preventDefault();
        startHold(e);
      }, { passive: false });
      btn.addEventListener('touchend', stopHold);
      btn.addEventListener('touchcancel', stopHold);
    });

    // Nav Buttons Pills Selection
    document.querySelectorAll('#navButtonsPills .order-pill-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        document.querySelectorAll('#navButtonsPills .order-pill-btn').forEach(b => b.classList.remove('active'));
        btn.classList.add('active');
        this.selectedNavButtons = parseInt(btn.dataset.btns, 10);
      });
    });

    // Save & Auto-Optimize Hardware Configuration
    document.getElementById('btnSaveHwConfig')?.addEventListener('click', () => {
      const led = document.getElementById('hwCheckLeds')?.checked ? 1 : 0;
      const sonar = document.getElementById('hwCheckSonar')?.checked ? 1 : 0;
      const servo = document.getElementById('hwCheckServo')?.checked ? 1 : 0;
      const snd = document.getElementById('hwCheckSpeaker')?.checked ? 1 : 0;
      const audio = document.getElementById('hwCheckAudioOut')?.checked ? 1 : 0;
      const touch = document.getElementById('hwCheckTouch')?.checked ? 1 : 0;
      const bleBtn = document.getElementById('hwCheckBleBtn')?.checked ? 1 : 0;
      const btns = this.selectedNavButtons;
      const ledCnt = APP_STATE.ledCount || 59;

      const q = `hw_led=${led}&hw_sonar=${sonar}&hw_servo=${servo}&hw_snd=${snd}&hw_audio=${audio}&hw_touch=${touch}&hw_ble_btn=${bleBtn}&hw_nav_btns=${btns}&hw_led_count=${ledCnt}`;
      this.sendSet(q);
      showToast('Hardware profile saved! ESP32 auto-optimized.');
    });

    // -------------------------------------------------------------
    // Dynamic GPIO Pin Remapping Event Bindings
    // -------------------------------------------------------------
    PIN_MAP.forEach(p => {
      const el = document.getElementById(p.id);
      if (el) {
        el.addEventListener('focus', () => { this.userEditingPins = true; });
        el.addEventListener('input', () => {
          this.userEditingPins = true;
          this.validatePinout();
        });
      }
    });

    // Save & Reboot Pinout Button
    document.getElementById('btnSavePinout')?.addEventListener('click', async () => {
      const isValid = this.validatePinout();
      if (!isValid) {
        if (!confirm('There are pin conflicts detected! Saving conflicting pins may disrupt hardware peripherals until reset. Proceed anyway?')) {
          return;
        }
      }

      const q = PIN_MAP.map(p => {
        const val = document.getElementById(p.id)?.value ?? p.default;
        return `pin_${p.key}=${val}`;
      }).join('&');

      this.showRebootModal('ESP32 Rebooting...', 'New GPIO pinout written to NVS. Initializing hardware drivers...', 6);
      try {
        const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
        await fetch(`http://${targetIp}/set?${q}`, { signal: AbortSignal.timeout(2000) });
      } catch (e) {
        // Reboot interrupts HTTP response normally
      }
    });

    // Reset Factory Pinout Button
    document.getElementById('btnResetPinsFactory')?.addEventListener('click', async () => {
      if (!confirm('Reset all GPIO pin assignments to ESP32-S3 factory defaults (IO1, IO2, IO3, IO4, IO5, IO6, IO7, IO8, IO9, IO10, IO12, IO13, IO14)?')) {
        return;
      }

      this.showRebootModal('Resetting Pinout...', 'Restoring factory default GPIO pinout in NVS and rebooting...', 6);
      try {
        const targetIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
        await fetch(`http://${targetIp}/set?pin_reset=1`, { signal: AbortSignal.timeout(2000) });
      } catch (e) {
        // Reboot interrupts HTTP response normally
      }
    });
  }
}

const sensorStudio = new SensorStudio();
if (typeof window !== 'undefined') {
  window.sensorStudio = sensorStudio;
}

// ====================================================================
// QR Connect & Mobile Web Studio Controller
// ====================================================================
const qrStudio = {
  webQr: null,
  wifiQr: null,
  modalQr: null,

  init() {
    this.renderQRCodes();
    this.bindEvents();
    this.initMobileNavScroll();
  },

  renderQRCodes() {
    let currentIp = APP_STATE.ip;
    if (!currentIp && typeof window !== 'undefined') {
      currentIp = window.location.hostname;
    }
    if (!currentIp || currentIp === '0.0.0.0' || currentIp === '[::]') {
      currentIp = '10.187.80.233';
    }

    const port = (typeof window !== 'undefined' && window.location.port && window.location.port !== '80') ? `:${window.location.port}` : '';
    const webUrl = `http://${currentIp}${port}/`;
    const wifiPayload = 'WIFI:T:WPA;S:v20p;P:honululu;;';

    // Update UI Badges & Links in Tab
    const ipBadge = document.getElementById('qrWebIpBadge');
    if (ipBadge) ipBadge.textContent = currentIp;

    const directLink = document.getElementById('qrWebDirectLink');
    if (directLink) {
      directLink.href = webUrl;
      directLink.textContent = webUrl;
    }

    // Update UI Badges & Links in Quick Modal
    const modalIpBadge = document.getElementById('modalQrIpBadge');
    if (modalIpBadge) modalIpBadge.textContent = currentIp;

    const modalDirectLink = document.getElementById('modalQrDirectLink');
    if (modalDirectLink) {
      modalDirectLink.href = webUrl;
      modalDirectLink.textContent = webUrl;
    }

    // Render Web Studio QR in Tab
    const webContainer = document.getElementById('qrWebCanvasContainer');
    if (webContainer && typeof QRCode !== 'undefined') {
      webContainer.innerHTML = '';
      try {
        this.webQr = new QRCode(webContainer, {
          text: webUrl,
          width: 180,
          height: 180,
          colorDark: '#000000',
          colorLight: '#ffffff',
          correctLevel: QRCode.CorrectLevel.M
        });
      } catch (e) {
        console.error('Failed to generate Web QR:', e);
      }
    }

    // Render Web Studio QR in Quick Modal
    const modalContainer = document.getElementById('modalQrCanvasContainer');
    if (modalContainer && typeof QRCode !== 'undefined') {
      modalContainer.innerHTML = '';
      try {
        this.modalQr = new QRCode(modalContainer, {
          text: webUrl,
          width: 200,
          height: 200,
          colorDark: '#000000',
          colorLight: '#ffffff',
          correctLevel: QRCode.CorrectLevel.M
        });
      } catch (e) {
        console.error('Failed to generate Modal Web QR:', e);
      }
    }

    // Render Wi-Fi Quick-Join QR in Tab
    const wifiContainer = document.getElementById('qrWifiCanvasContainer');
    if (wifiContainer && typeof QRCode !== 'undefined') {
      wifiContainer.innerHTML = '';
      try {
        this.wifiQr = new QRCode(wifiContainer, {
          text: wifiPayload,
          width: 180,
          height: 180,
          colorDark: '#000000',
          colorLight: '#ffffff',
          correctLevel: QRCode.CorrectLevel.M
        });
      } catch (e) {
        console.error('Failed to generate Wi-Fi QR:', e);
      }
    }
  },

  openQuickModal() {
    this.renderQRCodes();
    const modal = document.getElementById('qrQuickModal');
    if (modal) {
      modal.classList.remove('hide');
      if (typeof navigator !== 'undefined' && navigator.vibrate) navigator.vibrate(20);
    }
  },

  closeQuickModal() {
    const modal = document.getElementById('qrQuickModal');
    if (modal) modal.classList.add('hide');
  },

  async copyUrl(url) {
    try {
      if (navigator.clipboard && navigator.clipboard.writeText) {
        await navigator.clipboard.writeText(url);
      } else {
        const input = document.createElement('input');
        input.value = url;
        document.body.appendChild(input);
        input.select();
        document.execCommand('copy');
        document.body.removeChild(input);
      }
      if (typeof navigator !== 'undefined' && navigator.vibrate) navigator.vibrate(30);
      showToast('📋 Copied URL to clipboard: ' + url);
    } catch (e) {
      showToast('URL: ' + url);
    }
  },

  async pushOled(mode, msg) {
    try {
      const targetIp = APP_STATE.ip || (typeof defaultTargetIp !== 'undefined' ? defaultTargetIp : '10.187.80.233');
      showToast('Pushing QR to Desk OLED...');
      await fetch(`http://${targetIp}/set?oledmode=${mode}`);
      if (typeof oledStudio !== 'undefined' && oledStudio.state) {
        oledStudio.state.mode = mode;
        oledStudio.syncUI();
      }
      if (typeof navigator !== 'undefined' && navigator.vibrate) navigator.vibrate(40);
      showToast(msg);
    } catch (e) {
      showToast(`Error: ${e.message}`);
    }
  },

  bindEvents() {
    // Header Scan QR Button -> Open Modal
    document.getElementById('btnHeaderQrModal')?.addEventListener('click', () => {
      this.openQuickModal();
    });

    // Close Modal Button
    document.getElementById('btnCloseQrModal')?.addEventListener('click', () => {
      this.closeQuickModal();
    });

    // Click on modal backdrop to close
    document.getElementById('qrQuickModal')?.addEventListener('click', (e) => {
      if (e.target && e.target.id === 'qrQuickModal') {
        this.closeQuickModal();
      }
    });

    // Escape key closes modal
    document.addEventListener('keydown', (e) => {
      if (e.key === 'Escape') this.closeQuickModal();
    });

    // Push Web QR to OLED (Mode 5) from Tab
    document.getElementById('btnPushWebQrToOled')?.addEventListener('click', () => {
      this.pushOled(5, '📱 Web Studio QR displayed on OLED screen!');
    });

    // Push Web QR to OLED (Mode 5) from Modal
    document.getElementById('btnModalPushWebQrToOled')?.addEventListener('click', () => {
      this.pushOled(5, '📱 Web Studio QR displayed on OLED screen!');
      this.closeQuickModal();
    });

    // Push Wi-Fi Quick-Join QR to OLED (Mode 6) from Tab
    document.getElementById('btnPushWifiQrToOled')?.addEventListener('click', () => {
      this.pushOled(6, '📶 Wi-Fi Quick-Join QR displayed on OLED screen!');
    });

    // Return to Watch Face (Mode 1)
    document.getElementById('btnReturnToWatchFace')?.addEventListener('click', () => {
      this.pushOled(1, '⌚ OLED returned to Watch Face');
    });

    // Copy Web URL Buttons
    document.getElementById('btnCopyWebUrl')?.addEventListener('click', () => {
      const currentIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
      const port = (typeof window !== 'undefined' && window.location.port && window.location.port !== '80') ? `:${window.location.port}` : '';
      this.copyUrl(`http://${currentIp}${port}/`);
    });

    document.getElementById('btnModalCopyWebUrl')?.addEventListener('click', () => {
      const currentIp = APP_STATE.ip || (typeof window !== 'undefined' && window.location ? window.location.hostname : '') || '10.187.80.233';
      const port = (typeof window !== 'undefined' && window.location.port && window.location.port !== '80') ? `:${window.location.port}` : '';
      this.copyUrl(`http://${currentIp}${port}/`);
    });
  },

  initMobileNavScroll() {
    // When tab button is clicked, scroll into view smoothly in mobile bottom bar
    const tabNav = document.querySelector('.glass-nav-tabs');
    if (!tabNav) return;

    tabNav.querySelectorAll('.nav-tab-btn').forEach(btn => {
      btn.addEventListener('click', () => {
        if (window.innerWidth <= 768) {
          btn.scrollIntoView({ behavior: 'smooth', inline: 'center', block: 'nearest' });
          if (typeof navigator !== 'undefined' && navigator.vibrate) navigator.vibrate(15);
        }
      });
    });
  }
};

// ====================================================================
// Chaos ESP32 Light — Live Karaoke Synced Lyrics Studio
// Powered by LRCLIB API (Free, millisecond-accurate synchronized lyrics)
// ====================================================================

class LyricsStudioManager {
  constructor() {
    this.lyricsLines = []; // [{ timeMs: 12400, text: "I said, ooh..." }, ...]
    this.currentTrack = { title: '', artist: '', durationSec: 0 };
    this.activeLineIdx = -1;
    this.isPlaying = false;
    this.playbackTimeMs = 0;
    this.lastTickTime = performance.now();
    this.timerId = null;
    this.streamEnabled = false;

    // Virtual Preview Canvas (128x64 scaled up to 384x192)
    this.canvas = null;
    this.ctx = null;
    this.wipeProgress = 0.0;
  }

  init() {
    this.canvas = document.getElementById('lyricsOledPreviewCanvas');
    if (this.canvas) {
      this.ctx = this.canvas.getContext('2d');
    }
    this.bindEvents();
    this.renderIdlePreview();
  }

  bindEvents() {
    // Search lyrics button
    document.getElementById('btnSearchLyrics')?.addEventListener('click', () => {
      const title = document.getElementById('lyricsSearchTitle')?.value.trim();
      const artist = document.getElementById('lyricsSearchArtist')?.value.trim();
      if (title) {
        this.fetchLyrics(title, artist);
      }
    });

    // Auto-sync with Spotify / Media telemetry
    document.getElementById('btnSyncWithMedia')?.addEventListener('click', () => {
      const title = APP_STATE.mediaTitle || '';
      const artist = APP_STATE.mediaArtist || '';
      if (title && title !== 'Waiting for Media...') {
        document.getElementById('lyricsSearchTitle').value = title;
        document.getElementById('lyricsSearchArtist').value = artist;
        this.fetchLyrics(title, artist, APP_STATE.mediaDur);
      } else {
        showToast('No active music detected on ESP32');
      }
    });

    // Play / Pause test simulation
    document.getElementById('btnToggleLyricsPlayback')?.addEventListener('click', () => {
      if (this.isPlaying) {
        this.pause();
      } else {
        this.play();
      }
    });

    // Scrubber slider
    const scrubber = document.getElementById('lyricsScrubber');
    if (scrubber) {
      scrubber.addEventListener('input', (e) => {
        this.seek(parseFloat(e.target.value));
      });
    }

    // Toggle stream to physical OLED
    document.getElementById('btnStreamLyricsToOled')?.addEventListener('click', async () => {
      this.streamEnabled = !this.streamEnabled;
      const btn = document.getElementById('btnStreamLyricsToOled');
      if (this.streamEnabled) {
        btn.classList.add('active');
        btn.innerHTML = '<span>⏸ Pause OLED Lyrics</span>';
        // Set ESP32 OLED mode to 7 (Lyrics HUD)
        try {
          await fetch(`http://${APP_STATE.ip || '10.237.221.233'}/set?oledmode=7`);
          showToast('🎤 OLED switched to Karaoke Lyrics HUD!');
        } catch (e) {}
      } else {
        btn.classList.remove('active');
        btn.innerHTML = '<span>📡 Stream to OLED (Mode 7)</span>';
      }
    });

    // Manual .LRC file upload
    document.getElementById('lyricsFileInput')?.addEventListener('change', (e) => {
      const file = e.target.files?.[0];
      if (file) {
        const reader = new FileReader();
        reader.onload = (ev) => {
          this.parseLrc(ev.target.result);
          showToast(`Loaded ${this.lyricsLines.length} lyric lines from ${file.name}`);
        };
        reader.readAsText(file);
      }
    });
  }

  async fetchLyrics(track, artist = '', duration = 0) {
    const statusEl = document.getElementById('lyricsFetchStatus');
    if (statusEl) statusEl.textContent = `Searching LRCLIB for "${track}"...`;

    try {
      let url = `https://lrclib.net/api/get?track_name=${encodeURIComponent(track)}`;
      if (artist) url += `&artist_name=${encodeURIComponent(artist)}`;
      if (duration > 0) url += `&duration=${Math.round(duration)}`;

      let resp = await fetch(url);
      let data = null;

      if (resp.ok) {
        data = await resp.json();
      } else {
        // Fallback to fuzzy search endpoint
        const searchUrl = `https://lrclib.net/api/search?q=${encodeURIComponent(track + ' ' + artist)}`;
        const searchResp = await fetch(searchUrl);
        if (searchResp.ok) {
          const list = await searchResp.json();
          if (list && list.length > 0) {
            data = list.find(item => item.syncedLyrics) || list[0];
          }
        }
      }

      if (data && data.syncedLyrics) {
        this.currentTrack = {
          title: data.trackName || track,
          artist: data.artistName || artist,
          durationSec: data.duration || duration || 180
        };
        this.parseLrc(data.syncedLyrics);
        if (statusEl) statusEl.textContent = `✓ Synced lyrics loaded (${this.lyricsLines.length} lines)`;
        showToast(`🎤 Loaded lyrics: ${this.currentTrack.title}`);
        this.play();
      } else {
        if (statusEl) statusEl.textContent = `No synced lyrics found for "${track}"`;
        showToast('No synced lyrics found on LRCLIB');
      }
    } catch (err) {
      console.error('LRCLIB fetch error:', err);
      if (statusEl) statusEl.textContent = `Fetch error: ${err.message}`;
      showToast('Could not fetch lyrics');
    }
  }

  parseLrc(lrcText) {
    this.lyricsLines = [];
    const lines = lrcText.split('\n');
    const timeRegex = /\[(\d{2}):(\d{2})\.(\d{2,3})\](.*)/;

    for (const line of lines) {
      const match = timeRegex.exec(line.trim());
      if (match) {
        const min = parseInt(match[1], 10);
        const sec = parseInt(match[2], 10);
        const msStr = match[3].padEnd(3, '0').slice(0, 3);
        const ms = parseInt(msStr, 10);
        const totalMs = (min * 60 + sec) * 1000 + ms;
        const text = match[4].trim();
        if (text.length > 0) {
          this.lyricsLines.push({ timeMs: totalMs, text });
        }
      }
    }

    this.lyricsLines.sort((a, b) => a.timeMs - b.timeMs);

    // Update scrubber range
    const scrubber = document.getElementById('lyricsScrubber');
    if (scrubber && this.lyricsLines.length > 0) {
      const maxMs = this.currentTrack.durationSec > 0
        ? this.currentTrack.durationSec * 1000
        : (this.lyricsLines[this.lyricsLines.length - 1].timeMs + 5000);
      scrubber.max = maxMs / 1000;
      scrubber.value = 0;
    }

    this.playbackTimeMs = 0;
    this.activeLineIdx = 0;
    this.renderLyricsList();
    this.renderOledPreview();
  }

  play() {
    this.isPlaying = true;
    this.lastTickTime = performance.now();
    const btn = document.getElementById('btnToggleLyricsPlayback');
    if (btn) btn.innerHTML = '<span>⏸ Pause</span>';

    if (!this.timerId) {
      this.timerId = requestAnimationFrame(this.tick.bind(this));
    }
  }

  pause() {
    this.isPlaying = false;
    const btn = document.getElementById('btnToggleLyricsPlayback');
    if (btn) btn.innerHTML = '<span>▶ Play Simulation</span>';
    if (this.timerId) {
      cancelAnimationFrame(this.timerId);
      this.timerId = null;
    }
  }

  seek(sec) {
    this.playbackTimeMs = sec * 1000;
    this.lastTickTime = performance.now();
    this.updateActiveLine();
    this.renderOledPreview();
    this.sendLyricsToEsp32();
  }

  tick(timestamp) {
    if (!this.isPlaying) return;

    const delta = timestamp - this.lastTickTime;
    this.lastTickTime = timestamp;
    this.playbackTimeMs += delta;

    // Scrubber update
    const scrubber = document.getElementById('lyricsScrubber');
    if (scrubber) {
      scrubber.value = this.playbackTimeMs / 1000;
    }

    const timeDisplay = document.getElementById('lyricsPlaybackTime');
    if (timeDisplay) {
      const curS = Math.floor(this.playbackTimeMs / 1000);
      const totalS = this.currentTrack.durationSec || 180;
      timeDisplay.textContent = `${this.formatTime(curS)} / ${this.formatTime(totalS)}`;
    }

    this.updateActiveLine();
    this.renderOledPreview();

    // Stream to hardware ESP32
    if (this.streamEnabled) {
      this.sendLyricsToEsp32();
    }

    this.timerId = requestAnimationFrame(this.tick.bind(this));
  }

  updateActiveLine() {
    if (this.lyricsLines.length === 0) return;

    let idx = -1;
    for (let i = 0; i < this.lyricsLines.length; i++) {
      if (this.playbackTimeMs >= this.lyricsLines[i].timeMs) {
        idx = i;
      } else {
        break;
      }
    }

    if (idx === -1) idx = 0;
    this.activeLineIdx = idx;

    // Calculate word wipe progress within this line
    const currentLine = this.lyricsLines[idx];
    const nextLine = this.lyricsLines[idx + 1];
    const lineStart = currentLine.timeMs;
    const lineEnd = nextLine ? nextLine.timeMs : (lineStart + 4000);
    const duration = Math.max(800, lineEnd - lineStart);

    const elapsed = this.playbackTimeMs - lineStart;
    this.wipeProgress = Math.max(0.0, Math.min(1.0, elapsed / duration));

    this.highlightActiveInList(idx);

    const suiteLyricsLine = document.getElementById('suiteLyricsLine');
    if (suiteLyricsLine) {
      suiteLyricsLine.textContent = currentLine?.text || 'LumiOS Synced Karaoke Stage';
    }
  }

  sendLyricsToEsp32() {
    if (!this.lyricsLines.length) return;

    const prev = this.activeLineIdx > 0 ? this.lyricsLines[this.activeLineIdx - 1].text : '';
    const curr = this.lyricsLines[this.activeLineIdx]?.text || '';
    const next = this.activeLineIdx + 1 < this.lyricsLines.length ? this.lyricsLines[this.activeLineIdx + 1].text : '';

    const posSec = Math.floor(this.playbackTimeMs / 1000);
    const durSec = this.currentTrack.durationSec || 180;
    const wipeVal = this.wipeProgress.toFixed(2);

    // Fast-path text protocol: LRC:prev|curr|next|wipe|pos|dur
    const payload = `LRC:${this.sanitize(prev)}|${this.sanitize(curr)}|${this.sanitize(next)}|${wipeVal}|${posSec}|${durSec}`;

    if (typeof wled !== 'undefined' && wled.ws && wled.ws.readyState === WebSocket.OPEN) {
      wled.ws.send(payload);
    }
  }

  sanitize(str) {
    if (!str) return '';
    return str.replace(/[|\r\n]/g, ' ').slice(0, 32);
  }

  renderOledPreview() {
    if (!this.ctx) return;
    const ctx = this.ctx;
    const w = 128;
    const h = 64;

    // Clear OLED black background
    ctx.fillStyle = '#05070f';
    ctx.fillRect(0, 0, w, h);

    if (this.lyricsLines.length === 0) {
      this.renderIdlePreview();
      return;
    }

    const prev = this.activeLineIdx > 0 ? this.lyricsLines[this.activeLineIdx - 1].text : '';
    const curr = this.lyricsLines[this.activeLineIdx]?.text || '...';
    const next = this.activeLineIdx + 1 < this.lyricsLines.length ? this.lyricsLines[this.activeLineIdx + 1].text : '';

    // 1. Previous Line (Dimmed, Top)
    ctx.font = '7px sans-serif';
    ctx.fillStyle = '#4b5563';
    ctx.textAlign = 'center';
    if (prev) {
      ctx.fillText(prev.slice(0, 26), 64, 12);
    }

    // 2. Active Singing Line with Karaoke Word Wipe
    ctx.font = 'bold 9px sans-serif';
    const textW = ctx.measureText(curr).width;
    const textX = Math.max(4, Math.floor((128 - textW) / 2));
    const textY = 32;

    // Draw base white text
    ctx.textAlign = 'left';
    ctx.fillStyle = '#ffffff';
    ctx.fillText(curr, textX, textY);

    // Karaoke Wipe: Invert fill sliding left-to-right
    if (this.wipeProgress > 0.01) {
      const fillW = Math.min(textW, Math.floor(textW * this.wipeProgress));
      ctx.save();
      ctx.globalCompositeOperation = 'difference';
      ctx.fillStyle = '#ffffff';
      ctx.fillRect(textX - 2, textY - 9, fillW + 2, 12);
      ctx.restore();
    }

    // 3. Upcoming Line (Dimmed, Bottom)
    ctx.font = '7px sans-serif';
    ctx.fillStyle = '#4b5563';
    ctx.textAlign = 'center';
    if (next) {
      ctx.fillText(next.slice(0, 26), 64, 48);
    }

    // 4. Progress Footer Bar
    ctx.fillStyle = '#1e293b';
    ctx.fillRect(4, 55, 120, 3);
    const durSec = this.currentTrack.durationSec || 180;
    const posSec = Math.floor(this.playbackTimeMs / 1000);
    const progW = Math.min(120, Math.floor((120 * posSec) / Math.max(1, durSec)));
    ctx.fillStyle = '#6366f1';
    ctx.fillRect(4, 55, progW, 3);

    // Time text
    ctx.font = '6px monospace';
    ctx.fillStyle = '#64748b';
    ctx.textAlign = 'right';
    ctx.fillText(`${this.formatTime(posSec)}/${this.formatTime(durSec)}`, 124, 62);
  }

  renderIdlePreview() {
    if (!this.ctx) return;
    const ctx = this.ctx;
    ctx.fillStyle = '#05070f';
    ctx.fillRect(0, 0, 128, 64);
    ctx.strokeStyle = '#1e293b';
    ctx.strokeRect(2, 2, 124, 60);

    ctx.font = 'bold 9px sans-serif';
    ctx.fillStyle = '#6366f1';
    ctx.textAlign = 'center';
    ctx.fillText('🎤 KARAOKE HUD', 64, 26);

    ctx.font = '7px sans-serif';
    ctx.fillStyle = '#64748b';
    ctx.fillText('Search song to load lyrics', 64, 40);
    ctx.fillText('Word Wipe active on OLED', 64, 50);
  }

  renderLyricsList() {
    const listEl = document.getElementById('lyricsLinesContainer');
    if (!listEl) return;
    listEl.innerHTML = '';

    this.lyricsLines.forEach((line, idx) => {
      const div = document.createElement('div');
      div.className = 'lyrics-row';
      div.dataset.index = idx;
      div.innerHTML = `
        <span class="lyrics-time">${this.formatTime(Math.floor(line.timeMs / 1000))}</span>
        <span class="lyrics-text">${line.text}</span>
      `;
      div.addEventListener('click', () => {
        this.seek(line.timeMs / 1000);
        this.play();
      });
      listEl.appendChild(div);
    });
  }

  highlightActiveInList(activeIdx) {
    const listEl = document.getElementById('lyricsLinesContainer');
    if (!listEl) return;
    const rows = listEl.querySelectorAll('.lyrics-row');
    rows.forEach(r => r.classList.remove('active-lyric'));
    const activeRow = listEl.querySelector(`.lyrics-row[data-index="${activeIdx}"]`);
    if (activeRow) {
      activeRow.classList.add('active-lyric');
      activeRow.scrollIntoView({ behavior: 'smooth', block: 'nearest' });
    }
  }

  formatTime(totalSec) {
    const m = Math.floor(totalSec / 60);
    const s = Math.floor(totalSec % 60);
    return `${m < 10 ? '0' : ''}${m}:${s < 10 ? '0' : ''}${s}`;
  }
}

const lyricsStudio = new LyricsStudioManager();

// ====================================================================
// Chaos ESP32 Light — Real-Time 128x64 Monochrome Video & GIF Streamer
// Dithers video/GIF in real-time and streams 1024-byte frames to ESP32 OLED
// ====================================================================

class VideoStudioManager {
  constructor() {
    this.video = document.createElement('video');
    this.video.crossOrigin = 'anonymous';
    this.video.loop = true;
    this.video.muted = true;
    this.video.playsInline = true;

    this.sampleCanvas = document.createElement('canvas');
    this.sampleCanvas.width = 128;
    this.sampleCanvas.height = 64;
    this.sampleCtx = this.sampleCanvas.getContext('2d', { willReadFrequently: true });

    this.previewCanvas = null;
    this.previewCtx = null;

    this.isPlaying = false;
    this.isStreaming = false;
    this.targetFps = 20;
    this.lastFrameTime = 0;
    this.animId = null;

    this.ditherMode = 'atkinson'; // 'atkinson', 'floyd', 'bayer', 'threshold'
    this.contrast = 1.2;
    this.brightness = 0;
    this.inverted = false;

    // Bayer 4x4 matrix
    this.bayer4 = [
      [ 0,  8,  2, 10],
      [12,  4, 14,  6],
      [ 3, 11,  1,  9],
      [15,  7, 13,  5]
    ];
  }

  init() {
    this.previewCanvas = document.getElementById('videoOledPreviewCanvas');
    if (this.previewCanvas) {
      this.previewCtx = this.previewCanvas.getContext('2d');
    }
    this.bindEvents();
    this.renderStandbyPreview();
  }

  bindEvents() {
    // Video File Upload
    document.getElementById('videoFileInput')?.addEventListener('change', (e) => {
      const file = e.target.files?.[0];
      if (file) {
        const url = URL.createObjectURL(file);
        this.loadVideoUrl(url, file.name);
      }
    });

    // Play / Pause Button
    document.getElementById('btnToggleVideoPlay')?.addEventListener('click', () => {
      if (this.video.paused) {
        this.play();
      } else {
        this.pause();
      }
    });

    // Stream to OLED toggle
    document.getElementById('btnToggleVideoStream')?.addEventListener('click', async () => {
      this.isStreaming = !this.isStreaming;
      const btn = document.getElementById('btnToggleVideoStream');
      if (this.isStreaming) {
        btn.classList.add('active');
        btn.innerHTML = '<span>⏸ Stop OLED Stream</span>';
        try {
          await fetch(`http://${APP_STATE.ip || '10.237.221.233'}/set?oledmode=8`);
          showToast('🎬 OLED switched to 128x64 Video Player!');
        } catch (e) {}
      } else {
        btn.classList.remove('active');
        btn.innerHTML = '<span>📡 Stream to OLED (Mode 8)</span>';
      }
    });

    // Dither Selector
    document.getElementById('selectDitherMode')?.addEventListener('change', (e) => {
      this.ditherMode = e.target.value;
    });

    // Contrast Slider
    document.getElementById('sliderVideoContrast')?.addEventListener('input', (e) => {
      this.contrast = parseFloat(e.target.value);
      document.getElementById('valVideoContrast').textContent = `${Math.round(this.contrast * 100)}%`;
    });

    // Target FPS Slider
    document.getElementById('sliderVideoFps')?.addEventListener('input', (e) => {
      this.targetFps = parseInt(e.target.value, 10);
      document.getElementById('valVideoFps').textContent = `${this.targetFps} FPS`;
    });

    // Invert Toggle
    document.getElementById('btnToggleVideoInvert')?.addEventListener('click', () => {
      this.inverted = !this.inverted;
      const btn = document.getElementById('btnToggleVideoInvert');
      if (this.inverted) btn.classList.add('active');
      else btn.classList.remove('active');
    });

    // Demo Video Presets
    document.querySelectorAll('.video-preset-card').forEach(card => {
      card.addEventListener('click', () => {
        const demoType = card.dataset.demo;
        this.loadDemoAnimation(demoType);
      });
    });
  }

  loadVideoUrl(url, name = 'Video Clip') {
    this.video.src = url;
    this.video.load();
    this.video.onloadeddata = () => {
      showToast(`Loaded ${name}`);
      const titleEl = document.getElementById('videoLoadedTitle');
      if (titleEl) titleEl.textContent = name;
      this.play();
    };
  }

  loadDemoAnimation(type) {
    // Generate built-in geometric retro canvas animation as fallback demo
    showToast(`Generating demo: ${type}`);
    this.demoType = type;
    this.demoActive = true;
    this.play();
  }

  play() {
    this.isPlaying = true;
    if (!this.demoActive) {
      this.video.play().catch(e => console.log('Autoplay caught:', e));
    }
    const btn = document.getElementById('btnToggleVideoPlay');
    if (btn) btn.innerHTML = '<span>⏸ Pause Video</span>';

    if (!this.animId) {
      this.animId = requestAnimationFrame(this.renderLoop.bind(this));
    }
  }

  pause() {
    this.isPlaying = false;
    if (!this.demoActive) {
      this.video.pause();
    }
    const btn = document.getElementById('btnToggleVideoPlay');
    if (btn) btn.innerHTML = '<span>▶ Play Video</span>';
    if (this.animId) {
      cancelAnimationFrame(this.animId);
      this.animId = null;
    }
  }

  renderLoop(timestamp) {
    if (!this.isPlaying) return;

    const frameInterval = 1000 / this.targetFps;
    const elapsed = timestamp - this.lastFrameTime;

    if (elapsed >= frameInterval) {
      this.lastFrameTime = timestamp - (elapsed % frameInterval);
      this.processAndRenderFrame();
    }

    this.animId = requestAnimationFrame(this.renderLoop.bind(this));
  }

  processAndRenderFrame() {
    const sCtx = this.sampleCtx;
    const sW = 128;
    const sH = 64;

    if (this.demoActive) {
      this.drawDemoCanvas(sCtx, sW, sH);
    } else if (this.video.readyState >= 2) {
      // Draw letterboxed / scaled video to 128x64
      sCtx.fillStyle = '#000000';
      sCtx.fillRect(0, 0, sW, sH);

      const vW = this.video.videoWidth || 1;
      const vH = this.video.videoHeight || 1;
      const videoAspect = vW / vH;
      const targetAspect = sW / sH;

      let dW, dH, dX, dY;
      if (videoAspect > targetAspect) {
        dW = sW;
        dH = Math.round(sW / videoAspect);
        dX = 0;
        dY = Math.round((sH - dH) / 2);
      } else {
        dH = sH;
        dW = Math.round(sH * videoAspect);
        dX = Math.round((sW - dW) / 2);
        dY = 0;
      }
      sCtx.drawImage(this.video, dX, dY, dW, dH);
    } else {
      return;
    }

    // Extract raw RGBA pixels
    const imgData = sCtx.getImageData(0, 0, sW, sH);
    const data = imgData.data;

    // Apply Contrast & Brightness adjustments to grayscale
    const gray = new Float32Array(sW * sH);
    for (let i = 0, j = 0; i < data.length; i += 4, j++) {
      let luma = 0.299 * data[i] + 0.587 * data[i + 1] + 0.114 * data[i + 2];
      // Contrast
      luma = ((luma / 255.0 - 0.5) * this.contrast + 0.5) * 255.0 + this.brightness;
      gray[j] = Math.max(0, Math.min(255, luma));
    }

    // Dither to 1-bit array (128x64 = 8192 bits = 1024 bytes)
    const monoBits = new Uint8Array(sW * sH); // 0 or 1
    if (this.ditherMode === 'atkinson') {
      this.ditherAtkinson(gray, monoBits, sW, sH);
    } else if (this.ditherMode === 'floyd') {
      this.ditherFloydSteinberg(gray, monoBits, sW, sH);
    } else if (this.ditherMode === 'bayer') {
      this.ditherBayer(gray, monoBits, sW, sH);
    } else {
      this.ditherThreshold(gray, monoBits, sW, sH);
    }

    // Pack into 1024 bytes (16 bytes per row * 64 rows, MSB first)
    const packed1024 = new Uint8Array(1024);
    for (let y = 0; y < sH; y++) {
      for (let x = 0; x < sW; x++) {
        const bit = monoBits[y * sW + x];
        if (bit) {
          const byteIdx = y * 16 + Math.floor(x / 8);
          const bitPos = 7 - (x % 8);
          packed1024[byteIdx] |= (1 << bitPos);
        }
      }
    }

    // Render 1-bit preview on virtual canvas
    this.renderMonoPreview(monoBits, sW, sH);

    // Stream binary 1024-byte frame to ESP32 over WebSocket
    if (this.isStreaming) {
      this.streamBinaryFrame(packed1024);
    }
  }

  ditherAtkinson(gray, bits, w, h) {
    for (let y = 0; y < h; y++) {
      for (let x = 0; x < w; x++) {
        const idx = y * w + x;
        const oldVal = gray[idx];
        const newVal = (oldVal > 127) ? 255 : 0;
        bits[idx] = this.inverted ? (newVal ? 0 : 1) : (newVal ? 1 : 0);

        const err = Math.floor((oldVal - newVal) / 8);
        if (err !== 0) {
          if (x + 1 < w)             gray[idx + 1] += err;
          if (x + 2 < w)             gray[idx + 2] += err;
          if (x - 1 >= 0 && y + 1 < h) gray[idx + w - 1] += err;
          if (y + 1 < h)             gray[idx + w] += err;
          if (x + 1 < w && y + 1 < h) gray[idx + w + 1] += err;
          if (y + 2 < h)             gray[idx + 2 * w] += err;
        }
      }
    }
  }

  ditherFloydSteinberg(gray, bits, w, h) {
    for (let y = 0; y < h; y++) {
      for (let x = 0; x < w; x++) {
        const idx = y * w + x;
        const oldVal = gray[idx];
        const newVal = (oldVal > 127) ? 255 : 0;
        bits[idx] = this.inverted ? (newVal ? 0 : 1) : (newVal ? 1 : 0);

        const err = oldVal - newVal;
        if (x + 1 < w)             gray[idx + 1] += (err * 7) >> 4;
        if (x - 1 >= 0 && y + 1 < h) gray[idx + w - 1] += (err * 3) >> 4;
        if (y + 1 < h)             gray[idx + w] += (err * 5) >> 4;
        if (x + 1 < w && y + 1 < h) gray[idx + w + 1] += (err * 1) >> 4;
      }
    }
  }

  ditherBayer(gray, bits, w, h) {
    for (let y = 0; y < h; y++) {
      for (let x = 0; x < w; x++) {
        const idx = y * w + x;
        const threshold = (this.bayer4[y % 4][x % 4] / 16.0) * 255.0;
        const newVal = (gray[idx] > threshold) ? 1 : 0;
        bits[idx] = this.inverted ? (newVal ? 0 : 1) : newVal;
      }
    }
  }

  ditherThreshold(gray, bits, w, h) {
    for (let i = 0; i < gray.length; i++) {
      const bit = (gray[i] > 127) ? 1 : 0;
      bits[i] = this.inverted ? (bit ? 0 : 1) : bit;
    }
  }

  renderMonoPreview(bits, w, h) {
    if (!this.previewCtx) return;
    const ctx = this.previewCtx;

    // Direct pixel writing for preview
    const imgData = ctx.createImageData(w, h);
    const d = imgData.data;
    for (let i = 0; i < bits.length; i++) {
      const p = i * 4;
      const isLit = bits[i] === 1;
      d[p]     = isLit ? 255 : 5;   // R
      d[p + 1] = isLit ? 255 : 7;   // G
      d[p + 2] = isLit ? 255 : 15;  // B
      d[p + 3] = 255;               // A
    }
    ctx.putImageData(imgData, 0, 0);
  }

  renderStandbyPreview() {
    if (!this.previewCtx) return;
    const ctx = this.previewCtx;
    ctx.fillStyle = '#05070f';
    ctx.fillRect(0, 0, 128, 64);
    ctx.strokeStyle = '#1e293b';
    ctx.strokeRect(2, 2, 124, 60);

    ctx.font = 'bold 9px sans-serif';
    ctx.fillStyle = '#6366f1';
    ctx.textAlign = 'center';
    ctx.fillText('🎬 VIDEO STUDIO', 64, 26);

    ctx.font = '7px sans-serif';
    ctx.fillStyle = '#64748b';
    ctx.fillText('Load MP4, GIF or Demo', 64, 40);
    ctx.fillText('Stream up to 25 FPS', 64, 50);
  }

  drawDemoCanvas(ctx, w, h) {
    ctx.fillStyle = '#000000';
    ctx.fillRect(0, 0, w, h);

    const t = performance.now() * 0.002;
    if (this.demoType === 'cube') {
      // 3D wireframe rotating cube
      ctx.save();
      ctx.translate(w / 2, h / 2);
      ctx.strokeStyle = '#ffffff';
      ctx.lineWidth = 1.5;

      const size = 18;
      const cosT = Math.cos(t);
      const sinT = Math.sin(t);
      const cosY = Math.cos(t * 0.7);
      const sinY = Math.sin(t * 0.7);

      const verts = [
        [-size, -size, -size], [size, -size, -size], [size, size, -size], [-size, size, -size],
        [-size, -size, size],  [size, -size, size],  [size, size, size],  [-size, size, size]
      ];

      const proj = verts.map(v => {
        let x = v[0] * cosT - v[2] * sinT;
        let z = v[0] * sinT + v[2] * cosT;
        let y = v[1] * cosY - z * sinY;
        z = v[1] * sinY + z * cosY;
        const fov = 80 / (z + 80);
        return [x * fov, y * fov];
      });

      const edges = [
        [0,1],[1,2],[2,3],[3,0],
        [4,5],[5,6],[6,7],[7,4],
        [0,4],[1,5],[2,6],[3,7]
      ];

      edges.forEach(e => {
        ctx.beginPath();
        ctx.moveTo(proj[e[0]][0], proj[e[0]][1]);
        ctx.lineTo(proj[e[1]][0], proj[e[1]][1]);
        ctx.stroke();
      });
      ctx.restore();
    } else {
      // Hypnotic plasma wave
      for (let x = 0; x < w; x += 3) {
        for (let y = 0; y < h; y += 3) {
          const v = Math.sin(x * 0.08 + t) + Math.cos(y * 0.08 + t) + Math.sin((x + y) * 0.05 + t);
          const col = Math.floor(128 + 127 * Math.sin(v * Math.PI));
          ctx.fillStyle = `rgb(${col},${col},${col})`;
          ctx.fillRect(x, y, 3, 3);
        }
      }
    }
  }

  streamBinaryFrame(packed1024) {
    if (typeof wled !== 'undefined' && wled.ws && wled.ws.readyState === WebSocket.OPEN) {
      try {
        // Send raw 1024-byte ArrayBuffer directly
        wled.ws.send(packed1024.buffer);
      } catch (err) {
        console.error('Frame stream err:', err);
      }
    }
  }
}

const videoStudio = new VideoStudioManager();

// Window globals for debugging & synchronization
window._wled = wled;
window._movieSync = movieSync;
window._musicSync = musicSync;
window._oledStudio = oledStudio;
window._colorCalib = colorCalibrationStudio;
window._qrStudio = qrStudio;
window._sensorStudio = sensorStudio;
window._lyricsStudio = lyricsStudio;
window._videoStudio = videoStudio;
window.setAmbilightMode = (m) => movieSync.setMode(m);

function bootApp() {
  console.log(
    '%c Chaos ESP32 Light %c Powered by WLED (Aircoookie) ',
    'background:#6366f1;color:#fff;font-weight:bold;padding:4px 8px;border-radius:4px 0 0 4px;',
    'background:#10b981;color:#fff;font-weight:bold;padding:4px 8px;border-radius:0 4px 4px 0;'
  );
  try { colorWheel.init(); } catch (e) { console.error('colorWheel init error:', e); }
  try { virtualStrip.init(); } catch (e) { console.error('virtualStrip init error:', e); }
  try { movieSync.init(); } catch (e) { console.error('movieSync init error:', e); }
  try { musicSync.init(); } catch (e) { console.error('musicSync init error:', e); }
  try { initEventListeners(); } catch (e) { console.error('initEventListeners error:', e); }
  try { initPinnedScenes(); } catch (e) { console.error('initPinnedScenes error:', e); }
  try { initPortalTheme(); } catch (e) { console.error('initPortalTheme error:', e); }
  try { oledStudio.init(); } catch (e) { console.error('oledStudio init error:', e); }
  try { colorCalibrationStudio.init(); } catch (e) { console.error('colorCalibrationStudio init error:', e); }
  try { qrStudio.init(); } catch (e) { console.error('qrStudio init error:', e); }
  try { sensorStudio.init(); } catch (e) { console.error('sensorStudio init error:', e); }
  try { lyricsStudio.init(); } catch (e) { console.error('lyricsStudio init error:', e); }
  try { videoStudio.init(); } catch (e) { console.error('videoStudio init error:', e); }
  try { wled.connect(); } catch (e) { console.error('wled connect error:', e); }
  try { wled.fetchInitialData(); } catch (e) { console.error('wled fetchInitialData error:', e); }

  // Localhost Secure Context check for Screen Capture & Audio
  try {
    const isLocal = typeof window !== 'undefined' && (window.location.hostname === 'localhost' || window.location.hostname === '127.0.0.1');
    const isSecure = typeof window !== 'undefined' && (window.isSecureContext || isLocal);
    const alertEl = document.getElementById('screencapLocalhostAlert');
    if (alertEl) {
      if (!isSecure) {
        alertEl.classList.remove('hide');
        const link = document.getElementById('btnOpenLocalhostStudio');
        if (link) link.href = `http://localhost:8080/?ip=${APP_STATE.ip}&autostart=movie`;
      } else {
        alertEl.classList.add('hide');
      }
    }
  } catch (e) {}

  // Handle URL query autostart parameter (?autostart=movie or ?autostart=music)
  try {
    const urlParams = new URLSearchParams(window.location.search);
    const autostart = urlParams.get('autostart');
    if (autostart === 'movie') {
      setTimeout(() => {
        document.getElementById('tabBtnMovie')?.click();
        movieSync.start();
      }, 700);
    } else if (autostart === 'music') {
      setTimeout(() => {
        document.getElementById('tabBtnMusic')?.click();
        musicSync.start();
      }, 700);
    }
  } catch (e) {}
}

if (document.readyState === 'loading') {
  document.addEventListener('DOMContentLoaded', bootApp);
} else {
  bootApp();
}
