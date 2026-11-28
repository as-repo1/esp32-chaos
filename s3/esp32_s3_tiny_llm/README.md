# 🧠 ESP32-S3 On-Device LLM (N16R8 Local Inference)

Run a local **Llama 2 Transformer (260K parameters)** directly on your **ESP32-S3-DevKitC-1 N16R8** (8MB Octal PSRAM + 16MB Flash) with **1.3" I2C OLED display** and **hardware button**.

100% Offline. No Wi-Fi. Zero external API calls.

---

## 📌 Hardware Wiring

| Component | Pin | ESP32-S3 Pin | Notes |
| :--- | :--- | :--- | :--- |
| **OLED Display** | `SDA` | **GPIO 8** | Hardware I2C Data |
| **OLED Display** | `SCL` | **GPIO 6** | Hardware I2C Clock |
| **OLED Display** | `VCC` | **3.3V** | Power (3.3V) |
| **OLED Display** | `GND` | **GND** | Ground |
| **Push Button** | `Pin A` | **GPIO 7** (or 4 / 0) | Active LOW (`INPUT_PULLUP`) |
| **Push Button** | `Pin B` | **GND** | Common Ground |

---

## ⚙️ Arduino IDE Setup

1. Open **Arduino IDE**.
2. Go to **File > Preferences** and verify the ESP32 board URL is installed:
   ```
   https://espressif.github.io/arduino-esp32/package_esp32_index.json
   ```
3. Install required library from **Library Manager** (`Ctrl+Shift+I`):
   * **U8g2** (by Oliver)
4. Open the sketch:
   `esp32_s3_tiny_llm/esp32_s3_tiny_llm.ino`
5. Configure the board settings under the **Tools** menu:
   * **Board:** `ESP32S3 Dev Module`
   * **PSRAM:** `OPI PSRAM` ⚠️ *(CRITICAL for N16R8 8MB PSRAM)*
   * **Flash Size:** `16MB (128Mb)`
   * **Partition Scheme:** `16M Flash (3MB APP/9.9MB FATFS)` or `Huge APP (3MB No OTA)`
   * **USB CDC On Boot:** `Enabled` (for Serial logging)
   * **Port:** Choose your ESP32-S3 COM/ttyACM port
6. Click **Upload** (`Ctrl+U`).

---

## 🎮 How to Use

## 🎮 Interactive AI Text Adventure Game

The ESP32-S3 runs an interactive branching story console!

### Available Quests:
1. 🏰 **Dungeon Quest:** *The Secret Cave* (`Deep inside the cave, Lily found a glowing chest.`)
   * Choice A: `Open the chest`
   * Choice B: `Walk away safe`
2. 🚀 **Space Odyssey:** *The Alien Starship* (`The little robot scanned the dark starship.`)
   * Choice A: `Send radio signal`
   * Choice B: `Hide behind shield`
3. 🌲 **Magic Forest:** *The Talking Fox* (`A golden fox jumped out and asked for food.`)
   * Choice A: `Share sweet apple`
   * Choice B: `Ask secret path`
4. 💻 **Cyber Vault:** *The Locked Gate* (`The terminal screen flickered with red lights.`)
   * Choice A: `Override firewall`
   * Choice B: `Pull power cable`
5. 🐉 **Dragon's Peak:** *The Sleeping Beast* (`A big green dragon was sleeping on a pile of toys.`)
   * Choice A: `Sneak past claws`
   * Choice B: `Offer warm cookie`
6. 🌊 **Deep Ocean:** *The Sunken Temple* (`Underwater, a tiny fish pointed to a golden door.`)
   * Choice A: `Push door open`
   * Choice B: `Follow blue fish`

### How to Play with 1 Button:
1. **In Quest Select:**
   * **Click:** Cycle between the 6 quest categories.
   * **Hold (> 400ms):** Embark on the selected quest.
2. **During Scene Generation:**
   * The AI generates Chapter 1 in real time (~15 tokens/sec) on the OLED.
3. **In Decision Mode ("WHAT WILL YOU DO?"):**
   * The screen displays Option A and Option B with a highlighted box.
   * **Click:** Toggle selection between Choice A and Choice B.
   * **Hold (> 400ms):** Lock in your choice!
4. **Branching Continuation:**
   * The AI continues the story based on your exact choice and streams Chapter 2!

### 2. Custom Prompt Input via USB Serial:
* Open the **Serial Monitor** at **115200 baud**.
* Type any custom sentence or instruction (e.g. `A cat jumped over`) and press **Enter**.
* The ESP32 immediately encodes your prompt and starts generating the response live on both Serial and the OLED screen!
