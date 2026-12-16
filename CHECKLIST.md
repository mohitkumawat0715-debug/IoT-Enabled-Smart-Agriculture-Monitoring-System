# Pre-Demo Checklist (Verify 30 Minutes Before Viva / Presentation)

- [ ] **1. Docker Desktop Running:** Run `docker compose up -d` and confirm all 5 containers (`mosquitto`, `nodered`, `influxdb`, `telegraf`, `grafana`) show `Up` in `docker compose ps`.
- [ ] **2. MQTT Broker Verified:** Port `1883` is listening (`Test-NetConnection localhost -Port 1883` returns `TcpTestSucceeded : True`).
- [ ] **3. Node-RED Dashboard Live:** Open `http://localhost:1880/ui` — confirm gauges, Pump/Fan/Light switches, and Emergency STOP ALL button render cleanly.
- [ ] **4. Grafana 6 Panels Loaded:** Open `http://localhost:3000` (`admin`/`admin`) -> open **Smart Agriculture - FARM-001** -> confirm all 6 panels show live data with no red query errors.
- [ ] **5. Simulator Tested (`simulator.py`):** Run `python simulator.py` -> confirm JSON publishes every 10 seconds and Node-RED gauges update in `< 2s`.
- [ ] **6. Remote Pump Toggle Verified:** Click **Pump ON** in Node-RED -> verify terminal prints `>>> [SIM] Pump ON Received <<<` in `< 2s`.
- [ ] **7. All 4 Demo Scenarios Rehearsed (`demo.py`):** Test `1` (Normal GREEN), `2` (Dry Soil -> Auto Pump ON + Grafana RED), `3` (Rain Skip 80% -> Pump OFF), and `4` (Offline Local Automation).
- [ ] **8. Hardware Backup Ready (If Mode 1):** ESP32 USB cable, 5V power bank, cup of water + dry towel for live soil sensor dip test, and Phone 4G Hotspot turned ON.
- [ ] **9. Report & Charts Ready:** Printed/PDF copy of `report/FINAL_BTECH_PROJECT_REPORT.md` + 4 generated charts in `report/figures/`.
- [ ] **10. Laptop Power & Browser Tabs Pinned:** Charger plugged in, Do-Not-Disturb ON, and 3 browser tabs open side-by-side (`:1880/ui`, `:3000`, and Terminal).
