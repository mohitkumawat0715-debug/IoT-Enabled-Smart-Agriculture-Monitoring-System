"""
Predict Moisture in 6 Hours & Next Irrigation Time (with Weather API)
Run: python predict.py --moisture 45 --drop-rate 2.5 --temp 32 --humidity 50
"""
import argparse
import datetime
import os
import joblib
import pandas as pd
import requests
from dotenv import load_dotenv

load_dotenv()

MODEL_PATH = os.path.join(os.path.dirname(__file__), "irrigation_lr.joblib")

def fetch_rain_probability(city: str) -> float:
    api_key = os.getenv("OWM_API_KEY", "")
    if not api_key or "YOUR_" in api_key:
        return 0.0
    try:
        url = f"https://api.openweathermap.org/data/2.5/forecast?q={city}&cnt=2&units=metric&appid={api_key}"
        data = requests.get(url, timeout=8).json()
        pops = [item.get("pop", 0.0) for item in data.get("list", [])]
        return max(pops) * 100.0 if pops else 0.0
    except Exception:
        return 0.0

def predict_irrigation(moisture_now: float, drop_rate_hr: float, temp_c: float,
                       humidity_pct: float, light_lux: int = 850,
                       rain_prob_override: float | None = None):
    threshold = float(os.getenv("SOIL_THRESHOLD", "30.0"))
    city = os.getenv("FARM_CITY", "Kota,IN")
    rain_prob = rain_prob_override if rain_prob_override is not None else fetch_rain_probability(city)

    # 1. ML 6-hour Moisture Prediction (if model trained)
    predicted_6h = None
    if os.path.exists(MODEL_PATH):
        bundle = joblib.load(MODEL_PATH)
        row = pd.DataFrame([{
            "soilMoisture": moisture_now,
            "temperature": temp_c,
            "humidity": humidity_pct,
            "lightLux": light_lux,
            "drop_rate_1h": drop_rate_hr,
        }])
        predicted_6h = round(float(bundle["model"].predict(row)[0]), 1)

    # 2. Physics + Weather Formula for Next Irrigation Time
    if moisture_now <= threshold:
        hours_left = 0.0
    else:
        safe_rate = max(drop_rate_hr, 0.2)
        hours_left = (moisture_now - threshold) / safe_rate
        if temp_c > 35.0:
            hours_left *= 0.8
        if humidity_pct > 80.0:
            hours_left *= 1.2
        if rain_prob > 70.0:
            hours_left += 12.0

    eta = datetime.datetime.now() + datetime.timedelta(hours=hours_left)

    if rain_prob > 70.0:
        advice = f"SKIP Irrigation — Rain Forecast ({rain_prob:.0f}%) in next 6h"
    elif hours_left <= 0.05:
        advice = "URGENT: Soil below 30% — Start Pump NOW"
    elif hours_left < 1.0:
        advice = f"URGENT: Irrigate in {int(round(hours_left * 60))} min"
    else:
        advice = f"Next Irrigation Needed in ~{hours_left:.1f} Hours at {eta.strftime('%I:%M %p')}"

    return {
        "moisture_now": moisture_now,
        "predicted_moisture_6h": predicted_6h,
        "hours_left": round(hours_left, 2),
        "rain_prob_pct": round(rain_prob, 1),
        "recommendation": advice,
    }

if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--moisture", type=float, default=45.0)
    p.add_argument("--drop-rate", type=float, default=2.5)
    p.add_argument("--temp", type=float, default=32.0)
    p.add_argument("--humidity", type=float, default=50.0)
    p.add_argument("--rain", type=float, default=None, help="Override rain probability % for testing")
    args = p.parse_args()

    result = predict_irrigation(args.moisture, args.drop_rate, args.temp, args.humidity, rain_prob_override=args.rain)
    print("\n=== Predictive Irrigation Result ===")
    for k, v in result.items():
        print(f"  {k}: {v}")
