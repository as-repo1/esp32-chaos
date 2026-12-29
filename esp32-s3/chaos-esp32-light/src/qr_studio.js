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
