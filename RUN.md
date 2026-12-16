# Smart Agriculture IoT — Final Runbook (Hardware + Simulator Demo)

Follow this guide to run all **4 services** (`MQTT Broker`, `Node-RED`, `InfluxDB + Grafana`, and `ESP32 / Python Simulator`) on your laptop in under **5 minutes**.

---

## Step 0: Prerequisites (Download Links)

| Tool | Version | Download Link |
| :--- | :--- | :--- |
| **Docker Desktop** | Latest | https://www.docker.com/products/docker-desktop/ |
| **Python** | `3.10+` | https://www.python.org/downloads/ |
| **Node.js (LTS)** | `20.x+` *(Optional if using Docker Node-RED)* | https://nodejs.org/ |
| **Arduino IDE** | `2.3+` *(Only for Mode 1: Hardware)* | https://www.arduino.cc/en/software |

---

## Step 1: Open Workspace & Setup `.env`

```powershell
cd "e:\ChatGPT\IoT\1.IoT-Enabled Smart Agriculture Monitoring System"
Copy-Item .env.example .env
pip install paho-mqtt python-dotenv
```

---

## Step 2–4: Start All Cloud Services (One Command — Docker Compose)

This starts **Mosquitto (`:1883`)**, **Node-RED (`:1880`)**, **InfluxDB (`:8086`)**, **Telegraf**, and **Grafana (`:3000`)** together:

```powershell
docker compose up -d
docker compose ps
```

> **Install Node-RED Dashboard Palette (First Time Only — 30 sec):**
> ```powershell
> docker exec -it agri-nodered npm install node-red-dashboard
> docker restart agri-nodered
> ```
> **Import Flow in Node-RED:**
> 1. Open `http://localhost:1880` -> press **`Ctrl + I`** -> upload `node-red/smart-agri-flow.json`.
> 2. Double-click the **MQTT In** node -> edit Broker Server from `broker.hivemq.com` to **`mosquitto`** (Port `1883`) -> click **Update** -> **Deploy**.
>
> *(Alternatively, run Node-RED directly on Windows without Docker: `npx node-red` and set MQTT Broker to `localhost`.)*

---

## Step 5: Start Device Layer (Choose Mode 1 or Mode 2)

### MODE 2 — Without Hardware (Recommended Default for College Demo)
- **Continuous Soil-Drying Simulator (10-second telemetry):**
  ```powershell
  python simulator.py
  ```
- **Interactive 4-Scenario College Demo (`1=Normal`, `2=Dry`, `3=Rain Skip`, `4=Offline`):**
  ```powershell
  python demo.py
  ```

### MODE 1 — With Physical ESP32 Hardware
1. Open `firmware/src/main.cpp` (as `.ino`) + `firmware/include/config.h` in **Arduino IDE**.
2. Set `DEFAULT_WIFI_SSID` / `DEFAULT_WIFI_PASS` (your laptop hotspot) and `MQTT_BROKER` to your laptop's WiFi IP (run `ipconfig` to find IPv4).
3. Select **DOIT ESP32 DEVKIT V1**, click **Upload**, and open **Serial Monitor** at **`115200 baud`**.

---

## Step 6: Open Live Dashboards (All URLs)

| Service / Dashboard | URL | Login / Notes |
| :--- | :--- | :--- |
| **Node-RED Farmer Dashboard** | http://localhost:1880/ui | Live gauges, Hindi/EN Pump/Fan switches, Offline alert |
| **Node-RED Flow Editor** | http://localhost:1880 | Import/edit automation rules |
| **Grafana Analytics (6 Panels)** | http://localhost:3000 | Login: `admin` / `admin` -> *Smart Agriculture - FARM-001* |
| **InfluxDB Time-Series UI** | http://localhost:8086 | Login: `admin` / `AgriInfluxPass2026!` (Bucket: `farm_data`) |
| **ThingSpeak Cloud** *(Optional)* | https://thingspeak.com/channels/YOUR_ID | 15-min long-term predictive analytics |

---

## Step 7: Verify Remote Pump Control (`< 2s`)

1. Keep `python simulator.py` open in your terminal.
2. Open **http://localhost:1880/ui** on your laptop or phone.
3. Toggle **Water Pump (पंप)** to **ON**.
4. Confirm the simulator terminal prints **`>>> [SIM] Pump ON Received <<<`** within `< 2 seconds` and soil moisture starts rising!

---

## Troubleshooting Table (Demo Day Quick Fixes)

| Problem | Cause | Fix Command / Action |
| :--- | :--- | :--- |
| **Docker not running** | Docker Desktop not started | Launch **Docker Desktop** and wait for green Engine icon |
| **Port `1883` already in use** | Another Mosquitto instance running | `netstat -ano \| findstr 1883` -> `taskkill /PID <PID> /F` |
| **Node-RED dashboard blank** | Flow not imported or `node-red-dashboard` missing | Run `docker exec -it agri-nodered npm install node-red-dashboard` + Import `smart-agri-flow.json` |
| **Grafana shows "No Data"** | InfluxDB token mismatch or Telegraf not running | Check `INFLUXDB_TOKEN` in `.env`; run `docker logs agri-telegraf` |
| **ESP32 won't connect to WiFi** | College WiFi blocks 1883 or wrong password | Use **Phone 4G Hotspot**, update `config.h`, verify `115200` Serial Monitor |
| **Simulator fails to connect** | Mosquitto container stopped | Run `docker restart agri-mosquitto` and re-run `python simulator.py` |
