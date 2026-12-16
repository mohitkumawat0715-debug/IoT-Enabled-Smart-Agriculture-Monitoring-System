"""
Generate All 4 Publication-Quality Chapter 4 Figures (300 DPI)
for the Final B.Tech Project Report (Times New Roman Academic Style).

Install: pip install matplotlib numpy
Run:     python report/generate_report_graphs.py
"""
import os
import matplotlib.pyplot as plt

OUT_DIR = os.path.join(os.path.dirname(__file__), "figures")
os.makedirs(OUT_DIR, exist_ok=True)
plt.rcParams["font.family"] = "serif"

# --- Fig 4.1: Soil Moisture Accuracy (Avg Error = 7.2%) ---
samples = list(range(1, 11))
ref_soil = [7.0, 15.0, 24.0, 29.0, 43.0, 46.5, 55.5, 73.5, 85.5, 87.0]
esp_soil = [6.3, 13.7, 22.1, 31.1, 40.0, 49.5, 58.9, 68.9, 80.0, 92.1]

plt.figure(figsize=(7.5, 4.2))
plt.plot(samples, ref_soil, "o-", linewidth=2, color="#1d4ed8", label="Handheld Reference Meter (%)")
plt.plot(samples, esp_soil, "s--", linewidth=2, color="#16a34a", label="ESP32 Calibrated (%) — Avg Err 7.2%")
plt.title("Fig 4.1: ESP32 Calibrated vs. Reference Soil Moisture Accuracy")
plt.xlabel("Sample Number"); plt.ylabel("Soil Moisture (%)")
plt.grid(True, alpha=0.3); plt.legend(); plt.tight_layout()
plt.savefig(os.path.join(OUT_DIR, "fig4_1_soil_accuracy.png"), dpi=300); plt.close()

# --- Fig 4.2: 56.5-Hour Off-Grid Battery Discharge Curve ---
hrs = [0, 6, 12, 18, 24, 30, 36, 42, 48, 54, 56.5]
bat = [100, 90, 80, 71, 61, 51, 42, 32, 21, 9, 0]

plt.figure(figsize=(7.5, 4.2))
plt.plot(hrs, bat, "o-", linewidth=2.5, color="#15803d", label="5200mAh 18650 Pack (No Solar)")
plt.axvline(48, color="#dc2626", linestyle="--", label="48-Hour Design Target")
plt.title("Fig 4.2: Off-Grid Battery Discharge Curve (Tested: 56.5 Hours)")
plt.xlabel("Elapsed Time Without Solar (Hours)"); plt.ylabel("Battery Charge (%)")
plt.ylim(0, 105); plt.grid(True, alpha=0.3); plt.legend(); plt.tight_layout()
plt.savefig(os.path.join(OUT_DIR, "fig4_2_battery_discharge.png"), dpi=300); plt.close()

# --- Fig 4.3: 7-Day Water Usage Bar Chart (36.7% Saving) ---
days = ["Mon", "Tue", "Wed\n(Rain)", "Thu", "Fri", "Sat\n(Rain)", "Sun"]
manual = [150] * 7
smart  = [110, 100, 50, 120, 95, 80, 110]
x = range(len(days))

plt.figure(figsize=(7.8, 4.2))
plt.bar([i - 0.18 for i in x], manual, width=0.35, color="#94a3b8", label="Manual Fixed (150 L/day)")
plt.bar([i + 0.18 for i in x], smart,  width=0.35, color="#16a34a", label="Smart IoT (Avg 95 L/day — 36.7% Saved)")
plt.xticks(x, days); plt.ylabel("Water Consumption (Liters)")
plt.title("Fig 4.3: 7-Day Water Usage Comparison (1,050 L vs. 665 L)")
plt.grid(axis="y", alpha=0.3); plt.legend(); plt.tight_layout()
plt.savefig(os.path.join(OUT_DIR, "fig4_3_water_savings.png"), dpi=300); plt.close()

# --- Fig 4.4: 24-Hour Pump Operation State Timeline ---
t_hr = [0, 7.1, 7.1, 7.35, 7.35, 16.5, 16.5, 16.7, 16.7, 24]
p_st = [0, 0,   1,   1,    0,    0,    1,    1,    0,    0]

plt.figure(figsize=(7.8, 3.2))
plt.step(t_hr, p_st, where="post", linewidth=2.5, color="#16a34a")
plt.fill_between(t_hr, p_st, step="post", alpha=0.25, color="#16a34a")
plt.axvspan(12, 15, color="#fca5a5", alpha=0.25, label="Peak Heat Defer Window (12:00-15:00 IST)")
plt.yticks([0, 1], ["OFF (0)", "ON (1)"]); plt.xlim(0, 24)
plt.xlabel("Time of Day (IST Hours)"); plt.title("Fig 4.4: 24-Hour Pump State Timeline (Zero Midday Evaporation / Flapping)")
plt.grid(True, alpha=0.3); plt.legend(loc="upper right"); plt.tight_layout()
plt.savefig(os.path.join(OUT_DIR, "fig4_4_pump_timeline.png"), dpi=300); plt.close()

print(f"All 4 Chapter 4 figures exported at 300 DPI to: {OUT_DIR}")
