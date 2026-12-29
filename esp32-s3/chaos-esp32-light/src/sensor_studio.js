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
