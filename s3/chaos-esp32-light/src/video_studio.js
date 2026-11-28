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
