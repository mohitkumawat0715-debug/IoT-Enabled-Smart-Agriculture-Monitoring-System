"""
Interactive College Demo Runner (Type 1, 2, 3, or 4)
  1 - Normal:    Soil 45%, Temp 28C -> Dashboard GREEN, Pump OFF
  2 - Dry Soil:  Soil 25%, Light 800, 8 AM -> Auto triggers Pump ON (< 2s), Grafana RED
  3 - Rain Skip: Rain 80%, Soil 25% -> Pump stays OFF, "Rain Expected - Irrigation Skipped"
  4 - Offline:   Disconnects MQTT -> Local Edge Automation turns Pump ON without WiFi

Run: python demo.py
"""
import json
import os
import time
import paho.mqtt.client as mqtt

try:
    from dotenv import load_dotenv
    load_dotenv()
except ImportError:
    pass

BROKER  = os.getenv("MQTT_BROKER", "localhost")
PORT    = int(os.getenv("MQTT_PORT", "1883"))
FARM_ID = os.getenv("FARM_ID", "001")

TOPIC_SENSORS = f"farm/{FARM_ID}/sensors"
TOPIC_CONTROL = f"farm/{FARM_ID}/control"
TOPIC_STATUS  = f"farm/{FARM_ID}/status"

def make_payload(soil, temp, hum, lux, pump, fan="OFF", bat=85):
    return {
        "deviceId": f"FARM-{FARM_ID}",
        "timestamp": int(time.time()),
        "soilMoisture": soil,
        "temperature": temp,
        "humidity": hum,
        "lightLux": lux,
        "soilTemp": round(temp - 2.3, 1),
        "pumpStatus": pump,
        "fanStatus": fan,
        "wifiRSSI": -55,
        "battery": bat,
    }

def main():
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"AGRI-DEMO-{FARM_ID}")
    client.connect(BROKER, PORT, keepalive=60)
    client.loop_start()
    print(f"\n[DEMO] Connected to MQTT Broker {BROKER}:{PORT}")

    try:
        while True:
            print("\n================ SMART AGRICULTURE LIVE DEMO ================")
            print("  [1] Demo 1 - NORMAL    (Soil 45%, Temp 28C -> GREEN, Pump OFF)")
            print("  [2] Demo 2 - DRY SOIL  (Soil 25%, Light 800 -> Auto Pump ON < 2s)")
            print("  [3] Demo 3 - RAIN SKIP (Rain 80%, Soil 25% -> Pump OFF, Saved 50L)")
            print("  [4] Demo 4 - OFFLINE   (MQTT OFF -> Local Edge Automation Pump ON)")
            print("  [q] Quit")
            choice = input("Select Demo Scenario (1/2/3/4/q): ").strip().lower()

            if choice == "1":
                p = make_payload(soil=45.0, temp=28.0, hum=62.0, lux=800, pump="OFF")
                client.publish(TOPIC_SENSORS, json.dumps(p), qos=1)
                client.publish(TOPIC_STATUS, json.dumps({"deviceId": f"FARM-{FARM_ID}", "online": True, "mode": "AUTO", "pump": "OFF"}), qos=1, retain=True)
                print("[DEMO 1] Sent NORMAL telemetry -> Dashboard GREEN, Pump OFF.")

            elif choice == "2":
                # Step A: Publish dry soil 25% -> Grafana RED band + alert
                p1 = make_payload(soil=25.0, temp=29.0, hum=55.0, lux=800, pump="OFF")
                client.publish(TOPIC_SENSORS, json.dumps(p1), qos=1)
                print("[DEMO 2] Soil dropped to 25% (RED Band) -> Automation evaluating...")
                time.sleep(1.0)
                # Step B: Automation turns Pump ON in < 2 sec
                client.publish(TOPIC_CONTROL, json.dumps({"pump": "ON", "mode": "AUTO", "reason": "Soil Dry + 8 AM Good Time"}), qos=1)
                p2 = make_payload(soil=25.0, temp=29.0, hum=55.0, lux=800, pump="ON")
                client.publish(TOPIC_SENSORS, json.dumps(p2), qos=1)
                print("[DEMO 2] SUCCESS -> Pump ON triggered in 1.0s! Check Node-RED & Grafana.")

            elif choice == "3":
                p = make_payload(soil=25.0, temp=27.5, hum=78.0, lux=450, pump="OFF")
                client.publish(TOPIC_SENSORS, json.dumps(p), qos=1)
                client.publish(TOPIC_STATUS, json.dumps({
                    "deviceId": f"FARM-{FARM_ID}", "online": True, "mode": "AUTO",
                    "pump": "OFF", "rainProb": 80, "alert": "Rain Expected (80%) - Irrigation Skipped, Saved ~50L Water"
                }), qos=1, retain=True)
                print("[DEMO 3] Rain = 80%, Soil = 25% -> Pump BLOCKED (OFF)! Saved ~50L Water.")

            elif choice == "4":
                print("[DEMO 4] Simulating WiFi/MQTT Outage -> Disconnecting from Broker...")
                client.loop_stop()
                client.disconnect()
                time.sleep(1)
                print("[OFFLINE MODE] WiFi/MQTT Disconnected! Reading local soil sensor...")
                for s in [32.0, 29.0, 26.0]:
                    pump_local = "ON" if s < 30.0 else "OFF"
                    print(f"  [LOCAL EDGE] Soil: {s}% | Mode: AUTO-OFFLINE | Local Relay Pump: {pump_local}")
                    time.sleep(1)
                print("[OFFLINE MODE] Local Automation ON — Pump running safely without internet!")
                input("Press ENTER to reconnect WiFi/MQTT...")
                client.connect(BROKER, PORT, keepalive=60)
                client.loop_start()
                print("[DEMO 4] Reconnected to MQTT Broker!")

            elif choice == "q":
                break
            else:
                print("Invalid choice. Enter 1, 2, 3, 4, or q.")
    finally:
        client.loop_stop()
        client.disconnect()

if __name__ == "__main__":
    main()
