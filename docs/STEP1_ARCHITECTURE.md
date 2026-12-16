# IoT-Enabled Smart Agriculture Monitoring System — Step 1: Architecture & Components

> **Role:** Senior IoT Solutions Architect & Senior Full-Stack Developer  
> **Target Environment:** Indian Agricultural Fields (Weak WiFi / 2G–4G, High Heat/Humidity, Unreliable Grid Power)  
> **Budget Target:** `< ₹2,500` per Field Node | **Scale:** 1 to 100+ Farms

---

## 1. System Architecture — 5-Layer Field-to-Cloud Pipeline

### a) System Architecture Diagram

```mermaid
flowchart TB
    subgraph L1["Layer 1: Perception Layer (Field Node)"]
        SM["Capacitive Soil Moisture v1.2\n(GPIO 34 / ADC1)"]
        DHT["DHT22 Temp & Humidity\n(GPIO 4)"]
        LUX["BH1750 Light Sensor\n(I2C: GPIO 21/22)"]
        DS["DS18B20 Soil Temp\n(1-Wire: GPIO 13)"]
        PWR["6V 3W Solar + TP4056\n+ 18650 (2600mAh) + MT3608 5V"]
        REL["4-Ch 5V Opto-Relay Module\n(GPIO 26, 27, 25, 33)"]
        ACT["Actuators:\nPump | Fan | Grow Light | Buzzer"]
        REL --> ACT
    end

    subgraph L2["Layer 2: Edge / MCU Layer (ESP32-WROOM-32)"]
        SENS["30s Sensor Sampler\n(5-Burst Median + EMA Filter)"]
        EDGE["Local Rule Engine\n(Crop Thresholds in NVS)"]
        BUF["Offline Ring Buffer\n(LittleFS / RTC RAM)"]
        SLP["State-Aware Sleep\n(Deep Sleep if Idle / Modem Sleep if Active)"]
        SENS --> EDGE
        EDGE --> REL
        SENS --> BUF
    end

    subgraph L3["Layer 3: Network Layer"]
        WIFI["Primary: 2.4GHz WiFi\n(MQTT over TLS :8883)"]
        GSM["Fallback: SIM800L (2G) / A7670C (4G)\n(MQTT / HTTP REST Fallback)"]
    end

    subgraph L4["Layer 4: Cloud Layer"]
        BROKER["MQTT Broker\n(EMQX Cloud / HiveMQ)"]
        API["Backend Service\n(Node.js + Express + TypeScript)"]
        RULES["Cloud Rule Engine\n& Config Sync"]
        TSDB[("InfluxDB 2.x\nTime-Series Data")]
        META[("Firebase Firestore\nFarms, Crops, Users, Logs")]
        AUTH["Firebase Auth (Phone OTP)\n+ JWT"]
        ALERT["Alert Engine\n(Twilio WhatsApp/SMS + FCM Push)"]

        BROKER <--> API
        API <--> RULES
        API --> TSDB
        API <--> META
        API <--> AUTH
        RULES --> ALERT
    end

    subgraph L5["Layer 5: Application Layer"]
        WEB["React.js PWA Dashboard\n(Real-time Charts, Gauges, Map)"]
        FARMER["Farmer Mobile View\n(Hindi / English, Large Buttons)"]
        CTRL["Manual Override Controls\n(Pump / Fan / Light / Auto Mode)"]
    end

    SM & DHT & LUX & DS --> SENS
    PWR -.-> ESP32_PWR["3.3V Logic & 5V Relay Rail"]
    BUF --> WIFI
    BUF -.-> GSM
    WIFI & GSM <--> BROKER
    API <-->|"WebSockets (Socket.IO) + REST"| WEB
    WEB --- FARMER
    WEB --- CTRL
    ALERT -.->|"WhatsApp / SMS / Push"| FARMER
```

---

### Layer-by-Layer Engineering Design

#### Layer 1 — Perception Layer (Field Hardware & ESP32 Pinout)
- **Why Capacitive over Resistive Soil Moisture?** Resistive probes suffer electrolysis in wet Indian soils and corrode within 2–4 weeks. Capacitive sensors (v1.2/v2.0) have no exposed copper electrodes and last 1–2+ years when conformal-coated.
- **Why ADC1-Only Pins?** On ESP32, `ADC2` shares hardware with the WiFi radio and fails whenever WiFi is active. All analog sensors are strictly wired to `ADC1` (`GPIO 32, 34, 35`).
- **Relay Safety:** All 4 relay channels use safe, non-strapping GPIOs initialized `HIGH` (Active-LOW relay OFF) in `setup()` before configuring `OUTPUT`, preventing pump misfires on boot.

| Signal / Component | ESP32 Pin | Interface / Type | Notes |
| :--- | :--- | :--- | :--- |
| Capacitive Soil Moisture (AOUT) | `GPIO 34` | `ADC1_CH6` (Input-only) | Safe with WiFi; 0–3.3V scaled |
| Battery Voltage Monitor (100kΩ/100kΩ divider) | `GPIO 32` | `ADC1_CH4` | Monitors 18650 voltage (3.0V–4.2V) |
| LDR Analog Fallback (Optional) | `GPIO 35` | `ADC1_CH7` (Input-only) | Optional if BH1750 omitted |
| DHT22 Data | `GPIO 4` | Digital 1-Wire | External 10kΩ pull-up to 3.3V |
| BH1750 SDA / SCL | `GPIO 21` / `GPIO 22` | I2C (`0x23`) | Hardware I2C bus |
| DS18B20 Soil Temp Data | `GPIO 13` | Dallas 1-Wire | External 4.7kΩ pull-up to 3.3V |
| Relay 1 — Water Pump | `GPIO 26` | Digital Out (Active LOW) | Drives 5V relay -> AC contactor/pump |
| Relay 2 — Cooling/Exhaust Fan | `GPIO 27` | Digital Out (Active LOW) | Polyhouse/shed ventilation |
| Relay 3 — Grow Light | `GPIO 25` | Digital Out (Active LOW) | Supplemental lighting |
| Relay 4 — Buzzer / Field Alarm | `GPIO 33` | Digital Out (Active LOW) | Fault / dry-run / critical alert |
| SIM800L / 4G TX / RX / RST *(Optional)* | `GPIO 17` / `16` / `18` | `UART2` | Hardware Serial2 for cellular fallback |
| Status LED | `GPIO 2` | Digital Out | Built-in LED (heartbeat/WiFi status) |

#### Layer 2 — Edge / Microcontroller Layer (ESP32)
1. **Sampling & Upload Cadence:** Reads all sensors every **30 seconds**, buffers 2 readings, and uploads an aggregated JSON payload every **60 seconds** (cuts WiFi TX power & mobile data usage by 50%).
2. **Noise Filtering:** Each 30-second cycle takes a **5-sample burst** (100ms apart), discards min/max (**median filter**) to eliminate pump/relay EMI spikes, and applies an Exponential Moving Average (`alpha = 0.4`) for smooth readings.
3. **Offline Edge Automation:** Crop thresholds are persisted in ESP32 **NVS (`Preferences`)**. Even if WiFi/internet dies for days, the ESP32 autonomously toggles the pump, fan, and light using hysteresis and safety timers.
4. **State-Aware Power Management:**
   - **Idle (All relays OFF):** Uses **Deep Sleep (30s)** with `RTC_DATA_ATTR` memory. Wakes, samples (~200ms), goes back to sleep. On every 2nd wake (60s), enables WiFi, publishes MQTT telemetry, listens 1.5s for retained/queued control commands, then sleeps. Average draw: `~12–18 mA`.
   - **Active (Pump/Fan/Light ON):** Switches to **Modem Sleep** (keeps GPIOs latched and MQTT subscribed) so a farmer's emergency `STOP` command executes in `< 1s` and dry-run protection runs continuously.

#### Layer 3 — Network Layer
- **Primary:** 2.4GHz WiFi using **MQTT v3.1.1 over TLS (port 8883)** with compact JSON (~260 bytes/msg = `~11 MB/month` per node — runs effortlessly on 2G GPRS or weak 1-bar WiFi).
- **Fallback:** Optional **SIM800L (2G)** or **A7670C (4G LTE Cat-1)** modem via `UART2` using `TinyGSM`. If MQTT broker port 8883/1883 is blocked by a carrier/router, ESP32 automatically falls back to **HTTP POST** (`/api/v1/telemetry`) over port 443.
- **Reliability:** `KeepAlive = 60s`, `QoS 1` for control commands & alerts, **Last Will and Testament (LWT)** on `farm/{farmId}/status` so the dashboard flags an offline node within 90 seconds.

#### Layer 4 — Cloud Layer (Tech Stack Justification)
- **MQTT Broker:** **EMQX** (EMQX Cloud Serverless for MVP / Self-hosted Docker for 100+ farms; HiveMQ Cloud Free is a drop-in alternative). Supports 100k+ concurrent MQTT connections, ACL per `farmId`, and built-in rule bridges.
- **Backend Choice: Node.js + Express + TypeScript (Chosen over Python FastAPI)**
  - *Justification:* IoT monitoring is I/O-bound and event-driven (handling persistent MQTT subscriptions, Socket.IO real-time pushes to 100+ farmer dashboards, and async Twilio webhooks). Node.js handles high concurrent WebSocket + MQTT streams with minimal RAM (`~120MB` on a ₹500/mo VPS), and sharing TypeScript interfaces between Backend and React Frontend eliminates payload mismatches. *(If ML yield/disease prediction is added later, a lightweight Python microservice can consume from InfluxDB without rewriting the core ingestion pipeline.)*
- **Databases (Polyglot Persistence):**
  - **InfluxDB 2.x:** Purpose-built for time-series sensor metrics (30x compression, automatic 90-day retention & 1-hour downsampling for seasonal reports).
  - **Firebase Firestore:** Stores farm profiles, crop threshold presets, user roles, device registry, and actuator audit logs. Zero-ops and stays within free/low-cost tiers for 100+ farms.
- **Auth:** **Firebase Auth (Phone OTP + Email)** — Phone OTP is essential for Indian farmers who rarely use email. Backend verifies Firebase ID tokens and issues short-lived **JWTs** for API/Socket.IO sessions.
- **Alerts:** **Firebase Cloud Messaging (FCM)** for free push alerts + **Twilio WhatsApp / SMS** for critical faults (Pump dry-run, Temp > 42°C, Battery < 15%, Node offline > 10 min).

#### Layer 5 — Application Layer
- **React.js + Vite + TailwindCSS (PWA):** Installs like a native app on budget Android phones (`< 300KB` initial gzipped bundle for 2G/3G networks).
- **Visualizations:** Real-time gauges (Moisture, Temp, Humidity, Lux, Battery), 24h/7d/30d trend charts (`Recharts`), and multi-farm map view (`Leaflet` + OpenStreetMap — free, no Google Maps billing).
- **Farmer-First UX:** One-tap **हिन्दी / English** toggle (`react-i18next`), oversized 56px+ tactile buttons (`पंप चालू करें / Start Pump`), traffic-light status badges (Green/Amber/Red), and explicit `AUTO` vs `MANUAL` mode indicator.

---

### b) Round-Trip Data Flow Diagram (Sensor -> Cloud -> Dashboard -> Relay)

```mermaid
sequenceDiagram
    autonumber
    participant S as Field Sensors
    participant E as ESP32 Edge MCU
    participant M as EMQX MQTT Broker
    participant B as Node.js Backend & Rules
    participant DB as InfluxDB + Firestore
    participant UI as React Farmer Dashboard

    Note over S,E: Every 30s (Local Edge Loop)
    S->>E: Read Soil, DHT22, BH1750, DS18B20 (5-sample burst)
    E->>E: Median + EMA Filter & Plausibility Check
    E->>E: Evaluate Local Crop Thresholds (Offline-Safe)

    Note over E,DB: Every 60s (Telemetry Upload)
    E->>M: PUBLISH farm/001/sensors (QoS 1, JSON)
    M->>B: Forward Telemetry Event
    B->>DB: Write metrics to InfluxDB + update latest state
    B->>B: Run Cloud Rule Engine (check alerts/WhatsApp)
    B-->>UI: WebSocket push (sensor:update)
    UI->>UI: Update Gauges, Charts & Status Cards

    Note over UI,E: Manual Override Round Trip (Farmer Taps "Pump ON")
    UI->>B: POST /api/v1/farms/001/control {pump: "ON", mode: "MANUAL"}
    B->>B: Verify Firebase/JWT Auth + Safety Interlocks
    B->>M: PUBLISH farm/001/control (QoS 1, cmd_id)
    M->>E: Deliver Control Command (< 1s)
    E->>E: Switch GPIO 26 LOW (Pump Relay ON) + Start 20m Safety Timer
    E->>M: PUBLISH farm/001/ack {cmd_id, pump: "ON", status: "OK"}
    M->>B: Forward ACK
    B->>DB: Log Audit Trail in Firestore
    B-->>UI: WebSocket push (control:ack)
    UI->>UI: Button turns Green ("पंप चालू है / Pump Running")
```

---

## 2. Complete Bill of Materials (BOM) — India Pricing (INR)

### Core WiFi Field Node (Target: `< ₹2,500`)

| # | Component | Exact Model / Spec | Qty | Approx. Price (₹) | Purpose | India Buy Link |
| :-: | :--- | :--- | :-: | :-: | :--- | :--- |
| 1 | Microcontroller | ESP32 DevKit V1 (ESP-WROOM-32, 30-Pin, WiFi+BT) | 1 | ₹380 | Main MCU, edge logic, WiFi/MQTT | [Robu.in](https://robu.in/product/esp32-development-board-30-pin/) |
| 2 | Soil Moisture Sensor | Capacitive Soil Moisture Sensor v1.2 / v2.0 (3.3V–5V) | 1 | ₹140 | Corrosion-free volumetric soil moisture | [Robu.in](https://robu.in/product/capacitive-soil-moisture-sensor-v1-2/) |
| 3 | Air Temp & Humidity | DHT22 (AM2302) Digital Sensor Module | 1 | ₹250 | Ambient temperature (`±0.5°C`) & RH (`±2%`) | [Robu.in](https://robu.in/product/dht22-digital-temperature-and-humidity-sensor-module/) |
| 4 | Light Intensity Sensor | BH1750 (GY-302) Digital I2C Lux Sensor | 1 | ₹120 | Accurate 1–65535 Lux sunlight reading | [Robu.in](https://robu.in/product/gy-302-bh1750-bh1750fvi-light-intensity-illumination-module/) |
| 5 | Soil Temperature *(Optional)* | DS18B20 Waterproof Stainless Probe (1m) | 1 | ₹140 | Root-zone soil temperature (`-55°C to 125°C`) | [Robu.in](https://robu.in/product/ds18b20-waterproof-temperature-sensor-probe/) |
| 6 | Relay Module | 4-Channel 5V Optocoupler Relay Module (10A/250VAC) | 1 | ₹210 | Isolated switching for Pump, Fan, Light, Buzzer | [Robu.in](https://robu.in/product/4-channel-5v-relay-module-with-optocoupler/) |
| 7 | Demo Water Pump | 5V DC Mini Submersible Water Pump (or 5V Buzzer/Fan) | 1 | ₹150 | Prototype irrigation actuator (field uses AC contactor) | [Robu.in](https://robu.in/product/mini-dc-3-6v-micro-submersible-water-pump/) |
| 8 | Solar Panel | 6V 3W Polycrystalline Epoxy Solar Panel | 1 | ₹260 | Daytime battery recharge in open fields | [Robu.in](https://robu.in/product/6v-3w-solar-panel/) |
| 9 | Battery + Holder | 18650 Li-ion 3.7V 2600mAh Cell + 1S Holder | 1 | ₹220 | 3–4 days autonomy on cloudy days (with Deep Sleep) | [Robu.in](https://robu.in/product/bak-nmc-18650-2600mah-3c-li-ion-battery/) |
| 10 | Battery Charger | TP4056 USB-C 1A Li-ion Charger w/ DW01A Protection | 1 | ₹45 | Safe CC/CV solar charging + over-discharge cutoff | [Robu.in](https://robu.in/product/tp4056-1a-li-ion-lithium-battery-charging-module-with-current-protection-type-c/) |
| 11 | Voltage Boost & Diode | MT3608 2A DC-DC Step-Up (3.7V->5V) + 1N5819 Diode | 1 | ₹65 | Powers 5V relay coils + blocks solar reverse leakage | [Robu.in](https://robu.in/product/mt3608-2a-max-dc-dc-step-up-power-module/) |
| 12 | Weatherproof Box | IP65 ABS Junction Enclosure (158 × 90 × 60 mm) | 1 | ₹240 | Dust/rain/sun protection in Indian fields | [Robu.in](https://robu.in/product/abs-ip65-waterproof-junction-box-158x90x60mm/) |
| 13 | Passives & Wiring | 4.7kΩ, 10kΩ, 100kΩ Resistors, Perfboard, Cable Glands, Silicone Wire | 1 set | ₹180 | Pull-ups, battery voltage divider, waterproof glands | [Evelta](https://www.evelta.com/) |
| | **TOTAL CORE NODE** | | | **₹2,400** | **Under ₹2,500 budget constraint** | |

### Optional Field Add-Ons (As Needed per Farm)

| Component | Model | Approx. Price (₹) | When Required |
| :--- | :--- | :-: | :--- |
| 2G Cellular Fallback | SIM800L v2.0 (5V) + Antenna | ₹380 | Remote fields with no WiFi (BSNL/Airtel/Vi 2G) |
| 4G LTE Cat-1 Fallback | SIMCom A7670C / Quectel EC200U | ₹950 | Areas where 2G is phased out (Jio/Airtel 4G) |
| Heavy AC Pump Contactor | 230V AC 16A/25A Modular Contactor (L&T / Schneider) | ₹650 | Required to drive 1–5 HP agricultural borewell pumps safely |

---

## 3. MQTT Topic Structure & Production JSON Payloads

### Topic Design (Multi-Farm Scalable)
Replace `001` with `{farmId}` (e.g., `farm/mh_pune_001/sensors`). Broker ACLs restrict each ESP32 credential strictly to its own `farm/{farmId}/#` namespace.

| Topic | Direction | QoS | Retain | Purpose |
| :--- | :--- | :-: | :-: | :--- |
| `farm/001/sensors` | ESP32 -> Cloud | `1` | `false` | 1-minute aggregated telemetry payload |
| `farm/001/control` | Cloud -> ESP32 | `1` | `false` | Manual override commands (`pump`, `fan`, `light`, `buzzer`, `mode`) |
| `farm/001/status` | ESP32 -> Cloud | `1` | `true` | Online heartbeat & LWT offline notification |
| `farm/001/config` | Cloud -> ESP32 | `1` | `true` | Crop threshold updates synced to ESP32 NVS |
| `farm/001/ack` | ESP32 -> Cloud | `1` | `false` | Command execution confirmation + current actuator states |

### Sample JSON Payloads (Ready for Step 2 Firmware & Backend)

#### 1. Sensor Telemetry — `farm/001/sensors`
```json
{
  "farm_id": "001",
  "node_id": "esp32_field_a1",
  "ts": 1797340836,
  "seq": 1042,
  "sensors": {
    "soil_moisture_pct": 28.4,
    "soil_moisture_raw": 2740,
    "air_temp_c": 34.6,
    "air_humidity_pct": 52.1,
    "light_lux": 42150,
    "soil_temp_c": 27.8
  },
  "actuators": {
    "pump": "ON",
    "fan": "OFF",
    "light": "OFF",
    "buzzer": "OFF",
    "mode": "AUTO"
  },
  "health": {
    "battery_v": 3.92,
    "battery_pct": 78,
    "rssi_dbm": -74,
    "net": "WIFI",
    "free_heap": 184320,
    "uptime_s": 86400
  }
}
```

#### 2. Control Command — `farm/001/control`
```json
{
  "cmd_id": "cmd_20261215_185036_91",
  "ts": 1797340840,
  "issued_by": "farmer_uid_9821",
  "mode": "MANUAL",
  "actions": {
    "pump": "ON",
    "fan": "OFF",
    "light": "OFF",
    "buzzer": "OFF"
  },
  "duration_sec": 900
}
```
> *Note: `duration_sec` enforces an automatic shutoff even if the farmer's phone loses internet right after turning the pump ON.*

#### 3. Device Status / LWT — `farm/001/status`
- **Online (Published on connect, Retained):**
```json
{
  "farm_id": "001",
  "node_id": "esp32_field_a1",
  "online": true,
  "fw_version": "1.0.0",
  "crop_profile": "tomato",
  "ip": "192.168.1.42",
  "ts": 1797340800
}
```
- **Offline (Broker LWT on unexpected disconnect, Retained):**
```json
{
  "farm_id": "001",
  "node_id": "esp32_field_a1",
  "online": false,
  "reason": "LWT_DISCONNECT"
}
```

#### 4. Dynamic Crop Config Sync — `farm/001/config`
```json
{
  "config_version": 4,
  "crop_profile": "tomato",
  "thresholds": {
    "soil_moisture_low": 35,
    "soil_moisture_high": 65,
    "air_temp_high": 34.0,
    "air_temp_low": 29.0,
    "light_lux_low": 250,
    "light_lux_high": 600,
    "soil_temp_high": 32.0
  },
  "safety": {
    "max_pump_runtime_sec": 1200,
    "dry_run_check_sec": 300,
    "dry_run_min_delta_pct": 2.0
  },
  "intervals": {
    "read_sec": 30,
    "upload_sec": 60
  }
}
```

#### 5. Command Acknowledgment — `farm/001/ack`
```json
{
  "cmd_id": "cmd_20261215_185036_91",
  "farm_id": "001",
  "status": "APPLIED",
  "mode": "MANUAL",
  "actuators": {
    "pump": "ON",
    "fan": "OFF",
    "light": "OFF",
    "buzzer": "OFF"
  },
  "ts": 1797340841
}
```

---

## 4. Crop-Agnostic Decision Logic Table

All automation uses **hysteresis (deadband)** to prevent rapid relay chattering and extends relay/pump life. Thresholds are loaded dynamically from `farm/001/config` into ESP32 NVS.

### Core Rule & Hysteresis Matrix (Default Baseline Profile)

| Parameter | Trigger Condition (ON) | Recovery Condition (OFF) | Actuator Action | Priority | Alert Channel |
| :--- | :--- | :--- | :--- | :-: | :--- |
| **Soil Moisture** | `< soil_moisture_low` (Default: `30%`) | `>= soil_moisture_high` (Default: `60%`) | Water Pump `ON` -> `OFF` | P1 | Push (Info) |
| **Air Temperature** | `> air_temp_high` (Default: `35.0°C`) | `<= air_temp_low` (Default: `30.0°C`) | Exhaust Fan `ON` -> `OFF` | P2 | Push + WhatsApp if `> 42°C` |
| **Air Humidity** | `> 85%` AND `Temp > 28°C` (Fungal risk) | `<= 70%` | Exhaust Fan `ON` -> `OFF` | P2 | Push (Warning) |
| **Light Intensity** | `< light_lux_low` (`200 Lux`) during `06:00–20:00` | `>= light_lux_high` (`500 Lux`) or night window | Grow Light `ON` -> `OFF` | P3 | None |
| **Soil Temperature** | `> soil_temp_high` (Default: `33.0°C`) | `<= 29.0°C` | Alert + Cooling Pulse (if moisture `< 50%`) | P2 | Push (Warning) |
| **Pump Max Runtime** | Pump `ON` continuously `>= 20 min` (`1200s`) | Manual reset or 30 min cooldown | Force Pump `OFF`, Buzzer `ON` (10s) | **P0** | WhatsApp + SMS |
| **Pump Dry-Run** | Pump `ON` for `5 min` AND moisture rise `< 2%` | Manual inspection & reset | Force Pump `OFF`, Lockout, Buzzer `ON` | **P0** | WhatsApp + SMS |
| **Sensor Fault** | `NaN` or out-of-bounds (`Temp < -10 / > 65°C`, `ADC < 100 / > 4050`) for 3 consecutive reads | 2 valid consecutive reads | Disable auto-action for affected actuator, Buzzer pulse | **P0** | Push + WhatsApp |
| **Low Battery** | `battery_v < 3.40V` (`< 15%`) | `battery_v >= 3.75V` (`>= 50%`) | Force all non-critical relays `OFF`, Deep Sleep 5 min | **P0** | SMS + Push |

### Crop-Agnostic Presets (Hot-Swappable from Dashboard)

| Crop Profile | Soil Moisture ON / OFF | Air Temp Fan ON / OFF | Light Lux ON / OFF | Soil Temp Alert |
| :--- | :-: | :-: | :-: | :-: |
| **Wheat (गेहूँ)** | `< 28%` / `>= 55%` | `> 32°C` / `<= 27°C` | `< 200` / `>= 500` | `> 28°C` |
| **Rice / Paddy (धान)** | `< 65%` / `>= 85%` | `> 36°C` / `<= 31°C` | `< 200` / `>= 500` | `> 34°C` |
| **Tomato (टमाटर)** | `< 35%` / `>= 65%` | `> 34°C` / `<= 29°C` | `< 250` / `>= 600` | `> 32°C` |
| **Cotton (कपास)** | `< 25%` / `>= 50%` | `> 38°C` / `<= 33°C` | `< 200` / `>= 500` | `> 35°C` |
| **Custom** | User-defined (`10–90%`) | User-defined (`15–50°C`) | User-defined | User-defined |

---

## 5. Full Project Folder Structure (Monorepo)

```text
smart-agriculture-iot/
├── docs/
│   ├── STEP1_ARCHITECTURE.md          # This specification
│   ├── wiring-diagram.png             # Fritzing / KiCad schematic (Step 2)
│   └── api-spec.yaml                  # OpenAPI 3.0 spec
│
├── firmware/                          # PlatformIO / ESP32 C++ Project
│   ├── platformio.ini                 # ESP32 board, ArduinoJson, PubSubClient, TinyGSM
│   ├── include/
│   │   ├── config.h                   # Pin definitions, default intervals, firmware version
│   │   ├── secrets.example.h          # WiFi SSID, MQTT creds, TLS Root CA template
│   │   └── types.h                    # SensorReading, CropThresholds, ActuatorState structs
│   └── src/
│       ├── main.cpp                   # State machine: init -> sample -> decide -> sync -> sleep
│       ├── sensors/
│       │   ├── sensor_manager.cpp     # Orchestrates 5-burst median + EMA filter
│       │   ├── soil_moisture.cpp      # ADC1 calibration (dry/wet raw -> %)
│       │   ├── dht22_driver.cpp       # Air temp/humidity with retry
│       │   ├── bh1750_driver.cpp      # I2C lux reader
│       │   └── ds18b20_driver.cpp     # 1-Wire soil temp reader
│       ├── control/
│       │   ├── relay_controller.cpp   # Safe Active-LOW GPIO + max-runtime & dry-run guards
│       │   └── local_rule_engine.cpp  # Offline hysteresis engine
│       ├── storage/
│       │   ├── nvs_config.cpp         # Persists crop thresholds across reboots/deep sleep
│       │   └── offline_buffer.cpp     # LittleFS circular queue for missed readings
│       ├── network/
│       │   ├── wifi_manager.cpp       # Reconnect with exponential backoff + captive portal
│       │   ├── gsm_fallback.cpp       # Optional SIM800L/A7670C TinyGSM transport
│       │   ├── mqtt_client.cpp        # MQTTS publish/subscribe + LWT + ACK
│       │   └── http_fallback.cpp      # REST POST fallback if MQTT blocked
│       └── power/
│           └── sleep_manager.cpp      # State-aware Deep Sleep / Modem Sleep + battery ADC
│
├── backend/                           # Node.js + Express + TypeScript
│   ├── package.json
│   ├── tsconfig.json
│   ├── .env.example
│   └── src/
│       ├── server.ts                  # Express + Socket.IO bootstrap
│       ├── config/
│       │   ├── env.ts                 # Zod-validated env vars
│       │   ├── influxdb.ts            # InfluxDB 2.x client
│       │   ├── firebase.ts            # Firebase Admin SDK (Auth + Firestore + FCM)
│       │   └── mqtt.ts                # EMQX/HiveMQ broker connection
│       ├── mqtt/
│       │   ├── subscriber.ts          # Listens to farm/+/sensors, status, ack
│       │   └── publisher.ts           # Publishes farm/{id}/control & config
│       ├── services/
│       │   ├── telemetry.service.ts   # Writes/queries InfluxDB time-series
│       │   ├── ruleEngine.service.ts  # Cloud-side threshold & anomaly evaluation
│       │   ├── alert.service.ts       # Twilio WhatsApp/SMS + FCM with cooldown dedup
│       │   └── cropProfile.service.ts # Crop presets & NVS config sync
│       ├── routes/
│       │   ├── auth.routes.ts         # Firebase token exchange -> JWT
│       │   ├── farms.routes.ts        # CRUD farms, nodes, crop profiles
│       │   ├── telemetry.routes.ts    # Historical charts + HTTP fallback ingestion
│       │   └── control.routes.ts      # Manual relay override endpoints
│       ├── middleware/
│       │   ├── auth.middleware.ts     # JWT verification + farm ownership check
│       │   └── rateLimit.middleware.ts
│       └── sockets/
│           └── realtime.socket.ts     # Room-per-farm (`farm:001`) live updates
│
├── frontend/                          # React.js + Vite + TailwindCSS + PWA
│   ├── package.json
│   ├── vite.config.ts                 # vite-plugin-pwa for offline mobile install
│   └── src/
│       ├── main.tsx
│       ├── App.tsx
│       ├── i18n/
│       │   ├── index.ts               # react-i18next setup
│       │   ├── en.json                # English labels
│       │   └── hi.json                # Hindi (हिन्दी) farmer-friendly labels
│       ├── hooks/
│       │   ├── useFarmSocket.ts       # Socket.IO live sensor & ACK stream
│       │   └── useAuth.ts             # Firebase Phone OTP auth state
│       ├── components/
│       │   ├── SensorGaugeCard.tsx    # Color-coded radial gauge
│       │   ├── TelemetryChart.tsx     # 24h / 7d / 30d Recharts line graph
│       │   ├── ControlPanel.tsx       # Big Hindi/English Pump/Fan/Light buttons
│       │   ├── FarmMapView.tsx        # Leaflet map for 100+ farms
│       │   ├── CropProfileSelector.tsx# One-tap crop threshold switcher
│       │   └── OfflineBanner.tsx      # Shows Node/Network health status
│       └── pages/
│           ├── LoginPage.tsx          # Phone OTP login
│           ├── FarmerDashboard.tsx    # Simplified big-button farmer view
│           ├── AnalyticsPage.tsx      # Detailed historical charts & CSV export
│           └── FleetAdminPage.tsx     # Multi-farm overview (100+ farms)
│
└── infra/
    ├── docker-compose.yml             # Local/VPS stack: EMQX + InfluxDB + Backend + Nginx
    ├── emqx/
    │   └── acl.conf                   # Per-farm MQTT topic isolation
    └── nginx/
        └── default.conf               # Reverse proxy + SSL (Let's Encrypt)
```

---

## 6. Risk & Fallback Plan (Field-Hardened Engineering)

| Failure Scenario | Detection Mechanism | Automated Fallback & Recovery | Farmer Notification |
| :--- | :--- | :--- | :--- |
| **1. WiFi / Router Failure or Weak 2G Signal** | WiFi RSSI `< -88 dBm` or MQTT disconnect > 15s | 1. **Local Rule Engine** continues irrigating autonomously using NVS thresholds.<br>2. Unsent payloads queue in **LittleFS circular buffer** (holds up to 72 hours / 4,320 records).<br>3. Reconnect uses exponential backoff (`5s -> 10s -> 30s -> 60s`).<br>4. If GSM module installed, switches to SIM800L/A7670C; if MQTT port blocked, falls back to **HTTP POST**. | Broker LWT fires after 90s -> Dashboard shows **"Offline (Auto-Mode Active)"**; WhatsApp alert if offline `> 15 min`. |
| **2. Sensor Failure (Cut Wire, Water Ingression, Drift)** | `NaN` from DHT22/BH1750, DS18B20 `-127°C`, or Soil ADC `< 100` / `> 4050` for 3 consecutive reads | 1. Mark sensor as `FAULTY` in JSON payload.<br>2. **Fail-Safe:** Immediately halt auto-triggering for the dependent actuator (e.g., broken soil sensor will NEVER blindly flood the crop).<br>3. Sound 3 short buzzer beeps locally. | Immediate Push + WhatsApp alert: *"Soil sensor fault on Farm 001 — check probe wiring."* |
| **3. Solar / Power Failure (Monsoon / Cloudy Week)** | Battery voltage divider on `GPIO 32` drops below `3.50V` (Warning) / `3.40V` (Critical) | 1. `< 3.55V`: Extend upload interval from 1 min -> 5 min.<br>2. `< 3.40V`: Enter **Survival Mode** — turn OFF non-critical relays, disable WiFi, Deep Sleep 15 min.<br>3. TP4056 DW01A cuts battery at `2.5V` to prevent cell damage.<br>4. Auto-recovers when solar charges battery `>= 3.75V`. | Low-battery SMS/WhatsApp alert at `20%` and `15%`. |
| **4. Pump Dry-Run / Pipe Burst / Stuck Relay** | Pump ON for `5 min` with `< 2%` moisture increase, OR continuous runtime `>= 20 min` | 1. Firmware hard-kills Pump Relay (`GPIO 26 HIGH`), locks out auto-restart until acknowledged.<br>2. Hardware **ESP32 Task Watchdog Timer (TWDT, 30s)** reboots MCU if firmware hangs; relays default `OFF` on boot.<br>3. Physical 3-way manual bypass switch (Auto / Off / Force On) wired in parallel at pump starter box. | **P0 Critical Alert** via WhatsApp + SMS + Local Buzzer. |
| **5. Cloud / MQTT Broker Outage** | Broker unreachable from field node | Edge node operates 100% independently; buffers data in LittleFS and batch-flushes to InfluxDB once broker returns. | Cloud uptime monitor (UptimeRobot/Healthcheck) alerts ops admin. |
