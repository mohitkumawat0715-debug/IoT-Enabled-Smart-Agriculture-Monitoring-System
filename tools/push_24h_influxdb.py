"""
Push 24 Hours (or 7 Days) of Realistic Field Telemetry Directly to InfluxDB
Tests all 6 Grafana Dashboard Panels without physical ESP32 hardware.

Install: pip install influxdb-client python-dotenv
Run:     python tools/push_24h_influxdb.py --days 7
"""
import argparse
import datetime
import math
import os
import random
from dotenv import load_dotenv
from influxdb_client import InfluxDBClient, Point, WritePrecision
from influxdb_client.client.write_api import SYNCHRONOUS

load_dotenv(os.path.join(os.path.dirname(__file__), "..", "infra", ".env"))

URL    = os.getenv("INFLUXDB_URL", "http://localhost:8086")
TOKEN  = os.getenv("INFLUXDB_TOKEN", "")
ORG    = os.getenv("INFLUXDB_ORG", "smart-agri")
BUCKET = os.getenv("INFLUXDB_BUCKET", "farm_data")

def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--days", type=int, default=1, help="Days of 1-min data to push (default: 1 = 24h)")
    parser.add_argument("--device", type=str, default="FARM-001")
    args = parser.parse_args()

    if not TOKEN or "replace-with" in TOKEN:
        print("ERROR: Set INFLUXDB_TOKEN in infra/.env first.")
        return

    client = InfluxDBClient(url=URL, token=TOKEN, org=ORG)
    write_api = client.write_api(write_options=SYNCHRONOUS)

    now = datetime.datetime.now(datetime.timezone.utc)
    total_mins = args.days * 24 * 60
    moisture = 55.0
    pump = 0
    points = []

    for i in range(total_mins):
        ts = now - datetime.timedelta(minutes=(total_mins - 1 - i))
        ist_hr = ((ts.hour + 5) + (ts.minute + 30) / 60.0) % 24.0

        temp = round(28.5 + 8.0 * math.sin((ist_hr - 9) * math.pi / 12) + random.uniform(-0.2, 0.2), 1)
        hum  = round(max(20.0, min(92.0, 60.0 - 16.0 * math.sin((ist_hr - 9) * math.pi / 12))), 1)
        lux  = int(max(0, 950 * math.sin((ist_hr - 6) * math.pi / 12))) if 6 <= ist_hr <= 18 else 12

        if pump == 1:
            moisture = min(65.0, moisture + 1.8)
            if moisture >= 61.0:
                pump = 0
        else:
            moisture = max(18.0, moisture - (0.06 if temp > 34 else 0.035))
            if moisture < 29.0 and (6 <= ist_hr <= 11 or 16 <= ist_hr <= 18):
                pump = 1

        fan = 1 if temp > 35.0 else (0 if temp < 30.0 else 0)
        battery = max(18, min(100, int(75 + 20 * math.sin((ist_hr - 8) * math.pi / 12))))

        p = (
            Point("sensors")
            .tag("deviceId", args.device)
            .field("soilMoisture", round(moisture, 1))
            .field("temperature", temp)
            .field("humidity", hum)
            .field("lightLux", lux)
            .field("soilTemp", round(temp - 2.3, 1))
            .field("pumpStatus", pump)
            .field("fanStatus", fan)
            .field("battery", battery)
            .field("wifiRSSI", random.randint(-72, -52))
            .time(ts, WritePrecision.S)
        )
        points.append(p)

    # Write in batches of 500 points
    for idx in range(0, len(points), 500):
        write_api.write(bucket=BUCKET, org=ORG, record=points[idx : idx + 500])

    print(f"[INFLUXDB] Pushed {len(points)} readings ({args.days} day(s)) for {args.device} to bucket '{BUCKET}'.")
    client.close()

if __name__ == "__main__":
    main()
