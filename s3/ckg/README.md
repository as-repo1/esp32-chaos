# ESP32-S3 Ambilight Ecosystem — Code Knowledge Graph (CKG)

An ontology-driven Code Knowledge Graph mapping the architecture, hardware pinouts, FreeRTOS firmware routines, Web Studio frontend components, companion services, and communication protocols of the **Chaos ESP32-S3 Smart Cinema Ambilight & Lighting Ecosystem**.

---

## 📁 Repository Directory Structure

```
ckg/
├── README.md             # Master knowledge graph documentation & quickstart
├── index.html            # Zero-dependency interactive Visual Graph Explorer
├── schema.json           # JSON Schema (Draft 2020-12) for nodes, edges, & domains
├── nodes.json            # 30 ontology nodes across 6 distinct domains
├── edges.json            # 38 semantic directed relationships with hardware ports
├── graph.json            # Unified master graph (metadata, taxonomy, nodes, edges)
├── export_graph.py       # Query & validation CLI (Mermaid, DOT, Cytoscape exporter)
├── graph.mmd             # Mermaid diagram export
├── graph.dot             # Graphviz DOT graph export
├── graph.cyto.json       # Cytoscape.js format export
└── docs/                 # Architectural deep-dive specifications
    ├── hardware.md       # SoC pinouts, current limits, timing diagrams
    ├── firmware.md       # FreeRTOS superloop, RMT driver, ISR state machine
    ├── web_studio.md     # Cinema ambilight pipeline, Secure Context, Web Audio
    └── protocols.md      # WS2812B NRZ, WebSocket seg.i format, WLED JSON REST
```

---

## 📊 Graph Statistics

- **Total Nodes**: 30
- **Total Edges**: 38
- **Domains (6)**:
  1. `HARDWARE` (6 nodes): ESP32-S3 SoC, WS2812B Strip, HW-040 Encoder, SH1106 OLED, 5V PSU, USB-CDC.
  2. `FIRMWARE` (7 nodes): FreeRTOS loop, NeoPixel RMT driver, WebSocket server, REST API, Encoder ISR, OLED driver, WiFi manager.
  3. `WEB_STUDIO` (7 nodes): Cinema Ambilight Engine, Screen Capture, React App, WLED context, Web Audio FFT, Secure Context, Palette Studio.
  4. `COMPANION` (3 nodes): MPRIS Companion daemon, D-Bus service, Color Extractor.
  5. `PROTOCOLS` (4 nodes): WS2812B 800kHz NRZ, WebSocket Frame protocol (`seg.i`), WLED REST JSON, I2C 400kHz.
  6. `STATE_AND_CONFIG` (3 nodes): Hardware Pinout Config, Master Power & Brightness state, Cinema Calibration presets.

---

## 🚀 Quickstart & Interactive Visualization

### 1. Interactive Visual Explorer (`index.html`)
The graph includes a self-contained, standalone HTML5 Canvas visualizer with:
- Force-directed physics layout with drag-and-drop node manipulation.
- Zooming, panning, and automatic screen fitting.
- Domain filtering pills (`HARDWARE`, `FIRMWARE`, `WEB_STUDIO`, `COMPANION`, `PROTOCOLS`, `STATE_AND_CONFIG`).
- Real-time search by node ID, label, description, or source file.
- Node inspection drawer detailing file references, line ranges, attributes, incoming connections, and outgoing connections.

Open directly in any modern browser:
```bash
# Direct local file opening
xdg-open file:///home/chaos/coding/esp32/s3/ckg/index.html

# Or serve via existing local server
# http://localhost:8080/ckg/index.html
```

### 2. Graph CLI & Query Tool (`export_graph.py`)

#### Validate Schema & Referential Integrity
```bash
python3 ckg/export_graph.py --validate
```

#### Query Specific Node or Subsystem
```bash
# Query rotary encoder hardware & ISR routines
python3 ckg/export_graph.py --query rotary

# Query WS2812B driver and LED connections
python3 ckg/export_graph.py --query ws2812b

# Query ambilight capture pipeline
python3 ckg/export_graph.py --query ambilight
```

#### Export to Other Formats
```bash
# Export all formats (Mermaid, DOT, Cytoscape) to disk
python3 ckg/export_graph.py --export-all

# Print Mermaid flowchart to terminal
python3 ckg/export_graph.py --format mermaid

# Print Graphviz DOT to terminal
python3 ckg/export_graph.py --format dot

# Print Cytoscape JSON to terminal
python3 ckg/export_graph.py --format cytoscape
```

---

## 🏷️ Ontology Specification

### Node Taxonomy
| Node Type | Domain | Description |
|---|---|---|
| `Microcontroller` | HARDWARE | Central computing SoC (ESP32-S3) |
| `Actuator` | HARDWARE | Output devices (WS2812B LED strip) |
| `Sensor` | HARDWARE | Input devices (HW-040 rotary encoder) |
| `Display` | HARDWARE | Visual feedback display (SH1106 OLED) |
| `PowerSupply` | HARDWARE | 5V 2A external DC power rail |
| `CoreLoop` | FIRMWARE | FreeRTOS superloop scheduler |
| `Driver` | FIRMWARE | Low-level hardware abstraction (RMT NeoPixel, I2C OLED) |
| `Server` | FIRMWARE | Network endpoints (WebSocket port 81, HTTP port 80) |
| `InputHandler` | FIRMWARE | Hardware interrupt state machine for quadrature decoding |
| `UIComponent` | WEB_STUDIO | React frontend application components |
| `MediaCapture` | WEB_STUDIO | WebRTC display media capture and pixel extraction |
| `StateStore` | WEB_STUDIO | Centralized client state and websocket bridge |
| `AudioProcessor`| WEB_STUDIO | Web Audio API FFT frequency analyzer |
| `Daemon` | COMPANION | Background host service (MPRIS companion) |
| `Bus` | COMPANION | Inter-process communication bus (Linux D-Bus) |
| `WireProtocol` | PROTOCOLS | Physical layer signal encoding (WS2812 NRZ, I2C) |
| `NetworkProtocol`| PROTOCOLS | Application layer network protocol (WebSocket, REST) |
| `Configuration`| STATE_AND_CONFIG| Static pinout tables, runtime settings, profiles |

### Semantic Relationship Types
- `DRIVES_PIN`: Physical microcontroller pin driving a hardware component.
- `SIGNALS_PIN`: Hardware component sending electrical signals into MCU pins.
- `TRIGGERS_INTERRUPT`: Hardware edge triggering an ISR handler.
- `DISPATCHES`: FreeRTOS scheduling dispatching tasks.
- `UPDATES_BRIGHTNESS`: Modulating LED luminance scaling.
- `OUTPUTS_RMT_PULSES`: High-speed NRZ bitstreams generated via hardware RMT peripheral.
- `BROADCASTS_FRAMES`: Streaming RGB frames over WebSockets.
- `READS_BUS`: Host daemon inspecting playback metadata over D-Bus.
- `CAPTURES_STREAM`: Off-screen canvas extracting browser/system frames.
- `PACKETIZES_RGB`: Formatting boundary pixel samples into compact JSON arrays.

### Hardware Pin Allocation Quick Reference

| Peripheral | ESP32-S3 GPIO | Function |
| :--- | :--- | :--- |
| **WS2812B LEDs** | **GPIO 1** | 800kHz NRZ Serial Data (40mA drive capability) |
| **Rotary CLK** | **GPIO 4** | Falling edge interrupt (8ms refractory lockout debounce) |
| **Rotary DT** | **GPIO 5** | Direction sense (CW / CCW) |
| **Rotary SW** | **GPIO 7** | Tactile button (Mode 0: Play/Pause/Skip; Mode 1: Power/FX) |
| **OLED SCL** | **GPIO 6** | Hardware I2C Clock (400 kHz Fast Mode) |
| **OLED SDA** | **GPIO 8** | Hardware I2C Data (400 kHz Fast Mode) |
| **Power Rails** | **3V3 & 5V / VIN** | 3.3V logic pullups; 5.0V high-current LED rail |
| **Ground** | **GND** | Common ground across all modules |

---

## 📚 Deep Dive Documentation

- [Hardware Architecture & Pinouts](file:///home/chaos/coding/esp32/s3/ckg/docs/hardware.md)
- [Firmware Architecture & FreeRTOS Superloop](file:///home/chaos/coding/esp32/s3/ckg/docs/firmware.md)
- [Web Studio & Cinema Ambilight Engine](file:///home/chaos/coding/esp32/s3/ckg/docs/web_studio.md)
- [Communication & Signal Protocols Specification](file:///home/chaos/coding/esp32/s3/ckg/docs/protocols.md)
