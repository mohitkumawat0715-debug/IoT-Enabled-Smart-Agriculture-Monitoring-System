# IoT-Enabled Smart Agriculture Monitoring System — Step 2: Wiring & Safety

> **Role:** Senior Embedded Hardware Engineer + Senior IoT Developer  
> **Safety Standard:** 3.3V Logic Protection, Galvanic Opto-Isolation, Field-Safe 220V AC Isolation  
> **Target Audience:** Field Technician, Local Electrician, and 10th-Class Student

---

> **CRITICAL SAFETY WARNING — READ BEFORE WIRING**
> - **DANGER — 220V AC CAN KILL:** Never touch AC terminals while power is ON. Always switch OFF the main MCB and verify with a neon line tester before touching any AC wire.
> - **3.3V LOGIC ONLY:** ESP32 GPIOs are **NOT 5V tolerant**. Connecting 5V directly to any ESP32 GPIO pin will permanently destroy the microcontroller.
> - **12mA GPIO LIMIT:** Never drive motors, pumps, buzzers, or relay coils directly from an ESP32 GPIO pin.

---

## 1. Final Conflict-Free ESP32 Pin Mapping Table

### Conflict Resolution Note
In the initial draft, `GPIO 21` and `GPIO 22` were assigned to both **Relay IN3/IN4** and **BH1750 I2C (SDA/SCL)**.  
**Resolution:** Hardware I2C (`BH1750`) stays on ESP32's default I2C pins (`GPIO 21 = SDA`, `GPIO 22 = SCL`), and all **4 Relay channels** are moved to clean, non-strapping GPIOs **`GPIO 23, 25, 26, 27`**. Strapping pins **`GPIO 0, 2, 12, 15`** are **NOT** used for any sensor or relay.

| Component | Component Pin | ESP32 Pin | Voltage | Wire Color (Std) | Notes / Protection |
| :--- | :--- | :--- | :-: | :--- | :--- |
| **DHT22** (Air Temp/RH) | `VCC` | `3V3` | `3.3V` | Red | Regulated 3.3V rail |
| **DHT22** | `DATA` | `GPIO 4` | `3.3V` | Yellow | **Mandatory `10kΩ` pull-up resistor** to `3.3V` |
| **DHT22** | `GND` | `GND` | `0V` | Black | Common DC Ground |
| **Soil Moisture v1.2** | `VCC` | `3V3` | `3.3V` | Red | **MUST be 3.3V (NOT 5V)** so AOUT `<= 3.3V` |
| **Soil Moisture v1.2** | `AOUT` | `GPIO 34` | `0–3.3V` | Green | `ADC1_CH6` (Input-only, WiFi-safe) |
| **Soil Moisture v1.2** | `GND` | `GND` | `0V` | Black | Common DC Ground |
| **LDR Module** *(Optional)* | `VCC` | `3V3` | `3.3V` | Red | Power at 3.3V so AOUT stays `<= 3.3V` |
| **LDR Module** | `AOUT` | `GPIO 35` | `0–3.3V` | Blue | `ADC1_CH7` (Input-only, WiFi-safe) |
| **LDR Module** | `GND` | `GND` | `0V` | Black | Common DC Ground |
| **BH1750** (Digital Lux) | `VCC` | `3V3` | `3.3V` | Red | Hardware I2C sensor (`0x23`) |
| **BH1750** | `SDA` | `GPIO 21` | `3.3V` | Orange | Default ESP32 I2C Data (conflict resolved) |
| **BH1750** | `SCL` | `GPIO 22` | `3.3V` | White | Default ESP32 I2C Clock (conflict resolved) |
| **BH1750** | `GND` / `ADDR` | `GND` | `0V` | Black | `ADDR` to `GND` sets I2C address `0x23` |
| **DS18B20** (Soil Temp) | `VCC` (Red) | `3V3` | `3.3V` | Red | Waterproof 1m stainless probe |
| **DS18B20** | `DATA` (Yellow) | `GPIO 5` | `3.3V` | Yellow | **Mandatory `4.7kΩ` pull-up** to `3.3V` (also keeps `GPIO 5` HIGH at boot — boot-safe) |
| **DS18B20** | `GND` (Black) | `GND` | `0V` | Black | Common DC Ground |
| **Battery Monitor** | Divider Midpoint | `GPIO 32` | `0–2.1V` | Purple | `ADC1_CH4`: `100kΩ` (Bat+) + `100kΩ` (GND) |
| **4-Ch Relay Module** | `VCC` (Logic) | `3V3` | `3.3V` | Red | Logic side ONLY (keeps `IN1–IN4 <= 3.3V`) |
| **4-Ch Relay Module** | `IN1` (Water Pump) | `GPIO 23` | `3.3V` | Brown | Active-LOW (`LOW = ON`, `HIGH = OFF`) |
| **4-Ch Relay Module** | `IN2` (Exhaust Fan) | `GPIO 25` | `3.3V` | Grey | Active-LOW (`LOW = ON`, `HIGH = OFF`) |
| **4-Ch Relay Module** | `IN3` (Grow Light) | `GPIO 26` | `3.3V` | Purple | Active-LOW (`LOW = ON`, `HIGH = OFF`) |
| **4-Ch Relay Module** | `IN4` (Buzzer/Spare) | `GPIO 27` | `3.3V` | Blue | Active-LOW (`LOW = ON`, `HIGH = OFF`) |
| **4-Ch Relay Module** | `JD-VCC` | **Isolated 5V+** | `5.0V` | Thick Red | **REMOVE JD-VCC/VCC JUMPER!** Separate 5V coil rail |
| **4-Ch Relay Module** | `GND` (Coil side) | **Isolated 5V-** | `0V` | Thick Black | Connect ONLY to Relay 5V supply GND (not ESP32 GND) |
| **SIM800L / 4G** *(Optional)* | `TXD` / `RXD` | `GPIO 16` / `17` | `3.3V` | White/Green | `UART2` (`RX2=16`, `TX2=17`); use 1kΩ/2kΩ divider on SIM800L TX if 5V |

> **Note on `GPIO 23, 25, 26, 27`:** None of these are boot strapping pins. In firmware `setup()`, immediately write `digitalWrite(pin, HIGH)` **before** `pinMode(pin, OUTPUT)` so relays stay cleanly OFF during power-up.

---

## 2. Wiring Diagrams (Individual ASCII + Combined Full System + Technician Guide)

### 2.1 Component-Specific ASCII Wiring Diagrams

#### a) DHT22 (Temp & Humidity) — Max Cable Length: 20m (Shielded 3-Core)
```text
                    +3.3V (ESP32)
                       |
                       +-------+
                       |       |
                       |    [10kΩ]  <-- Pull-up Resistor (Required!)
                       |       |
   +-------------+     |       |
   |   DHT22     |     |       |
   |  (AM2302)   |     |       |
   | 1:VCC  -----+-----+       |
   | 2:DATA -----+-------------+-----> ESP32 GPIO 4
   | 3:NC   (Leave Empty)
   | 4:GND  -----+-------------------> ESP32 GND
   +-------------+
```

#### b) Capacitive Soil Moisture Sensor v1.2 — Calibration Included
```text
   +------------------------+
   | Capacitive Soil v1.2   |
   |  VCC  -----------------+--------> ESP32 3V3  (NEVER 5V!)
   |  GND  -----------------+--------> ESP32 GND
   |  AOUT -----------------+--------> ESP32 GPIO 34 (ADC1_CH6)
   +------------------------+
```
- **ESP32 12-Bit ADC Calibration Values (`0–4095`, `ADC_11db` attenuation):**
  - **Dry (Probe held in dry air):** `DRY_RAW = 3050` (typical range `2900–3200` -> `0%`)
  - **Wet (Probe dipped in water up to white line):** `WET_RAW = 1350` (typical range `1200–1500` -> `100%`)
  - **Formula:** `moisture_pct = constrain(map(raw, 3050, 1350, 0, 100), 0, 100)`
  - *Note:* Always calibrate each probe once in a cup of water before field burial and store `DRY_RAW` / `WET_RAW` in NVS.

#### c) LDR Module (Analog) & BH1750 (Digital I2C Lux)
```text
   +---------------+                    +---------------+
   |  LDR Module   |                    |  BH1750 (I2C) |
   |  VCC ---------+--> ESP32 3V3       |  VCC ---------+--> ESP32 3V3
   |  GND ---------+--> ESP32 GND       |  GND ---------+--> ESP32 GND
   |  AOUT --------+--> ESP32 GPIO 35   |  ADDR --------+--> ESP32 GND (Addr 0x23)
   |  DOUT (NC)    |                    |  SDA ---------+--> ESP32 GPIO 21
   +---------------+                    |  SCL ---------+--> ESP32 GPIO 22
                                        +---------------+
```

#### d) DS18B20 Waterproof Soil Temperature Probe
```text
                    +3.3V (ESP32)
                       |
                       +-------+
                       |       |
                       |   [4.7kΩ]  <-- Pull-up Resistor (Required!)
   +---------------+   |       |
   | DS18B20 Probe |   |       |
   |  RED   (VCC) -+---+       |
   |  YEL  (DATA) -+-----------+-----> ESP32 GPIO 5
   |  BLK   (GND) -+-----------------> ESP32 GND
   +---------------+
```

#### e) 4-Channel Opto-Isolated Relay Module (JD-VCC Isolation)
```text
   ESP32 SIDE (3.3V Logic)              RELAY BOARD                 ISOLATED 5V COIL SUPPLY
   -----------------------       +-----------------------+          -----------------------
   ESP32 3V3  ------------------>| VCC (Logic)           |
   ESP32 GPIO 23 --------------->| IN1 (Pump)    [REMOVE |
   ESP32 GPIO 25 --------------->| IN2 (Fan)      JUMPER]|
   ESP32 GPIO 26 --------------->| IN3 (Light)           |
   ESP32 GPIO 27 --------------->| IN4 (Buzzer)   JD-VCC |<-------- Isolated 5V+ (2A Fuse)
   (DO NOT connect ESP32 GND     |                  GND  |<-------- Isolated 5V- (GND)
    to Relay GND for full        +-----------------------+
    optical isolation!)
```
> **Note for Weak-Trigger Relay Boards:** On some clones with two LEDs in series (PC817 + Red indicator LED), `3.3V` logic `VCC` may be borderline. If a relay LED lights dimly but doesn't click, insert a **ULN2003A** driver IC (`₹15`) between `GPIO 23, 25, 26, 27` and `IN1–IN4`, and power Relay `VCC` from `5V`.

#### f) Safe Actuator Wiring: 12V DC Pump vs 220V AC Borewell Pump

**Option 1 — 12V DC Pump (Prototype / Small Polyhouse)**
```text
   12V+ Battery/Adapter ---> [5A Fuse] ---> Relay 1 COM
                                            Relay 1 NO  ---+---> (+) 12V DC Pump
                                                           |
                                                      [1N5408]  <-- Flyback Diode (Band/Cathode to +)
                                                           |
   12V- GND -----------------------------------------------+---> (-) 12V DC Pump
```

**Option 2 — 220V AC Agricultural Pump (DANGER — HIGH VOLTAGE BOX)**
```text
   220V AC LIVE (Red, 1.5 sq mm)
     |
     +---> [16A C-Curve MCB] ---> [30mA RCCB] --+---> Contactor Main L1 ---> Motor LIVE
     |                                          |
     +---> [2A Control Fuse] ---> Relay 1 COM   |
                                  Relay 1 NO ---+---> Contactor Coil A1
                                                |      (Add RC Snubber: 100Ω 2W + 0.1µF X2
                                                |       across A1 & A2)
   220V AC NEUTRAL (Black, 1.5 sq mm) ----------+---> Contactor Coil A2
                                                +---> Contactor Main L2 ---> Motor NEUTRAL

   EARTH (Green, 2.5 sq mm) ------------------------> Pump Motor Metal Body & Earth Pit (<5Ω)
```

---

### 2.2 Combined Full System Wiring Diagram (Mermaid)

```mermaid
flowchart LR
    subgraph PWR["Power Supply Stage"]
        SOL["6V 3W Solar Panel\n+ 1N5819 Diode"] --> TP["TP4056 Charger\n+ 18650 (3.7V)"]
        ADP["12V 2A Adapter / Battery"] --> B1["LM2596 Buck #1\n(5.0V Logic + 1A Fuse)"]
        ADP --> B2["LM2596 Buck #2\n(5.0V Isolated Relay + 2A Fuse)"]
    end

    subgraph MCU["ESP32 DevKit V1 (3.3V Logic)"]
        ESP["ESP32-WROOM-32\nVIN=5V | 3V3=3.3V"]
    end

    subgraph SENS["Sensors (All Powered from 3.3V)"]
        DHT["DHT22 -> GPIO 4\n(10kΩ Pull-up)"]
        SOIL["Soil v1.2 -> GPIO 34"]
        LDR["LDR -> GPIO 35"]
        BH["BH1750 -> GPIO 21/22"]
        DS["DS18B20 -> GPIO 5\n(4.7kΩ Pull-up)"]
    end

    subgraph RELAY["4-Ch Opto-Relay (Jumper REMOVED)"]
        R1["IN1 (GPIO 23) -> Pump"]
        R2["IN2 (GPIO 25) -> Fan"]
        R3["IN3 (GPIO 26) -> Light"]
        R4["IN4 (GPIO 27) -> Buzzer"]
    end

    subgraph HV["DANGER: 220V AC BOX (Isolated)"]
        MCB["16A MCB + 30mA RCCB"] --> CONT["230V AC 16A Contactor\n+ RC Snubber + MOV"] --> PUMP["220V AC Borewell Pump\n+ Copper Earthing"]
    end

    B1 -->|"5V + 470µF Cap"| ESP
    TP -.->|"Solar Mode: MT3608 5V"| ESP
    SENS <-->|"3.3V Signals + Common GND"| ESP
    ESP -->|"3.3V VCC + IN1..IN4"| RELAY
    B2 -->|"Isolated 5V -> JD-VCC & GND"| RELAY
    R1 -->|"Dry Contact (2A Fuse)"| CONT
```

---

### 2.3 Fritzing-Style Step-by-Step Guide (For 10th-Class Student / Electrician)

1. **Prepare Two Separate Boxes:** Mount **Box A (Low-Voltage DC Box)** for ESP32, Buck Converters, and Sensors. Mount **Box B (High-Voltage AC Box)** at least `15 cm` away for MCB, RCCB, and Contactor.
2. **Set Buck Converter Voltages BEFORE Connecting ESP32:**
   - Connect `12V` input to **LM2596 Buck #1** and **LM2596 Buck #2**.
   - Use a multimeter on the output terminals and turn the brass screw until BOTH read exactly **`5.00V`**. **NEVER connect ESP32 before checking with a multimeter!**
3. **Wire ESP32 Power:** Connect Buck #1 `5V+` through a **`1A Fuse`** and **`1N5819` Schottky diode** to ESP32 **`VIN`**, and Buck #1 `GND` to ESP32 **`GND`**. Place a **`470µF 16V`** electrolytic capacitor across `VIN` and `GND` (absorbs WiFi TX current spikes).
4. **Create Common 3.3V & GND Rails on Perfboard/Terminal Block:** Run one red wire from ESP32 `3V3` to a 6-way terminal block (`3.3V Rail`) and one black wire from ESP32 `GND` to a 6-way terminal block (`DC GND Rail`).
5. **Connect All Sensors to the 3.3V & GND Rails:**
   - **DHT22:** `VCC -> 3.3V`, `GND -> GND`, `DATA -> GPIO 4`. Solder a **`10kΩ`** resistor between `DATA` and `3.3V`.
   - **Capacitive Soil Sensor:** `VCC -> 3.3V`, `GND -> GND`, `AOUT -> GPIO 34`.
   - **LDR Module:** `VCC -> 3.3V`, `GND -> GND`, `AOUT -> GPIO 35`.
   - **BH1750:** `VCC -> 3.3V`, `GND & ADDR -> GND`, `SDA -> GPIO 21`, `SCL -> GPIO 22`.
   - **DS18B20:** `Red -> 3.3V`, `Black -> GND`, `Yellow -> GPIO 5`. Solder a **`4.7kΩ`** resistor between `Yellow` and `3.3V`.
6. **Wire the 4-Channel Relay Module Safely:**
   - **PULL OUT the yellow/blue jumper** bridging `JD-VCC` and `VCC`.
   - Connect Buck #2 `5V+` (via **`2A Fuse`**) -> Relay **`JD-VCC`**. Connect Buck #2 `GND` -> Relay **`GND`** (next to `JD-VCC`).
   - Connect ESP32 `3V3` -> Relay logic **`VCC`**. Connect `GPIO 23 -> IN1`, `GPIO 25 -> IN2`, `GPIO 26 -> IN3`, `GPIO 27 -> IN4`.
7. **Wire the Pump (Licensed Electrician for 220V AC):**
   - For **12V DC Pump:** Route `12V+` through `5A Fuse` -> `Relay 1 COM`, `Relay 1 NO` -> Pump `+`, Pump `-` -> `12V-`. Solder `1N5408` diode across pump terminals (silver stripe toward `+`).
   - For **220V AC Pump:** Route AC Live through `2A Fuse` -> `Relay 1 COM` -> `Relay 1 NO` -> Contactor Coil `A1`. Connect AC Neutral -> Contactor Coil `A2`. Wire Pump power through `16A MCB -> 30mA RCCB -> Contactor Main Contacts -> Pump`. Bond Pump metal body to Earth Pit with `2.5 sq mm` Green wire.

---

## 3. Power Supply Design & Protection Engineering

### 3.1 Three Isolated Power Domains (Block Diagram)

```text
  [DOMAIN C: HIGH POWER]           [DOMAIN B: RELAY COILS]           [DOMAIN A: 3.3V LOGIC]
  ======================           =======================           ======================
  220V AC Mains                    12V Supply / Solar                12V Supply / Solar
    |                                |                                 |
    v                                v                                 v
  [16A MCB + 30mA RCCB]            [LM2596 Buck #2 -> 5.0V]          [LM2596 Buck #1 -> 5.0V]
    |  (MOV 14D471K Surge)           |  (2A Fuse)                      |  (1A Fuse + 1N5819 + 470µF)
    v                                v                                 v
  [230V AC Contactor] <==(Air Gap)== [Relay JD-VCC & Coils] <==(Opto)== [ESP32 VIN -> AMS1117 -> 3.3V]
    |  (RC Snubber)                                                    |
    v                                                                  v
  [220V AC Water Pump]                                               [DHT22, Soil, LDR, BH1750, DS18B20]
```

### 3.2 Key Power Engineering Rules

1. **Powering ESP32: USB 5V vs `VIN` Pin**
   - **Field Deployment:** Use the **`VIN` pin** fed by a regulated **`5.0V`** Buck Converter (LM2596) with a **`1A` fuse** and **`1N5819` Schottky diode** in series. The onboard AMS1117-3.3 regulator steps 5V down to clean 3.3V.
   - **Development / Flashing:** Use **USB 5V**. The `1N5819` diode on `VIN` prevents USB power from back-feeding into the Buck Converter when both are plugged in.
   - **WARNING:** Never apply `12V` directly to ESP32 `VIN` (AMS1117 will overheat and burn). Never apply `5V` to the `3V3` pin.

2. **Relay `JD-VCC` Opto-Isolation Explained**
   - When the `JD-VCC/VCC` jumper is left ON, relay coil inductive kickback shares the exact same 5V rail and GND as the ESP32—causing random **ESP32 brownout reboots** every time the pump switches OFF.
   - Removing the jumper splits the board into two electrically isolated circuits coupled only by infrared light inside the PC817 optocouplers.

3. **Why Direct Relay Switching for a 220V AC Pump is DANGEROUS**
   - A 1 HP agricultural pump draws `~4–5A` steady, but its **locked-rotor startup surge is `20–30A`** (5–6x!).
   - A cheap blue 5V Songle relay (`10A resistive` rating, only `~2–3A inductive`) will **arc, weld its contacts permanently ON** (flooding the field or burning the dry pump), melt its tiny PCB traces, and inject 1000V+ EMI spikes into the ESP32.
   - **Mandatory Solution:** Use the 5V Relay ONLY to switch the tiny **`~30mA` coil** of an industrial **16A/25A 230V AC Contactor** (L&T / Schneider), protected by a **16A C-Curve MCB** and **30mA RCCB**.

4. **Common Ground Rule (When to Connect vs Isolate)**
   - **MUST Share Common GND:** ESP32, DHT22, Capacitive Soil Sensor, LDR, BH1750, DS18B20, Battery Voltage Divider, and Buck Converter #1.
   - **MUST Remain Isolated:** Relay Coil `JD-VCC` supply (`Buck #2`) stays isolated from ESP32 GND. **220V AC Neutral and Earth must NEVER touch DC GND.**

5. **Protection Components Summary (Real Part Ratings)**
   - **Fuses:** `1A` (ESP32 5V), `2A` (Relay 5V), `2A` (AC Contactor control loop), `5A` (12V DC Pump), `16A C-Curve MCB` + `30mA RCCB` (220V AC Pump).
   - **DC Flyback Diode:** `1N5408` (3A, 1000V) reverse-biased across 12V DC pump/fan terminals.
   - **AC RC Snubber:** `100Ω 2W` metal-oxide resistor + `0.1µF 275VAC X2` safety capacitor wired across Contactor Coil `A1–A2` (eliminates EMI resets).
   - **Surge Protection:** `MOV 14D471K` (300VAC) across AC Live–Neutral + `SMBJ5.0A` TVS diode across 5V DC logic rail.

---

## 4. Printable Field Deployment Safety Checklist

### Waterproofing & Enclosure
- [ ] **IP65 Box A (DC Control):** Mounted vertically on a shaded post (`>= 1.2m` above ground to avoid floodwater).
- [ ] **IP65 Box B (220V AC Starter):** Separate enclosure `>= 15 cm` from Box A, marked with a bold **`DANGER — 220V AC`** sticker.
- [ ] **Cable Glands (PG7/PG9/PG11):** All wires enter from the **BOTTOM** of the box (never the top) with a downward **drip loop** so rainwater drips off instead of running inside.
- [ ] **Capacitive Soil Sensor Sealing:** Coat the top electronics PCB (above the white line) and cable solder joint with **Neutral-Cure RTV Silicone** + adhesive heat-shrink tubing. Do NOT coat the black sensing fork below the white line.
- [ ] **Silica Gel Pack:** Place one `10g` desiccant packet inside Box A to prevent monsoon condensation.

### Sensor Placement
- [ ] **Soil Moisture & DS18B20:** Buried **`5–8 cm` deep** in the active root zone, `15–20 cm` away from the drip emitter (not directly under a dripping nozzle).
- [ ] **DHT22:** Mounted inside a white ventilated shade hood (Stevenson screen / inverted white PVC cup with air slots) — **NEVER in direct sunlight or rain**.
- [ ] **BH1750 / LDR:** Mounted under a clear UV-resistant polycarbonate dome facing upward, unobstructed by leaves.

### Earthing & Lightning Protection
- [ ] **Pump Earthing:** Dedicated `2.5 sq mm` Green earth wire connected from pump chassis & AC box to a copper/GI earth rod (`< 5Ω` resistance).
- [ ] **Lightning Mitigation:** Install a **Type-2 AC SPD (275V, 20kA)** at the farm distribution board; do NOT mount the sensor pole taller than nearby trees/structures; run sensor cables in buried PVC conduit away from AC power trenches (`>= 30 cm` separation).

### Do's and Don'ts for Farmer & Technician

| DO (Safe Practice) | DON'T (Hazardous / Damages Hardware) |
| :--- | :--- |
| **DO** switch OFF the Main MCB before opening Box B or touching pump wires. | **DON'T** touch the AC starter box with wet hands or while standing in mud/water. |
| **DO** check Buck Converter output (`5.00V`) with a multimeter before plugging in ESP32. | **DON'T** power the Capacitive Soil Sensor or LDR from `5V` (will fry ESP32 ADC). |
| **DO** route AC power cables (`1.5 sq mm`) separately from DC sensor cables (`22 AWG`). | **DON'T** run 220V AC wires and DHT22/Soil sensor wires inside the same conduit. |
| **DO** use a 230V AC Contactor + MCB + 30mA RCCB for any AC borewell pump. | **DON'T** connect a 1–5 HP AC pump directly to the blue 5V Arduino relay board. |
| **DO** calibrate the soil sensor in air & water before burying it in the field. | **DON'T** push the soil sensor electronics PCB under the soil or pour water on it. |

---

## 5. Field Troubleshooting Table

| Problem | Most Likely Cause | Step-by-Step Solution |
| :--- | :--- | :--- |
| **ESP32 reboots whenever Pump/Fan turns OFF** | Inductive EMI spike or voltage sag on shared 5V rail | 1. Confirm `JD-VCC` jumper is REMOVED and relays use separate Buck #2.<br>2. Add `470µF 16V` capacitor across ESP32 `VIN–GND`.<br>3. Verify `1N5408` flyback diode (DC pump) or `RC Snubber` (AC contactor coil). |
| **Soil Moisture reads `0%` or `100%` constantly** | Loose `AOUT` wire, sensor powered at 5V, or wrong ADC pin (`ADC2` used with WiFi) | 1. Verify `AOUT` is on **`GPIO 34` (ADC1)**.<br>2. Measure `AOUT` with multimeter: should be `~2.4V` dry, `~1.1V` wet.<br>3. Re-calibrate `DRY_RAW` / `WET_RAW` in firmware. |
| **DHT22 returns `NaN`** | Missing `10kΩ` pull-up resistor, swapped pins, or cable `> 20m` | 1. Confirm `10kΩ` resistor between `GPIO 4` and `3.3V`.<br>2. Ensure `>= 2 seconds` between DHT22 reads.<br>3. Check `3.3V` voltage at the sensor end of long cables. |
| **Relay LED lights up, but relay does NOT click** | `JD-VCC` jumper removed without powering `JD-VCC`, or `3.3V` logic voltage too low for dual-LED board | 1. Measure `5.0V` directly on `JD-VCC` and Relay `GND`.<br>2. If `5.0V` is present and LED is dim, add a `ULN2003A` driver between ESP32 and `IN1–IN4`. |
| **BH1750 not detected (`I2C NACK`)** | `SDA/SCL` swapped or `ADDR` pin floating | 1. Confirm `SDA -> GPIO 21`, `SCL -> GPIO 22`, `ADDR -> GND` (`0x23`).<br>2. Run I2C scanner sketch to verify address `0x23`. |
| **DS18B20 reads `-127°C` or `85°C`** | Missing `4.7kΩ` pull-up (`-127°C`) or insufficient power/conversion delay (`85°C`) | 1. Confirm `4.7kΩ` resistor between `GPIO 5` and `3.3V`.<br>2. Wait `750ms` after `requestTemperatures()` before reading. |
| **ESP32 fails to boot / stuck in download mode** | Strapping pin (`GPIO 0, 2, 12, 15`) pulled to wrong state | Verify **no sensor or relay** is wired to `GPIO 0, 2, 12, 15`. Use only the conflict-free pin map in Section 1. |

---

## 6. Bill of Wiring Accessories (India Pricing)

| # | Accessory | Exact Spec / Rating | Qty | Approx. Price (₹) | Purpose |
| :-: | :--- | :--- | :-: | :-: | :--- |
| 1 | AC Power Cable | `1.5 sq mm` 2-Core Copper FR-LSH (Polycab/Finolex) | 5 m | ₹220 | 220V AC Pump & Contactor power |
| 2 | Earth Wire | `2.5 sq mm` Green Copper Wire | 5 m | ₹150 | Pump motor chassis to earth pit |
| 3 | DC Power Wire | `18 AWG` (0.75 sq mm) Red/Black Silicone Wire | 3 m | ₹90 | 12V & 5V Buck Converter rails |
| 4 | Sensor Signal Cable | `22 AWG` 3-Core Shielded Cable | 10 m | ₹180 | Long-run DHT22 / Soil / DS18B20 cables |
| 5 | Terminal Blocks | 6-Way 15A Barrier Screw Terminal Strip + WAGO 221 | 3 pcs | ₹120 | Field-repairable electrician connections |
| 6 | Cable Glands | Waterproof Nylon PG7 (5 pcs) + PG11 (2 pcs) | 7 pcs | ₹110 | IP65 cable entry seals |
| 7 | Protection Pack | `1N5408` Diode, `1N5819` Diode, `470µF 16V` Cap, `100Ω 2W` + `0.1µF X2` Snubber, `MOV 14D471K`, Glass Fuse Holders (1A, 2A, 5A) | 1 kit | ₹160 | Surge, flyback, overcurrent & EMI protection |
| 8 | Waterproofing Kit | Neutral-Cure RTV Silicone Tube + Adhesive Heat Shrink Assortment | 1 kit | ₹150 | Sealing Soil Sensor PCB & outdoor splices |
| 9 | AC Safety Box *(220V only)* | IP65 4-Way DIN Box + `16A C-Curve MCB` + `30mA RCCB` | 1 set | ₹1,450 | Mandatory human & motor safety for 220V AC pump |
| | **TOTAL (DC Wiring Kit)** | *(Items 1–8)* | | **₹1,180** | |
| | **TOTAL (With 220V AC Safety)** | *(Items 1–9)* | | **₹2,630** | *(One-time farm electrical safety setup)* |
