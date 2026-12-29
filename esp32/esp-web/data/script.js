document.addEventListener('DOMContentLoaded', () => {
    // Elements
    const tempVal = document.getElementById('tempVal');
    const humVal = document.getElementById('humVal');
    const presVal = document.getElementById('presVal');
    
    const tempMeter = document.getElementById('tempMeter');
    const humMeter = document.getElementById('humMeter');
    const presMeter = document.getElementById('presMeter');
    
    const sdStatus = document.getElementById('sdStatus');
    const imageSelect = document.getElementById('imageSelect');
    const showImgBtn = document.getElementById('showImgBtn');
    const imgStatus = document.getElementById('imgStatus');

    // Max values for gauges
    const MAX_TEMP = 50;  // 50 C
    const MAX_HUM = 100;  // 100 %
    const MAX_PRES = 1100; // 1100 hPa

    const dashArray = 126; // Match the stroke-dasharray in CSS

    function setGauge(meter, value, max) {
        if (isNaN(value)) return;
        // Calculate offset (0 is full, 126 is empty)
        let percent = value / max;
        if (percent > 1) percent = 1;
        if (percent < 0) percent = 0;
        
        const offset = dashArray - (dashArray * percent);
        meter.style.strokeDashoffset = offset;
    }

    async function fetchSensorData() {
        try {
            const res = await fetch('/api/data');
            const data = await res.json();
            
            // Update Text
            tempVal.textContent = data.temperature.toFixed(1) + ' °C';
            humVal.textContent = data.humidity.toFixed(1) + ' %';
            presVal.textContent = data.pressure.toFixed(1) + ' hPa';
            
            // Update Gauges
            setGauge(tempMeter, data.temperature, MAX_TEMP);
            setGauge(humMeter, data.humidity, MAX_HUM);
            setGauge(presMeter, data.pressure, MAX_PRES);
            
            // Update SD Status
            if (data.sdOk) {
                sdStatus.textContent = "SD Status: OK";
                sdStatus.style.color = "#34d399"; // Green
            } else {
                sdStatus.textContent = "SD Status: ERROR";
                sdStatus.style.color = "#ef4444"; // Red
            }
            
        } catch (error) {
            console.error('Error fetching data:', error);
            sdStatus.textContent = "Disconnected";
            sdStatus.style.color = "#ef4444";
        }
    }

    async function loadImages() {
        try {
            const res = await fetch('/api/images');
            const data = await res.json();
            
            imageSelect.innerHTML = '<option value="">-- Select Image --</option>';
            
            if (data.images && data.images.length > 0) {
                data.images.forEach(img => {
                    const opt = document.createElement('option');
                    opt.value = img;
                    opt.textContent = img;
                    imageSelect.appendChild(opt);
                });
            } else {
                imageSelect.innerHTML = '<option value="">No images found on SD</option>';
            }
        } catch (error) {
            console.error('Error fetching images:', error);
            imageSelect.innerHTML = '<option value="">Failed to load images</option>';
        }
    }

    showImgBtn.addEventListener('click', async () => {
        const selected = imageSelect.value;
        if (!selected) {
            imgStatus.textContent = "Please select an image first.";
            imgStatus.style.color = "#ef4444";
            return;
        }
        
        imgStatus.textContent = "Sending...";
        imgStatus.style.color = "#94a3b8";
        
        try {
            const res = await fetch('/api/show_image?name=' + encodeURIComponent(selected));
            if (res.ok) {
                imgStatus.textContent = "Image sent to TFT!";
                imgStatus.style.color = "#34d399";
                setTimeout(() => imgStatus.textContent = "", 3000);
            } else {
                throw new Error("Server returned " + res.status);
            }
        } catch (error) {
            imgStatus.textContent = "Failed to send image.";
            imgStatus.style.color = "#ef4444";
        }
    });

    // Initial loads
    fetchSensorData();
    loadImages();

    // Poll every 15 seconds
    setInterval(fetchSensorData, 15000);
});
