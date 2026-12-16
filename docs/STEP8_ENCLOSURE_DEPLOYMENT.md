# IoT-Enabled Smart Agriculture Monitoring System — Step 8: Hardware Enclosure & Field Deployment

> **Role:** Senior Hardware Deployment Engineer + Senior Field Engineer  
> **Target Climate:** Kota, Rajasthan (`45°C+` Summer Heat, Dust Storms, Monsoon Rain, Ants/Rats)  
> **Target Install Time:** `30 Minutes` (Local Electrician, Basic Tools) | **Enclosure Budget:** `< ₹800`

---

> **CRITICAL FIELD SAFETY WARNINGS — READ BEFORE INSTALLATION**
> - **DANGER — WATER + 220V AC IS FATAL:** Keep the 220V AC Pump Contactor/MCB in a **SEPARATE IP65 box** at least `15 cm` away from the DC sensor box.
> - **NEVER OPEN THE BOX DURING RAIN OR WITH WET HANDS:** Moisture ingress onto the PCB or relay terminals causes short circuits and electric shock.
> - **ALWAYS TURN OFF MAIN MCB BEFORE SERVICING:** Verify zero voltage with a neon line tester before touching any pump or AC wire.

---

## 1. Enclosure & Deployment BOM (India Pricing)

### Table A — Enclosure & Deployment Kit (Strictly `< ₹800`)

| # | Item | Exact Spec | Qty | Approx. Price (₹) | Purpose |
| :-: | :--- | :--- | :-: | :-: | :--- |
| 1 | **Main IP65 Box** | IP65 ABS Enclosure `200 × 150 × 80 mm`, White/Light-Grey body, **Transparent Lid** *(Local Market: Trinity / Sintex / Anchor — or search `IP65 ABS junction box 200x150x80 transparent lid` on Amazon.in)* | 1 | ₹280 | Heat-reflective weatherproof housing (never use black box in 45°C sun) |
| 2 | **Waterproof Cable Glands** | `2x PG9` (Sensor IN, Pump OUT) + `2x PG7` (Solar IN, Antenna/Spare OUT) | 4 | ₹60 | Zero open holes; waterproof compression seals |
| 3 | **Protective Conduit** | `20mm` Black Flexible Corrugated PVC Conduit (`3m`) + `50cm` GI Metal Flexible Conduit | 1 set | ₹95 | Protects outdoor cables from UV, tractor, & rats (metal on last 50cm) |
| 4 | **Moisture & Seal Kit** | `10g` Indicating Silica Gel Packs (2 pcs) + Neutral-Cure RTV Silicone (`20g` tube, **NOT Fevicol**) | 1 set | ₹80 | Absorbs internal condensation; seals glands & soil sensor PCB |
| 5 | **Field Connectors & Labels** | 6-Way Screw Terminal Block + Waterproof JST/WAGO 221 + Adhesive Heat Shrink + Wire Labels (`S-MOIST`, `DHT`, `PUMP`, `SOLAR`) | 1 set | ₹95 | Zero loose jumper wires; field-repairable by local electrician |
| 6 | **Mounting Pole & DHT Shield** | `1.5m` Heavy-Duty `1-inch` GI/PVC Pipe + 2x U-Clamps + DIY White PVC Pipe (`75mm` dia) Stevenson Shade Hood | 1 set | ₹160 | Mounts box at `1.2m`, DHT22 in ventilated shade at `1.0m` |
| | **TOTAL ENCLOSURE & DEPLOYMENT** | | | **₹770** | **Meets `< ₹800` constraint** |

### Table B — Solar Power Subsystem (Off-Grid 2.5-Day Backup)

| # | Component | Exact Spec | Qty | Approx. Price (₹) | Purpose |
| :-: | :--- | :--- | :-: | :-: | :--- |
| 1 | Solar Panel | `6V 5W` Polycrystalline Epoxy Solar Panel | 1 | ₹380 | Reliable recharge even on cloudy monsoon days |
| 2 | Li-ion Battery Pack | `2x 18650 2600mAh` in Parallel (`3.7V, 5200mAh`) + 2-Slot Holder | 1 set | ₹360 | `~65 hours` (`~2.5 days`) backup without sunlight |
| 3 | Charge Controller | `TP4056` Type-C 1A Charger with `DW01A` Protection | 1 | ₹45 | Safe CC/CV solar charge + over-discharge cutoff |
| 4 | Boost Converter | `MT3608` DC-DC Boost (`3.7V -> 5.0V`) | 1 | ₹45 | Stable `5.0V` rail for ESP32 `VIN` & Relay coils |
| 5 | Surge & Fuses | `SMBJ6.0A` TVS Diode + `2A` Fuse (Solar) + `5A` Fuse (12V Pump) | 1 set | ₹50 | Lightning/surge & overcurrent protection |

---

## 2. Inside Box Layout Diagram (`200 × 150 × 80 mm` IP65 Box)

```text
+---------------------------------------------------------------+
|  [4x Corner Wall Mount Holes]     TOP: LOW-VOLTAGE LOGIC      |
|  +-----------------------------+   +-----------------------+  |
|  |   ESP32 DevKit V1           |   | 6-Way Screw Terminal  |  |
|  |   (Mounted on 10mm Nylon    |   | Block (Side Rail)     |  |
|  |    Standoffs + Heatsink)    |   | [S-MOIST][DHT][SOLAR] |  |
|  +-----------------------------+   +-----------------------+  |
|                                                               |
|  ================== 3mm POLYCARBONATE DIVIDER ==============  |
|  MIDDLE: ACTUATOR SWITCHING        |  [10g Silica Gel Pack]   |
|  +-----------------------------+   |  (Blue=OK, Pink=Replace) |
|  |   4-Channel Opto-Relay      |   +-----------------------+  |
|  |   (HV Side Facing Right ->) |                              |
|  +-----------------------------+                              |
|                                                               |
|  BOTTOM: SOLAR POWER & BATTERY                                |
|  +---------------------------+  +--------------------------+  |
|  | 2x 18650 Holder (5200mAh) |  | TP4056 + MT3608 + 2A Fuse|  |
|  +---------------------------+  +--------------------------+  |
+------(PG7)----------(PG9)------------(PG9)----------(PG7)-----+
     SOLAR IN       SENSOR IN        PUMP OUT       ANTENNA/SPARE
   (All 4 Glands on BOTTOM face ONLY with downward drip loops!)
```

### Sensor Weatherproofing Details
- **DHT22 (DIY Stevenson Shield):** Cut a `12 cm` piece of **white `75mm` PVC pipe**, drill `8mm` air-flow holes around the middle, glue a white PVC end-cap on top (rain shield), mount DHT22 inside facing down, and wrap bottom with nylon mosquito mesh (blocks insects/wasps).
- **Capacitive Soil Moisture v1.2:** Seal the top PCB components (above white line) with **Neutral-Cure RTV Silicone**, slide **adhesive-lined heat shrink** over the top + cable joint, leave the black sensing fork bare, and bury `5–8 cm` deep.
- **LDR:** Mount inside a small clear UV-resistant bottle/dome cap on top of the pole facing the sky, sealed at the base with RTV silicone.
- **DS18B20:** Waterproof stainless-steel probe — bury directly `5–8 cm` deep alongside soil sensor.

---

## 3. Solar + Battery Power Budget (2.5-Day Autonomy)

| Component | Active Draw | Duty Cycle / Mode | Avg Current (mA) |
| :--- | :-: | :--- | :-: |
| ESP32 (WiFi TX / Sensor Read) | `160 mA` | 15% Active (`9s / 60s`) | `24.0 mA` |
| ESP32 (Modem Sleep Idle) | `25 mA` | 85% Sleep (`51s / 60s`) | `21.3 mA` |
| DHT22 + Soil + LDR + DS18B20 | `7 mA` | Continuous | `7.0 mA` |
| 1 Relay Coil ON (Fan/Pump Contactor) | `70 mA` | ~35% Daily Duty Cycle | `24.5 mA` |
| Boost Converter Overhead | `3.2 mA` | Continuous | `3.2 mA` |
| **TOTAL AVERAGE LOAD** | | *(12V/220V Pump on separate rail)* | **`~80.0 mA`** |

- **Backup Runtime Calculation:** `5200 mAh / 80 mA = 65 Hours (~2.7 Days)` without any sunlight (meets `>= 48h` requirement even with 85% usable capacity = `55 hours`).
- **Solar Panel Tilt (Kota, Rajasthan — `25.18°N`):** Mount `6V 5W` panel at **`30°` tilt facing True South**, unobstructed by trees/walls. Clean dust every 15 days.
- **Power-Cut Alert:** When mains/solar drops and battery discharges below `3.90V`, ESP32 reports `battery` drop and backend/Node-RED fires **`"Power Cut - Running on Battery (48h Backup)"`**.

---

## 4. Field Installation Diagram (Side View)

```text
                [ 6V 5W Solar Panel ]  <-- 30° Tilt Facing SOUTH
                    (1.5m Height)          + LDR in Clear Dome Cap
                          |
                          |  (1.5m GI / Heavy PVC Pole)
                 +--------+--------+
                 | IP65 Main Box   |  <-- 1.2m Height (Shaded, Flood-Safe)
                 | (ESP32+Relays)  |      Transparent Lid for LED check
                 +--------+--------+
                     |    |
    [White PVC       |    | (20mm Black PVC Conduit + Metal Guard last 50cm)
     Stevenson  +----+    |
     DHT22 Hood]|         |
     (1.0m)     |         |   (Separate 220V AC Box >= 15cm away near Pump)
==========================+===================================== GROUND LEVEL
             Concrete     |   5cm Underground Conduit Trench
             Base (30cm)  +--------------> [Soil Sensor + DS18B20]
                                           Depth: 5-8 cm, 15 cm from Plant Stem
```

---

## 5. Printable 1-Page Installation Checklist (30 Minutes — English + हिन्दी)

| Step | Time | Technician Action (English) | तकनीशियन निर्देश (हिन्दी) | Done |
| :-: | :-: | :--- | :--- | :-: |
| **1** | 5m | Dig `30 cm` hole, fix `1.5m` GI/PVC pole upright with concrete/stones. | `30 सेमी` गड्ढा खोदें और `1.5 मीटर` पोल सीधा गाड़ें। | [ ] |
| **2** | 4m | Clamp IP65 Main Box at `1.2m` height (glands facing **DOWN**). | IP65 बॉक्स को `1.2 मीटर` ऊँचाई पर लगाएँ (ग्लैंड **नीचे** रखें)। | [ ] |
| **3** | 4m | Bury Soil Sensor & DS18B20 `5–8 cm` deep, `15 cm` from plant stem. | मिट्टी सेंसर को पौधे से `15 सेमी` दूर, `5–8 सेमी` गहरा गाड़ें। | [ ] |
| **4** | 5m | Route cables in `20mm` conduit (metal last `50cm`), enter via PG glands, connect labeled wires (`S-MOIST`, `DHT`, `PUMP`, `SOLAR`) to screw terminals. | तारों को कंड्यूट पाइप से ले जाकर ग्लैंड द्वारा टर्मिनल ब्लॉक में जोड़ें। | [ ] |
| **5** | 3m | Mount `6V 5W` Solar Panel at top (`30°` South) & connect `SOLAR` terminal. | सोलर पैनल को `30°` दक्षिण की ओर लगाएँ और जोड़ें। | [ ] |
| **6** | 2m | Place `10g` Silica Gel pack inside, switch **ON** power, verify blue/green ESP32 LED blinks. | सिलिका जेल पैक अंदर रखें, पावर चालू करें, LED जाँचें। | [ ] |
| **7** | 3m | Open Mobile Dashboard / Grafana — confirm live Soil, Temp, Humidity & Pump test. | मोबाइल डैशबोर्ड पर लाइव डेटा और पंप टेस्ट जाँचें। | [ ] |
| **8** | 2m | Tighten all 4 PG glands, apply **RTV Silicone** around glands & close lid firmly. | सभी ग्लैंड कसें, RTV सिलिकॉन लगाएँ और ढक्कन बंद करें। | [ ] |
| **9** | 2m | Perform 1-min water spray check (no leak inside) & take installation photo. | पानी छिड़ककर लीकेज जाँचें और फोटो लें। | [ ] |

---

## 6. Pre-Deployment Testing, Maintenance & Field Failure Guide

### Pre-Deployment Tests
1. **24-Hour Lab Burn-In:** Run the fully wired node in the lab for 24 hours; verify `0` unexpected Watchdog reboots, `0` `NaN` readings, and `>= 48h` battery endurance with solar unplugged.
2. **IP65 Water Spray Test:** Spray water from a garden hose onto the closed box from all sides for 2 minutes; open lid and confirm dry paper tissue inside + dashboard remained online.

### Printable Maintenance Schedule

| Frequency | Maintenance Task |
| :--- | :--- |
| **Weekly** | Check dashboard online status; wipe dust/bird droppings off the `6V 5W` solar panel. |
| **Monthly** | Inspect Silica Gel pack through transparent lid (**Blue = Good**, **Pink = Replace**); verify PG glands are tight. |
| **Every 3 Months** | Replace `10g` Silica Gel pack; check 18650 battery voltage (`3.7–4.2V`); tighten screw terminals. |
| **Every 6 Months** | Re-calibrate Capacitive Soil Sensor (Air vs Water); inspect AC Contactor / Relay contacts for pitting. |

### Common Rajasthan Field Failures & Proven Fixes

| Field Failure | Root Cause | Permanent Fix |
| :--- | :--- | :--- |
| **Ants / Insects inside box** | Warm PCB attracts ants through loose seals | Apply a thin ring of **Vaseline / Petroleum Jelly** around cable glands & pole base. |
| **Rats chewing sensor wire** | Exposed PVC wire on soil surface | Bury conduit `5cm` deep + use **GI Metal Flexible Conduit** on the last `50cm` near ground. |
| **Condensation / Fogging inside lid** | Hot day (`45°C`) -> cool night dew point | Keep `10g` Silica Gel fresh + add `M12` IP68 ePTFE Breather Vent if available. |
| **ESP32 reboots in 45°C afternoon** | Thermal throttling inside dark box | Use **White/Light-Grey box**, attach aluminum heatsink on ESP32, mount under solar panel shade. |
| **Soil moisture stuck / drifting** | Moisture leaked into top sensor PCB | Seal top PCB with **Neutral-Cure RTV Silicone** + adhesive heat shrink; replace probe if corroded. |
