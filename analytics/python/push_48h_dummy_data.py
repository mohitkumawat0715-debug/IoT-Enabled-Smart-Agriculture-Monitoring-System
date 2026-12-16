"""
Push 48 Hours of Realistic Synthetic Data to ThingSpeak (No Hardware Required)
Uses ThingSpeak Bulk-Write JSON API to upload 192 readings (15-min interval) in seconds.

Run: python push_48h_dummy_data.py
"""
import datetime
import math
import os
import random
import requests
from dotenv import load_dotenv

load_dotenv()

CHANNEL_ID = os.getenv("THINGSPEAK_CHANNEL_ID", "")
WRITE_KEY  = os.getenv("THINGSPEAK_WRITE_API_KEY", "")

def main():
    if not CHANNEL_ID or not WRITE_KEY or "YOUR_" in WRITE_KEY:
        print("ERROR: Set THINGSPEAK_CHANNEL_ID and THINGSPEAK_WRITE_API_KEY in .env first.")
        return

    now = datetime.datetime.now(datetime.timezone.utc)
    updates = []
    moisture = 62.0

    # 192 points = 48 hours at 15-minute intervals
    for i in range(192):
        ts = now - datetime.timedelta(minutes=15 * (191 - i))
        hr = ts.hour + ts.minute / 60.0
        temp = round(29.0 + 7.0 * math.sin((hr - 9) * math.pi / 12) + random.uniform(-0.4, 0.4), 1)
        hum  = round(max(20.0, min(90.0, 56.0 - 14.0 * math.sin((hr - 9) * math.pi / 12))), 1)
        lux  = int(max(0, 1200 * math.sin((hr - 6) * math.pi / 12))) if 6 <= hr <= 18 else 15

        moisture = round(moisture - (0.55 if temp > 34 else 0.40) + random.uniform(-0.1, 0.1), 1)
        pump = 0
        if moisture < 29.0:
            pump = 1
            moisture = 63.0

        updates.append({
            "created_at": ts.strftime("%Y-%m-%d %H:%M:%S +0000"),
            "field1": moisture,
            "field2": temp,
            "field3": hum,
            "field4": lux,
            "field5": round(temp - 2.4, 1),
            "field6": pump,
            "field7": max(25, 95 - int(i / 6)),
        })

    # ThingSpeak Free Tier allows max 960 entries per bulk JSON request
    url = f"https://api.thingspeak.com/channels/{CHANNEL_ID}/bulk_update.json"
    payload = {"write_api_key": WRITE_KEY, "updates": updates}
    resp = requests.post(url, json=payload, timeout=20)
    print(f"[BULK UPLOAD] HTTP {resp.status_code} -> {resp.text}")
    print(f"Uploaded {len(updates)} readings (48h @ 15-min interval) to Channel {CHANNEL_ID}.")

if __name__ == "__main__":
    main()
