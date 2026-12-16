"""
ESP32 Hardware Simulator for Smart Agriculture System (Step 4 Testing)
- Publishes realistic sensor telemetry to farm/001/sensors
- Subscribes to farm/001/control and responds on farm/001/status in < 0.2s
- Supports --dry flag (forces Soil < 25% alert) and Ctrl+C (to test 2-min offline banner)

Install: pip install paho-mqtt
Run:     python esp32_simulator.py
"""
import argparse
import json
import os
import random
import time
import paho.mqtt.client as mqtt

BROKER   = os.getenv("MQTT_BROKER", "broker.hivemq.com")
PORT     = int(os.getenv("MQTT_PORT", "1883"))
USERNAME = os.getenv("MQTT_USERNAME", "")
PASSWORD = os.getenv("MQTT_PASSWORD", "")
FARM_ID  = os.getenv("FARM_ID", "001")

TOPIC_SENSORS = f"farm/{FARM_ID}/sensors"
TOPIC_CONTROL = f"farm/{FARM_ID}/control"
TOPIC_STATUS  = f"farm/{FARM_ID}/status"

state = {
    "soilMoisture": 42.5,
    "temperature": 29.4,
    "humidity": 64.0,
    "lightLux": 850,
    "soilTemp": 26.1,
    "pumpStatus": "OFF",
    "fanStatus": "OFF",
    "lightStatus": "OFF",
    "mode": "AUTO",
    "battery": 88,
}

def on_connect(client, userdata, flags, reason_code, properties=None):
    print(f"[SIM] Connected to {BROKER}:{PORT} (rc={reason_code})")
    client.subscribe(TOPIC_CONTROL, qos=1)
    print(f"[SIM] Subscribed to {TOPIC_CONTROL}")

def on_message(client, userdata, msg):
    try:
        cmd = json.loads(msg.payload.decode())
        print(f"\n[SIM] <<< Received Control Command: {cmd}")
        if "mode" in cmd:
            state["mode"] = cmd["mode"]
        if state["mode"] == "MANUAL":
            if "pump" in cmd:  state["pumpStatus"]  = cmd["pump"]
            if "fan" in cmd:   state["fanStatus"]   = cmd["fan"]
            if "light" in cmd: state["lightStatus"] = cmd["light"]

        status_payload = {
            "deviceId": f"FARM-{FARM_ID}",
            "online": True,
            "event": "CONTROL_ACK",
            "mode": state["mode"],
            "pump": state["pumpStatus"],
            "fan": state["fanStatus"],
            "light": state["lightStatus"],
            "timestamp": int(time.time()),
        }
        client.publish(TOPIC_STATUS, json.dumps(status_payload), qos=1, retain=True)
        print(f"[SIM] >>> Published Status ACK: {status_payload}\n")
    except Exception as e:
        print(f"[SIM] Control parse error: {e}")

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--interval", type=int, default=5, help="Publish interval in seconds (default: 5)")
    parser.add_argument("--dry", action="store_true", help="Simulate dry soil (<25%) & high heat (>39C)")
    args = parser.parse_args()

    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"SIM-FARM-{FARM_ID}-{random.randint(100,999)}")
    if USERNAME:
        client.username_pw_set(USERNAME, PASSWORD)
    client.on_connect = on_connect
    client.on_message = on_message
    client.connect(BROKER, PORT, keepalive=60)
    client.loop_start()

    try:
        while True:
            if args.dry:
                state["soilMoisture"] = round(random.uniform(18.0, 24.5), 1)
                state["temperature"]  = round(random.uniform(38.5, 41.2), 1)
            else:
                delta = 2.5 if state["pumpStatus"] == "ON" else -0.8
                state["soilMoisture"] = round(max(15.0, min(90.0, state["soilMoisture"] + delta + random.uniform(-0.5, 0.5))), 1)
                state["temperature"]  = round(max(20.0, min(44.0, state["temperature"] + random.uniform(-0.6, 0.6))), 1)

            state["humidity"] = round(max(30.0, min(95.0, state["humidity"] + random.uniform(-1.0, 1.0))), 1)
            state["lightLux"] = random.randint(300, 1400)
            state["soilTemp"] = round(state["temperature"] - 2.3, 1)

            # Local AUTO logic matching ESP32 firmware
            if state["mode"] == "AUTO":
                if state["soilMoisture"] < 30.0: state["pumpStatus"] = "ON"
                elif state["soilMoisture"] > 60.0: state["pumpStatus"] = "OFF"
                if state["temperature"] > 35.0: state["fanStatus"] = "ON"
                elif state["temperature"] < 30.0: state["fanStatus"] = "OFF"

            payload = {
                "deviceId": f"FARM-{FARM_ID}",
                "timestamp": int(time.time()),
                "soilMoisture": state["soilMoisture"],
                "temperature": state["temperature"],
                "humidity": state["humidity"],
                "lightLux": state["lightLux"],
                "soilTemp": state["soilTemp"],
                "pumpStatus": state["pumpStatus"],
                "fanStatus": state["fanStatus"],
                "wifiRSSI": random.randint(-68, -48),
                "battery": state["battery"],
            }
            client.publish(TOPIC_SENSORS, json.dumps(payload), qos=1)
            print(f"[SIM] >>> Published {TOPIC_SENSORS}: {payload}")
            time.sleep(args.interval)
    except KeyboardInterrupt:
        print("\n[SIM] Stopped. Wait 2 minutes to verify DEVICE OFFLINE alert on dashboard.")
    finally:
        client.loop_stop()
        client.disconnect()

if __name__ == "__main__":
    main()
