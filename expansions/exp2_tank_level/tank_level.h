#ifndef TANK_LEVEL_H
#define TANK_LEVEL_H

#include <Arduino.h>

// Conflict-free pins (Relays use GPIO 23, 25, 26, 27 from Step 2)
// NOTE: JSN-SR04T ECHO is 5V -> MUST use 1kΩ + 2kΩ voltage divider to GPIO 19 (3.3V)!
#define PIN_ULTRA_TRIG      18
#define PIN_ULTRA_ECHO      19

#define TANK_HEIGHT_CM      150.0f  // Configurable tank depth (cm)
#define TANK_BLIND_ZONE_CM  20.0f   // JSN-SR04T minimum sensing distance
#define TANK_CAPACITY_L     1000.0f // Tank volume in Liters

struct TankStatus {
  float distanceCm;
  float levelPct;
  float liters;
  bool  valid;
  bool  allowPumpRun;     // Safety Interlock: false if < 20% (Dry-run) or > 95% (Overflow)
  const char* alert;
};

inline void initTankSensor() {
  pinMode(PIN_ULTRA_TRIG, OUTPUT);
  pinMode(PIN_ULTRA_ECHO, INPUT);
  digitalWrite(PIN_ULTRA_TRIG, LOW);
}

/**
 * Reads JSN-SR04T waterproof ultrasonic sensor (median of 5 pings)
 * and enforces Dry-Run (<20%) & Overflow (>95%) pump interlocks.
 */
inline TankStatus readTankLevel(bool irrigationNeeded = false) {
  TankStatus ts = {0, 0, 0, false, true, "OK"};
  float readings[5];
  uint8_t good = 0;

  for (uint8_t i = 0; i < 5; i++) {
    digitalWrite(PIN_ULTRA_TRIG, LOW);
    delayMicroseconds(2);
    digitalWrite(PIN_ULTRA_TRIG, HIGH);
    delayMicroseconds(15);
    digitalWrite(PIN_ULTRA_TRIG, LOW);

    unsigned long dur = pulseIn(PIN_ULTRA_ECHO, HIGH, 25000UL); // 25ms timeout (~4m)
    if (dur > 0) {
      float dist = (dur * 0.0343f) / 2.0f;
      if (dist >= TANK_BLIND_ZONE_CM && dist <= TANK_HEIGHT_CM + 10.0f) {
        readings[good++] = dist;
      }
    }
    delay(40);
  }

  if (good == 0) {
    ts.valid = false;
    ts.allowPumpRun = true; // Do not lock out if optional sensor unplugged
    ts.alert = "Tank Sensor Timeout";
    return ts;
  }

  // Sort for median
  for (uint8_t i = 0; i < good - 1; i++)
    for (uint8_t j = i + 1; j < good; j++)
      if (readings[j] < readings[i]) { float t = readings[i]; readings[i] = readings[j]; readings[j] = t; }

  ts.distanceCm = readings[good / 2];
  ts.levelPct   = constrain(((TANK_HEIGHT_CM - ts.distanceCm) / TANK_HEIGHT_CM) * 100.0f, 0.0f, 100.0f);
  ts.liters     = roundf((ts.levelPct / 100.0f) * TANK_CAPACITY_L);
  ts.valid      = true;

  // Pump Safety Interlocks
  if (ts.levelPct < 20.0f) {
    ts.allowPumpRun = false;
    ts.alert = "Tank Empty (<20%) - Pump OFF (Dry Run Protection)";
  } else if (ts.levelPct > 95.0f) {
    ts.allowPumpRun = false;
    ts.alert = "Tank Full (>95%) - Refill Pump OFF (Overflow Protection)";
  } else if (ts.levelPct < 30.0f && irrigationNeeded) {
    ts.allowPumpRun = true;
    ts.alert = "Low Water (<30%) - Irrigate Limited";
  }

  return ts;
}

#endif // TANK_LEVEL_H
