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
