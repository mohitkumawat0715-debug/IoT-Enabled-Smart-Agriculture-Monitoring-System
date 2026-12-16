"""
Train Linear Regression Model to Predict Soil Moisture 6 Hours Ahead
Works with as little as 24-48 hours of 15-minute sensor telemetry.
Target Accuracy: < 5% MAE on holdout test set.

Run: python train_model.py
"""
import os
import joblib
import numpy as np
import pandas as pd
import requests
from dotenv import load_dotenv
from sklearn.linear_model import LinearRegression
from sklearn.metrics import mean_absolute_error, r2_score

load_dotenv()

MODEL_PATH = os.path.join(os.path.dirname(__file__), "irrigation_lr.joblib")

def generate_synthetic_48h_data(hours: int = 48) -> pd.DataFrame:
    """Generates realistic 48h 15-min Kota Rajasthan field data when ThingSpeak is empty."""
    np.random.seed(42)
    steps = hours * 4  # 4 readings per hour (every 15 min)
    times = pd.date_range(end=pd.Timestamp.now(), periods=steps, freq="15min")

    moisture = 62.0
    rows = []
    for i, ts in enumerate(times):
        hour_of_day = ts.hour + ts.minute / 60.0
        temp = 29.0 + 7.5 * np.sin((hour_of_day - 9) * np.pi / 12) + np.random.normal(0, 0.3)
        hum  = 58.0 - 15.0 * np.sin((hour_of_day - 9) * np.pi / 12) + np.random.normal(0, 1.0)
        lux  = max(0, int(1200 * np.sin((hour_of_day - 6) * np.pi / 12))) if 6 <= hour_of_day <= 18 else 10

        # Physical drying rate increases with heat & decreases with humidity
        evap_per_15m = max(0.15, 0.45 + 0.03 * (temp - 28.0) - 0.005 * (hum - 50.0))
        moisture -= evap_per_15m + np.random.normal(0, 0.08)
        pump = 0
        if moisture < 29.0:
            moisture = 64.0  # Irrigation cycle refilled soil
            pump = 1

        rows.append({
            "timestamp": ts,
            "soilMoisture": round(float(np.clip(moisture, 15, 90)), 2),
            "temperature": round(float(temp), 2),
            "humidity": round(float(np.clip(hum, 15, 95)), 2),
            "lightLux": lux,
            "pumpStatus": pump,
        })
    return pd.DataFrame(rows)

def fetch_thingspeak_48h() -> pd.DataFrame | None:
    channel_id = os.getenv("THINGSPEAK_CHANNEL_ID", "")
    read_key   = os.getenv("THINGSPEAK_READ_API_KEY", "")
    if not channel_id or "YOUR_" in read_key or channel_id == "1234567":
        return None
    url = f"https://api.thingspeak.com/channels/{channel_id}/feeds.json?api_key={read_key}&results=192"
    resp = requests.get(url, timeout=10).json()
    feeds = resp.get("feeds", [])
    if len(feeds) < 40:
        return None
    df = pd.DataFrame([{
        "timestamp": pd.to_datetime(f["created_at"]),
        "soilMoisture": float(f["field1"]),
        "temperature": float(f["field2"]),
        "humidity": float(f["field3"]),
        "lightLux": float(f.get("field4") or 0),
        "pumpStatus": int(float(f.get("field6") or 0)),
    } for f in feeds if f.get("field1") and f.get("field2") and f.get("field3")])
    return df if len(df) >= 40 else None

def main():
    df = fetch_thingspeak_48h()
    if df is None:
        print("[TRAIN] ThingSpeak keys not configured -> Using 48h synthetic Rajasthan field dataset.")
        df = generate_synthetic_48h_data(hours=48)
    else:
        print(f"[TRAIN] Loaded {len(df)} live readings from ThingSpeak.")

    # Feature engineering: 6h = 24 steps (15-min interval)
    HORIZON_STEPS = 24
    df["soil_1h_ago"] = df["soilMoisture"].shift(4)
    df["drop_rate_1h"] = df["soil_1h_ago"] - df["soilMoisture"]
    df["target_soil_6h"] = df["soilMoisture"].shift(-HORIZON_STEPS)

    # Exclude irrigation jump rows so model learns pure drying physics
    df = df.dropna()
    df = df[(df["target_soil_6h"] <= df["soilMoisture"] + 1.0) & (df["drop_rate_1h"] >= -0.5)]

    features = ["soilMoisture", "temperature", "humidity", "lightLux", "drop_rate_1h"]
    X = df[features]
    y = df["target_soil_6h"]

    # Chronological 80/20 split (no time-series leakage)
    split = int(len(df) * 0.8)
    X_train, X_test = X.iloc[:split], X.iloc[split:]
    y_train, y_test = y.iloc[:split], y.iloc[split:]

    model = LinearRegression()
    model.fit(X_train, y_train)
    preds = model.predict(X_test)

    mae = mean_absolute_error(y_test, preds)
    r2  = r2_score(y_test, preds)
    print(f"[TRAIN] Holdout Test MAE: {mae:.2f}% (< 5% target) | R2: {r2:.3f}")

    joblib.dump({"model": model, "features": features, "mae": mae}, MODEL_PATH)
    print(f"[TRAIN] Saved model to {MODEL_PATH}")

if __name__ == "__main__":
    main()
