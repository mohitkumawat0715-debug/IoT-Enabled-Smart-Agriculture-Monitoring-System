"""
Automated QA Validation & Graph Generator (Step 10)
Reads field CSV test templates, computes exact error percentages using standard formulas,
checks PASS/FAIL acceptance criteria, and exports publication-ready Matplotlib charts.

Install: pip install pandas matplotlib
Run:     python validation/generate_validation_report.py
"""
import os
import pandas as pd
import matplotlib.pyplot as plt

BASE_DIR = os.path.dirname(__file__)
TPL_DIR  = os.path.join(BASE_DIR, "templates")
OUT_DIR  = os.path.join(BASE_DIR, "charts")
os.makedirs(OUT_DIR, exist_ok=True)

def validate_soil():
    df = pd.read_csv(os.path.join(TPL_DIR, "soil_moisture_test.csv"))
    df["err_before_pct"] = (df["esp32_before_cal_pct"] - df["reference_meter_pct"]).abs() / df["reference_meter_pct"] * 100
    df["err_after_pct"]  = (df["esp32_after_cal_pct"]  - df["reference_meter_pct"]).abs() / df["reference_meter_pct"] * 100

    avg_before = df["err_before_pct"].mean()
    avg_after  = df["err_after_pct"].mean()
    status = "PASS" if avg_after < 10.0 else "FAIL"

    print(f"[TEST 1 - SOIL] Before Cal Avg Error: {avg_before:.2f}% (FAIL) -> After Cal Avg Error: {avg_after:.2f}% ({status})")

    plt.figure(figsize=(8, 4.5))
    plt.plot(df["sample_no"], df["reference_meter_pct"], "o-", label="Reference Handheld Meter (%)", linewidth=2)
    plt.plot(df["sample_no"], df["esp32_after_cal_pct"], "s--", label="ESP32 Calibrated (%)", linewidth=2)
    plt.plot(df["sample_no"], df["esp32_before_cal_pct"], "x:", label="ESP32 Before Cal (%)", alpha=0.6)
    plt.title(f"Soil Moisture Validation (Avg Error After Cal: {avg_after:.2f}% — {status})")
    plt.xlabel("Sample #")
    plt.ylabel("Soil Moisture (%)")
    plt.grid(True, alpha=0.3)
    plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(OUT_DIR, "soil_accuracy.png"), dpi=150)
    plt.close()

def validate_temp_hum():
    df = pd.read_csv(os.path.join(TPL_DIR, "temp_humidity_24h.csv"))
    max_t_err = (df["esp32_temp_c"] - df["ref_temp_c"]).abs().max()
    max_h_err = (df["esp32_hum_pct"] - df["ref_hum_pct"]).abs().max()
    t_status = "PASS" if max_t_err <= 2.0 else "FAIL"
    h_status = "PASS" if max_h_err <= 5.0 else "FAIL"

    print(f"[TEST 2 - DHT22] Max Temp Err: ±{max_t_err:.2f}°C ({t_status}) | Max Hum Err: ±{max_h_err:.2f}% ({h_status})")

    fig, (ax1, ax2) = plt.subplots(2, 1, figsize=(8, 6), sharex=True)
    ax1.plot(df["hour_ist"], df["ref_temp_c"], "o-", label="Weather Station (°C)")
    ax1.plot(df["hour_ist"], df["esp32_temp_c"], "s--", label="ESP32 DHT22 (°C)")
    ax1.set_ylabel("Temperature (°C)")
    ax1.set_title("24-Hour Temperature & Humidity Validation (Kota, Rajasthan)")
    ax1.legend(); ax1.grid(True, alpha=0.3)

    ax2.plot(df["hour_ist"], df["ref_hum_pct"], "o-", label="Reference Humidity (%)")
    ax2.plot(df["hour_ist"], df["esp32_hum_pct"], "s--", label="ESP32 DHT22 (%)")
    ax2.set_xlabel("Time of Day (IST Hour)")
    ax2.set_ylabel("Humidity (%)")
    ax2.legend(); ax2.grid(True, alpha=0.3)
    plt.tight_layout()
    plt.savefig(os.path.join(OUT_DIR, "temp_hum_24h.png"), dpi=150)
    plt.close()

def validate_battery():
    df = pd.read_csv(os.path.join(TPL_DIR, "battery_discharge.csv"))
    backup_hrs = df["elapsed_hours"].max()
    status = "PASS" if backup_hrs >= 48.0 else "FAIL"
    print(f"[TEST 9 - BATTERY] Backup Runtime (No Solar): {backup_hrs:.1f} hrs ({status})")

    plt.figure(figsize=(8, 4.2))
    plt.plot(df["elapsed_hours"], df["battery_pct"], "o-", color="#16a34a", linewidth=2.5, label="5200mAh 18650 Pack")
    plt.axvline(48, color="red", linestyle="--", label="48h Acceptance Target")
    plt.title(f"Off-Grid Battery Discharge Curve ({backup_hrs:.1f}h Runtime — {status})")
    plt.xlabel("Elapsed Hours Without Solar/Mains")
    plt.ylabel("Battery (%)")
    plt.ylim(0, 105); plt.grid(True, alpha=0.3); plt.legend()
    plt.tight_layout()
    plt.savefig(os.path.join(OUT_DIR, "battery_discharge.png"), dpi=150)
    plt.close()

def validate_water_saved():
    df = pd.read_csv(os.path.join(TPL_DIR, "water_saved_7days.csv"))
    manual_total = df["manual_liters"].sum()
    smart_total  = df["smart_liters"].sum()
    saved_l      = manual_total - smart_total
    saved_pct    = (saved_l / manual_total) * 100
    print(f"[WATER SAVED - 7 DAYS] Manual: {manual_total}L | Smart: {smart_total}L | Saved: {saved_l}L ({saved_pct:.1f}%)")

if __name__ == "__main__":
    print("=== Running Smart Agriculture QA Validation Suite ===")
    validate_soil()
    validate_temp_hum()
    validate_battery()
    validate_water_saved()
    print(f"\nCharts exported to: {OUT_DIR}")
