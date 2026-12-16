"""
Smart Agriculture ESP32 Simulator (MODE 2 - No Hardware Required)
- Publishes exact ESP32 JSON every 10 seconds to farm/001/sensors
- Simulates realistic soil drying: starts at 60%, drops 2% per minute (~0.33% per 10s)
- Subscribes to farm/001/control -> logs "Pump ON Received" / "Pump OFF Received" in < 1s
- Automatically turns Pump ON when soil < 30% (AUTO mode) and OFF when soil > 60%

Install: pip install paho-mqtt python-dotenv
Run:     python simulator.py
"""
import json
import os
import random
import time
import paho.mqtt.client as mqtt

try:
    from dotenv import load_dotenv
    load_dotenv()
except ImportError:
    pass

BROKER   = os.getenv("MQTT_BROKER", "localhost")
PORT     = int(os.getenv("MQTT_PORT", "1883"))
FARM_ID  = os.getenv("FARM_ID", "001")
INTERVAL = 10  # Publish every 10 seconds

TOPIC_SENSORS = f"farm/{FARM_ID}/sensors"
TOPIC_CONTROL = f"farm/{FARM_ID}/control"
TOPIC_STATUS  = f"farm/{FARM_ID}/status"

state = {
    "soilMoisture": 60.0,   # Starts at 60% -> drops 2%/min (~0.333% every 10s)
    "temperature": 28.4,
    "humidity": 65.2,
    "lightLux": 850,
    "soilTemp": 26.1,
    "pumpStatus": "OFF",
    "fanStatus": "OFF",
    "lightStatus": "OFF",
    "mode": "AUTO",
    "battery": 85,
}

def publish_status(client, event="CONTROL_ACK"):
    msg = {
        "deviceId": f"FARM-{FARM_ID}",
        "online": True,
        "event": event,
        "mode": state["mode"],
        "pump": state["pumpStatus"],
        "fan": state["fanStatus"],
        "light": state["lightStatus"],
        "timestamp": int(time.time()),
    }
    client.publish(TOPIC_STATUS, json.dumps(msg), qos=1, retain=True)

def on_connect(client, userdata, flags, reason_code, properties=None):
    print(f"[SIM] Connected to MQTT Broker {BROKER}:{PORT} (rc={reason_code})")
    client.subscribe(TOPIC_CONTROL, qos=1)
    print(f"[SIM] Listening for remote commands on {TOPIC_CONTROL}")
    publish_status(client, "ONLINE")

def on_message(client, userdata, msg):
    try:
        cmd = json.loads(msg.payload.decode())
        if "mode" in cmd:
            state["mode"] = cmd["mode"]
        if "pump" in cmd:
            state["pumpStatus"] = cmd["pump"]
            print(f"\n>>> [SIM] Pump {cmd['pump']} Received (Mode: {state['mode']}) <<<\n")
        if "fan" in cmd:
            state["fanStatus"] = cmd["fan"]
            print(f">>> [SIM] Fan {cmd['fan']} Received <<<")
        if "light" in cmd:
            state["lightStatus"] = cmd["light"]
            print(f">>> [SIM] Light {cmd['light']} Received <<<")
        publish_status(client, "CONTROL_ACK")
    except Exception as exc:
        print(f"[SIM] Invalid control payload: {exc}")

def main():
    client = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2, client_id=f"ESP32-SIM-{FARM_ID}")
    client.on_connect = on_connect
    client.on_message = on_message

    print(f"[SIM] Starting Smart Agriculture Simulator -> Broker: {BROKER}:{PORT}")
    client.connect(BROKER, PORT, keepalive=60)
    client.loop_start()

    try:
        while True:
            # Soil physics: -2%/min (-0.333% per 10s) when pump OFF, +4% per 10s when pump ON
            if state["pumpStatus"] == "ON":
                state["soilMoisture"] = round(min(70.0, state["soilMoisture"] + 4.0), 1)
            else:
                state["soilMoisture"] = round(max(15.0, state["soilMoisture"] - (2.0 / 6.0)), 1)

            state["temperature"] = round(max(22.0, min(42.0, state["temperature"] + random.uniform(-0.3, 0.3))), 1)
            state["humidity"]    = round(max(35.0, min(85.0, state["humidity"] + random.uniform(-0.5, 0.5))), 1)
            state["lightLux"]    = random.randint(780, 920)
            state["soilTemp"]    = round(state["temperature"] - 2.3, 1)

            # Local Hysteresis Automation (AUTO mode)
            if state["mode"] == "AUTO":
                if state["soilMoisture"] < 25.0 and state["pumpStatus"] == "OFF":
                    state["pumpStatus"] = "ON"
                    print("[AUTO] Soil < 25% -> Pump ON (Auto-Triggered)")
                    publish_status(client, "LOCAL_AUTO")
                elif state["soilMoisture"] > 60.0 and state["pumpStatus"] == "ON":
                    state["pumpStatus"] = "OFF"
                    print("[AUTO] Soil > 60% -> Pump OFF (Cutoff)")
                    publish_status(client, "LOCAL_AUTO")

                if state["lightLux"] > 500 and state["lightStatus"] == "ON":
                    state["lightStatus"] = "OFF"
                    print("[AUTO] Light > 500 Lux -> Grow Light AUTO OFF")
                    publish_status(client, "LOCAL_AUTO")
                elif state["lightLux"] < 200 and state["lightStatus"] == "OFF":
                    state["lightStatus"] = "ON"
                    print("[AUTO] Light < 200 Lux -> Grow Light AUTO ON")
                    publish_status(client, "LOCAL_AUTO")

                if state["temperature"] > 32.0 and state["fanStatus"] == "OFF":
                    state["fanStatus"] = "ON"
                    print("[AUTO] Temp > 32C -> Fan AUTO ON")
                    publish_status(client, "LOCAL_AUTO")
                elif state["temperature"] < 28.0 and state["fanStatus"] == "ON":
                    state["fanStatus"] = "OFF"
                    print("[AUTO] Temp < 28C -> Fan AUTO OFF")
                    publish_status(client, "LOCAL_AUTO")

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
                "wifiRSSI": random.randint(-60, -48),
                "battery": state["battery"],
            }
            client.publish(TOPIC_SENSORS, json.dumps(payload), qos=1)
            client.publish("farm/sensors", json.dumps(payload), qos=1)
            print(f"[SIM] Published (farm/sensors & {TOPIC_SENSORS}): {json.dumps(payload)}")
            time.sleep(INTERVAL)
    except KeyboardInterrupt:
        print("\n[SIM] Simulator stopped by user.")
    finally:
        client.loop_stop()
        client.disconnect()

if __name__ == "__main__":
    main()
