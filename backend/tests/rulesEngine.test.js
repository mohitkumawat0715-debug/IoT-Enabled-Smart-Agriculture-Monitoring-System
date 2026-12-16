const test = require('node:test');
const assert = require('node:assert/strict');
const { evaluateRules } = require('../src/services/rulesEngine');

test('Case 1: Soil 25%, Light 800, Time 8 AM IST, Rain 10% -> Pump ON', () => {
  const res = evaluateRules(
    { soilMoisture: 25, temperature: 28, lightLux: 800, pumpStatus: 'OFF', mode: 'AUTO' },
    { rainProb: 10 },
    { active: false },
    { istHourOverride: 8 }
  );
  assert.equal(res.pump, 'ON');
  assert.equal(res.reason, 'SOIL_DRY_GOOD_TIME');
});

test('Case 2: Soil 25%, Light 800, Time 1 PM IST, Rain 10% -> Pump OFF (Peak Heat Wait)', () => {
  const res = evaluateRules(
    { soilMoisture: 25, temperature: 34, lightLux: 800, pumpStatus: 'OFF', mode: 'AUTO' },
    { rainProb: 10 },
    { active: false },
    { istHourOverride: 13 }
  );
  assert.equal(res.pump, 'OFF');
  assert.equal(res.reason, 'WAIT_PEAK_HEAT');
});

test('Case 3: Soil 25%, Light 800, Time 8 AM IST, Rain 80% -> Pump OFF (Rain Skip + 50L Saved)', () => {
  const res = evaluateRules(
    { soilMoisture: 25, temperature: 27, lightLux: 800, pumpStatus: 'OFF', mode: 'AUTO' },
    { rainProb: 80 },
    { active: false },
    { istHourOverride: 8 }
  );
  assert.equal(res.pump, 'OFF');
  assert.equal(res.reason, 'RAIN_SKIP');
  assert.equal(res.waterSavedLiters, 50);
});

test('Case 4: Soil 65%, Light 800, Time 8 AM IST, Rain 10% -> Pump OFF (Soil Wet)', () => {
  const res = evaluateRules(
    { soilMoisture: 65, temperature: 28, lightLux: 800, pumpStatus: 'ON', mode: 'AUTO' },
    { rainProb: 10 },
    { active: false },
    { istHourOverride: 8 }
  );
  assert.equal(res.pump, 'OFF');
  assert.equal(res.reason, 'SOIL_WET_CUTOFF');
});

test('Case 5: Soil 45%, Light 800, Time 8 AM IST, Rain 10% -> NO_CHANGE (Hysteresis)', () => {
  const res = evaluateRules(
    { soilMoisture: 45, temperature: 28, lightLux: 800, pumpStatus: 'ON', mode: 'AUTO' },
    { rainProb: 10 },
    { active: false },
    { istHourOverride: 8 }
  );
  assert.equal(res.pump, 'NO_CHANGE');
  assert.equal(res.reason, 'HYSTERESIS_HOLD');
});

test('Safety: Pump auto-OFF after 30 min continuous ON', () => {
  const res = evaluateRules(
    { soilMoisture: 28, temperature: 28, lightLux: 800, pumpStatus: 'ON', mode: 'AUTO' },
    { rainProb: 0 },
    { active: false },
    { istHourOverride: 8, pumpOnMinutes: 30 }
  );
  assert.equal(res.pump, 'OFF');
  assert.equal(res.reason, 'MAX_RUNTIME_30M_COOLDOWN');
});

test('Safety: Stale sensor data (> 10 min) forces Pump OFF', () => {
  const now = Date.now();
  const res = evaluateRules(
    { soilMoisture: 20, temperature: 28, lightLux: 800, pumpStatus: 'ON', mode: 'AUTO', timestampMs: now - 11 * 60 * 1000 },
    { rainProb: 0 },
    { active: false },
    { nowMs: now, istHourOverride: 8 }
  );
  assert.equal(res.pump, 'OFF');
  assert.equal(res.reason, 'SENSOR_OFFLINE_FAILSAFE');
});
