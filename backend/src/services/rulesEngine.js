/**
 * Smart Agriculture Centralized Rule Engine (Production Node.js Backend)
 * Implements all 5 Rule Sets + Safety Interlocks + Asia/Kolkata Timezone
 */

const DEFAULT_CONFIG = {
  soilLow: 30,
  soilHigh: 60,
  soilEmergencyNight: 25,
  soilScheduleMax: 70,
  tempHigh: 35,
  tempLow: 30,
  tempEmergency: 40,
  lightLow: 200,
  lightHigh: 500,
  rainSkipProb: 70,
  rainDelayProb: 40,
  maxPumpMinutes: 30,
  staleSensorMinutes: 10,
  maxTogglesPerHour: 10,
  avgWaterPerIrrigationLiters: 50,
};

/**
 * Extracts current hour (0-23) in Asia/Kolkata timezone from a Date or ISO/epoch input.
 */
function getIstHour(dateInput) {
  const dt = dateInput ? new Date(dateInput) : new Date();
  return Number(
    new Intl.DateTimeFormat('en-US', {
      timeZone: 'Asia/Kolkata',
      hour: 'numeric',
      hour12: false,
    }).format(dt)
  );
}

/**
 * Evaluates all 5 automation rule sets + safety interlocks.
 *
 * @param {object} sensorData  - { soilMoisture, temperature, humidity, lightLux, pumpStatus, fanStatus, mode, timestampMs }
 * @param {object} weatherData - { rainProb }
 * @param {object} schedule    - { active: boolean }
 * @param {object} state       - { nowMs, pumpOnMinutes, togglesLastHour, manualLockUntilMs }
 * @param {object} userConfig  - Optional dashboard threshold overrides
 */
function evaluateRules(sensorData, weatherData = {}, schedule = {}, state = {}, userConfig = {}) {
  const cfg = { ...DEFAULT_CONFIG, ...userConfig };
  const nowMs = state.nowMs ?? Date.now();
  const mode = sensorData.mode || 'AUTO';
  const rainProb = weatherData.rainProb ?? 0;
  const istHour = state.istHourOverride ?? getIstHour(nowMs);

  const result = {
    pump: 'NO_CHANGE',
    fan: 'NO_CHANGE',
    light: 'NO_CHANGE',
    reason: 'HYSTERESIS_HOLD',
    alerts: [],
    waterSavedLiters: 0,
  };

  // Safety 1: Stale sensor data (> 10 min) -> Force Pump OFF
  if (sensorData.timestampMs && nowMs - sensorData.timestampMs > cfg.staleSensorMinutes * 60 * 1000) {
    result.pump = 'OFF';
    result.reason = 'SENSOR_OFFLINE_FAILSAFE';
    result.alerts.push('Sensor Offline > 10 min — Pump Forced OFF');
    return result;
  }

  // Safety 2: Manual Override always wins (including 2-hour lock)
  if (mode !== 'AUTO' || (state.manualLockUntilMs && nowMs < state.manualLockUntilMs)) {
    result.reason = 'MANUAL_MODE_OVERRIDE';
    return result;
  }

  // Safety 3: Pump Flapping (> 10 toggles/hour)
  if ((state.togglesLastHour ?? 0) > cfg.maxTogglesPerHour) {
    result.pump = 'OFF';
    result.reason = 'PUMP_FLAPPING_LOCKOUT';
    result.alerts.push('Pump Flapping (>10/hr) — Automation Disabled, Check Sensor');
    return result;
  }

  // Safety 4: Pump Max Continuous Runtime (30 min)
  if (sensorData.pumpStatus === 'ON' && (state.pumpOnMinutes ?? 0) >= cfg.maxPumpMinutes) {
    result.pump = 'OFF';
    result.reason = 'MAX_RUNTIME_30M_COOLDOWN';
    result.alerts.push('Pump ran 30 min continuous — Forced OFF for 10 min cooldown');
    return result;
  }

  // Rule Set 4: Emergency Heat (> 40C -> Fan ON + Pump OFF)
  if (sensorData.temperature > cfg.tempEmergency) {
    result.fan = 'ON';
    result.pump = 'OFF';
    result.reason = 'EMERGENCY_HIGH_TEMP';
    result.alerts.push(`High Temperature (${sensorData.temperature}°C) — Fan ON, Pump OFF`);
    return result;
  }

  // Rule Set 4 (Normal): Fan & Grow Light
  if (sensorData.temperature > cfg.tempHigh) result.fan = 'ON';
  else if (sensorData.temperature < cfg.tempLow) result.fan = 'OFF';

  if (sensorData.lightLux < cfg.lightLow && istHour >= 6 && istHour <= 18) result.light = 'ON';
  else if (sensorData.lightLux > cfg.lightHigh) result.light = 'OFF';

  // Rule Set 1: Soil Wet Cutoff (> 60% -> Pump OFF)
  if (sensorData.soilMoisture > cfg.soilHigh) {
    result.pump = 'OFF';
    result.reason = 'SOIL_WET_CUTOFF';
    return result;
  }

  // Rule Set 3: Weather Rain Skip (> 70% -> Skip + Water Saved)
  if (rainProb > cfg.rainSkipProb) {
    if (sensorData.soilMoisture < cfg.soilLow || schedule.active) {
      result.pump = 'OFF';
      result.reason = 'RAIN_SKIP';
      result.waterSavedLiters = cfg.avgWaterPerIrrigationLiters;
      result.alerts.push(`Rain Expected (${rainProb}%) — Irrigation Skipped, Saved ~${cfg.avgWaterPerIrrigationLiters}L Water`);
    }
    return result;
  }

  // Rule Set 5: Custom Farmer Schedule (overrides threshold if soil < 70%)
  if (schedule.active && sensorData.soilMoisture < cfg.soilScheduleMax) {
    result.pump = 'ON';
    result.reason = 'FARMER_SCHEDULE_ACTIVE';
    return result;
  }

  // Rule Set 1 + 2: Soil Dry (< 30%) + Smart Timing & Light Windows
  if (sensorData.soilMoisture < cfg.soilLow) {
    if (rainProb >= cfg.rainDelayProb) {
      result.pump = 'OFF';
      result.reason = 'RAIN_DELAY_3H';
      result.alerts.push(`Moderate Rain Chance (${rainProb}%) — Delaying irrigation 3 hours`);
      return result;
    }

    const isMorningOrEvening = (istHour >= 6 && istHour <= 11) || (istHour >= 16 && istHour <= 18);
    const isPeakHeat = istHour >= 12 && istHour <= 15;
    const isNight = sensorData.lightLux < 100;

    if (isPeakHeat) {
      result.pump = 'OFF';
      result.reason = 'WAIT_PEAK_HEAT';
      return result;
    }

    if (isNight) {
      if (sensorData.soilMoisture < cfg.soilEmergencyNight) {
        result.pump = 'ON';
        result.reason = 'NIGHT_EMERGENCY_DRY';
      } else {
        result.pump = 'OFF';
        result.reason = 'NIGHT_WAIT';
      }
      return result;
    }

    if (isMorningOrEvening && sensorData.lightLux > 500) {
      result.pump = 'ON';
      result.reason = 'SOIL_DRY_GOOD_TIME';
      return result;
    }
  }

  // Between 30% and 60% -> Hysteresis (No Change)
  return result;
}

module.exports = { evaluateRules, getIstHour, DEFAULT_CONFIG };
