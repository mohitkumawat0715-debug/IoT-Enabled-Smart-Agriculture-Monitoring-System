#ifndef PH_EC_SENSOR_H
#define PH_EC_SENSOR_H

#include <Arduino.h>

// Conflict-free ADC1 pins (Battery monitor moved to GPIO 39 VN when Exp 1 active)
#define PIN_PH_ADC      32    // ADC1_CH4 - pH-4502C analog output (0-3.3V scaled)
#define PIN_EC_ADC      33    // ADC1_CH5 - Analog TDS/EC module (powered at 3.3V)

// 3-Point Buffer Calibration Voltages (Measure once in pH 4.0, 7.0, 10.0 buffers)
#define PH_VOLT_4_0     2.032f
#define PH_VOLT_7_0     1.500f
#define PH_VOLT_10_0    0.975f

struct SoilChemData {
  float ph;           // 0.0 - 14.0
  float ecMsCm;       // 0.0 - 4.0 mS/cm
  const char* phAdvice;
  const char* ecAdvice;
};

static float readAvgVoltage(uint8_t pin, uint8_t samples = 10) {
  long sum = 0;
  for (uint8_t i = 0; i < samples; i++) {
    sum += analogRead(pin);
    delay(10);
  }
  return ((float)sum / samples) * (3.3f / 4095.0f);
}

/**
 * 3-Point Piecewise Linear pH Calibration (pH 4.0, 7.0, 10.0 buffers)
 * + Temperature-Compensated EC (mS/cm) Reading
 */
inline SoilChemData readPhAndEc(float soilTempC = 25.0f) {
  SoilChemData out = {7.0f, 1.0f, "OPTIMAL", "OPTIMAL"};

  // 1. pH Calculation (Piecewise 4-7 and 7-10 slopes for higher accuracy)
  float vPh = readAvgVoltage(PIN_PH_ADC);
  if (vPh >= PH_VOLT_7_0) {
    float slopeAcid = (7.0f - 4.0f) / (PH_VOLT_7_0 - PH_VOLT_4_0);
    out.ph = 7.0f + (vPh - PH_VOLT_7_0) * slopeAcid;
  } else {
    float slopeAlk = (10.0f - 7.0f) / (PH_VOLT_10_0 - PH_VOLT_7_0);
    out.ph = 7.0f + (vPh - PH_VOLT_7_0) * slopeAlk;
  }
  out.ph = constrain(roundf(out.ph * 100.0f) / 100.0f, 0.0f, 14.0f);

  // 2. EC Calculation (DFRobot/Gravity TDS polynomial -> mS/cm with temp comp)
  float vEc = readAvgVoltage(PIN_EC_ADC);
  float compCoeff = 1.0f + 0.02f * (soilTempC - 25.0f);
  float vComp = vEc / compCoeff;
  float tdsPpm = (133.42f * vComp * vComp * vComp - 255.86f * vComp * vComp + 857.39f * vComp) * 0.5f;
  out.ecMsCm = constrain(roundf((tdsPpm / 500.0f) * 100.0f) / 100.0f, 0.0f, 5.0f);

  // 3. Agronomic Alerts
  if (out.ph < 5.5f)      out.phAdvice = "Soil Acidic - Add Lime";
  else if (out.ph > 8.0f) out.phAdvice = "Soil Alkaline - Add Gypsum/Sulphur";

  if (out.ecMsCm > 2.0f)      out.ecAdvice = "Over-Fertilized - Flush with Water";
  else if (out.ecMsCm < 0.5f) out.ecAdvice = "Nutrient Deficient - Add Fertilizer";

  return out;
}

#endif // PH_EC_SENSOR_H
