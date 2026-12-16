/**
 * IoT-Enabled Smart Agriculture Monitoring System - Step 3 Firmware
 * MCU: ESP32 DevKit V1 (30-Pin)
 * Features:
 *  - Modular non-blocking sensor reading (DHT22, Capacitive Soil, LDR, DS18B20)
 *  - 10-sample trimmed mean (median/average) filter + >20% spike rejection
 *  - MQTT Publish (farm/001/sensors) & Subscribe (farm/001/control, farm/001/config)
 *  - Active-LOW 4-channel relay control with <2s status feedback (farm/001/status)
 *  - Offline Local Automation (AUTO-OFFLINE after 2 min disconnect) + NVS storage
 *  - WiFi exponential backoff + 5-fail auto-restart + ArduinoOTA + Hardware WDT
 *  - Modem Sleep power saving + low-battery 5-min publish throttle
 */

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <Preferences.h>
#include <ArduinoOTA.h>
#include <esp_task_wdt.h>
#include <time.h>

#include "config.h"

// ============================================================================
// DATA STRUCTURES
// ============================================================================
enum OperatingMode {
  MODE_AUTO = 0,
  MODE_MANUAL = 1,
  MODE_AUTO_OFFLINE = 2
};

struct SensorData {
  float soilMoisture;
  float temperature;
  float humidity;
  int   lightLux;
  int   lightPercent;
  float soilTemp;
  bool  soilTempValid;
  int   batteryPct;
  bool  dhtError;
  bool  soilError;
  bool  hasValidBase;
  unsigned long lastSampleMs;
};

struct ActuatorState {
  bool pump;
  bool fan;
  bool light;
  bool buzzer;
  OperatingMode mode;
};

struct CropThresholds {
  float soilLow;
  float soilHigh;
  float tempHigh;
  float tempLow;
  float lightLow;
  float lightHigh;
};

// ============================================================================
// GLOBAL OBJECTS & STATE
// ============================================================================
#if USE_MQTT_TLS
  WiFiClientSecure netClient;
#else
  WiFiClient netClient;
#endif

PubSubClient mqttClient(netClient);
DHT dht(PIN_DHT22, DHT_TYPE);
OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);
Preferences prefs;

SensorData      g_sensors    = {50.0f, 25.0f, 50.0f, 500, 50, 0.0f, false, 100, false, false, false, 0};
ActuatorState   g_actuators  = {false, false, false, false, MODE_AUTO};
CropThresholds  g_thresh     = {DEFAULT_SOIL_LOW, DEFAULT_SOIL_HIGH, DEFAULT_TEMP_HIGH, DEFAULT_TEMP_LOW, DEFAULT_LIGHT_LOW, DEFAULT_LIGHT_HIGH};

String g_wifiSsid;
String g_wifiPass;
bool   g_ds18b20Present      = false;

// Non-blocking timers
unsigned long g_lastSensorMs         = 0;
unsigned long g_lastPublishMs        = 0;
unsigned long g_lastThingSpeakMs     = 0;
unsigned long g_lastCriticalPubMs    = 0;
unsigned long g_lastWifiAttemptMs    = 0;
unsigned long g_wifiBackoffMs        = 2000UL;
unsigned long g_wifiRestartSchedMs   = 0;
unsigned long g_lastMqttAttemptMs    = 0;
unsigned long g_mqttBackoffMs        = 2000UL;
unsigned long g_disconnectedSinceMs  = 0;
unsigned long g_pendingStatusFbMs    = 0;
uint8_t       g_wifiFailCount        = 0;
bool          g_statusFeedbackDue    = false;

// ============================================================================
// FUNCTION PROTOTYPES
// ============================================================================
void initHardware();
void initWatchdog();
void loadConfigFromNVS();
void saveThresholdsToNVS();
void setupOTA();
void connectWiFi();
void connectMQTT();
void readSensors();
int  readFilteredADC(uint8_t pin);
bool isSpike(float prevVal, float newVal, unsigned long dtMs, float minSpan);
void localAutomation();
void applyRelays();
void publishData(bool isCritical);
void sendToThingSpeak();
void publishStatus(const char* eventReason);
void handleControl(char* topic, byte* payload, unsigned int length);
uint32_t getUnixTimestamp();
const char* modeToString(OperatingMode m);

// ============================================================================
// SETUP
// ============================================================================
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println(F("\n======================================================="));
  Serial.printf(" Smart Agriculture Node | ID: %s | FW: %s\n", DEVICE_ID, FIRMWARE_VERSION);
  Serial.println(F("======================================================="));

  initHardware();
  loadConfigFromNVS();
  initWatchdog();

  // Enable ESP32 Modem Sleep (saves ~50% WiFi RX power while keeping MQTT alive)
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(WIFI_PS_MIN_MODEM);

  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setKeepAlive(MQTT_KEEPALIVE_SEC);
  mqttClient.setBufferSize(MQTT_BUFFER_SIZE);
  mqttClient.setCallback(handleControl);

#if USE_MQTT_TLS
  // For production HiveMQ/AWS, replace with netClient.setCACert(ROOT_CA_PEM);
  netClient.setInsecure();
#endif

  // Initial sensor read & WiFi start
  readSensors();
  localAutomation();
  connectWiFi();
  g_disconnectedSinceMs = millis();
}

// ============================================================================
// MAIN LOOP (100% Non-Blocking)
// ============================================================================
void loop() {
  esp_task_wdt_reset(); // Feed hardware watchdog
  unsigned long now = millis();

  // 1. Handle scheduled ESP32 restart after 5 WiFi failures (30s grace period)
  if (g_wifiRestartSchedMs > 0 && (now - g_wifiRestartSchedMs >= WIFI_RESTART_DELAY)) {
    Serial.println(F("[WIFI] 30s grace period elapsed after 5 failures -> Restarting ESP32..."));
    ESP.restart();
  }

  // 2. Maintain WiFi + OTA + MQTT connectivity
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  } else {
    g_wifiFailCount = 0;
    g_wifiBackoffMs = 2000UL;
    g_wifiRestartSchedMs = 0;
    ArduinoOTA.handle();

    if (!mqttClient.connected()) {
      connectMQTT();
    } else {
      mqttClient.loop();
      g_disconnectedSinceMs = now;
      if (g_actuators.mode == MODE_AUTO_OFFLINE) {
        g_actuators.mode = MODE_AUTO;
        Serial.println(F("[NET] Cloud restored -> Returning from AUTO-OFFLINE to AUTO mode"));
        publishStatus("RECONNECTED");
      }
    }
  }

  // 3. Offline Fail-Safe: Switch to AUTO-OFFLINE if disconnected > 2 minutes
  if (!mqttClient.connected() && (now - g_disconnectedSinceMs >= OFFLINE_TIMEOUT_MS)) {
    if (g_actuators.mode != MODE_AUTO_OFFLINE) {
      g_actuators.mode = MODE_AUTO_OFFLINE;
      Serial.println(F("[OFFLINE] Disconnected > 2 min -> Switched to AUTO-OFFLINE mode"));
    }
  }

  // 4. Read Sensors every 30 seconds & run local automation
  if (now - g_lastSensorMs >= SENSOR_READ_MS) {
    g_lastSensorMs = now;
    readSensors();

    if (g_actuators.mode == MODE_AUTO || g_actuators.mode == MODE_AUTO_OFFLINE) {
      localAutomation();
    }

    // Immediate publish on critical event (Soil < 25% OR Temp > 40C)
    bool critical = (!g_sensors.soilError && g_sensors.soilMoisture < CRITICAL_SOIL_PCT) ||
                    (!g_sensors.dhtError  && g_sensors.temperature  > CRITICAL_TEMP_C);
    if (critical && mqttClient.connected() && (now - g_lastCriticalPubMs >= CRITICAL_DEBOUNCE)) {
      g_lastCriticalPubMs = now;
      Serial.println(F("[ALERT] Critical threshold breached -> Publishing immediately!"));
      publishData(true);
    }
  }

  // 5. Periodic Telemetry Publish (60s normal, 5 min if battery < 20%)
  unsigned long pubInterval = (g_sensors.batteryPct < BAT_LOW_PCT) ? PUBLISH_LOWBAT_MS : PUBLISH_NORMAL_MS;
  if (mqttClient.connected() && (now - g_lastPublishMs >= pubInterval)) {
    g_lastPublishMs = now;
    publishData(false);
  }

  // 5b. Long-Term Analytics Publish to ThingSpeak every 15 minutes (non-blocking)
#if THINGSPEAK_ENABLED
  if (WiFi.status() == WL_CONNECTED && (now - g_lastThingSpeakMs >= THINGSPEAK_INTERVAL_MS)) {
    g_lastThingSpeakMs = now;
    sendToThingSpeak();
  }
#endif

  // 6. Relay Verification Feedback (< 2 sec after MQTT control command)
  if (g_statusFeedbackDue && (now - g_pendingStatusFbMs >= 200UL)) {
    g_statusFeedbackDue = false;
    publishStatus("CONTROL_ACK");
  }
}

// ============================================================================
// HARDWARE INITIALIZATION (Safe Boot State for Active-LOW Relays)
// ============================================================================
void initHardware() {
  // Set relay GPIOs HIGH *before* OUTPUT to prevent boot-time pump glitch
  const uint8_t relayPins[4] = {PIN_RELAY_PUMP, PIN_RELAY_FAN, PIN_RELAY_LIGHT, PIN_RELAY_BUZZER};
  for (uint8_t i = 0; i < 4; i++) {
    digitalWrite(relayPins[i], RELAY_OFF);
    pinMode(relayPins[i], OUTPUT);
  }

  pinMode(PIN_STATUS_LED, OUTPUT);
  digitalWrite(PIN_STATUS_LED, LOW);

  // Configure 12-bit ADC with 11dB attenuation (0 - 3.3V range)
  analogReadResolution(12);
  analogSetAttenuation(ADC_11db);

  dht.begin();
  ds18b20.begin();
  g_ds18b20Present = (ds18b20.getDeviceCount() > 0);
  Serial.printf("[INIT] DS18B20 Soil Temp Probe: %s\n", g_ds18b20Present ? "DETECTED" : "NOT CONNECTED (Optional)");
}

// ============================================================================
// HARDWARE WATCHDOG TIMER (Compatible with ESP32 Core v2.x & v3.x)
// ============================================================================
void initWatchdog() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && (ESP_ARDUINO_VERSION_MAJOR >= 3)
  esp_task_wdt_config_t wdt_config = {
    .timeout_ms = WDT_TIMEOUT_SEC * 1000,
    .idle_core_mask = (1 << portNUM_PROCESSORS) - 1,
    .trigger_panic = true
  };
  esp_task_wdt_init(&wdt_config);
#else
  esp_task_wdt_init(WDT_TIMEOUT_SEC, true);
#endif
  esp_task_wdt_add(NULL);
  Serial.printf("[INIT] Hardware Watchdog enabled (%d sec)\n", WDT_TIMEOUT_SEC);
}

// ============================================================================
// NVS PERSISTENT STORAGE (WiFi Credentials + Crop Thresholds)
// ============================================================================
void loadConfigFromNVS() {
  prefs.begin("agri_cfg", false);

  // WiFi Credentials (seeded from config.h if not yet stored in NVS)
  g_wifiSsid = prefs.getString("wifi_ssid", "");
  g_wifiPass = prefs.getString("wifi_pass", "");
  if (g_wifiSsid.length() == 0) {
    g_wifiSsid = DEFAULT_WIFI_SSID;
    g_wifiPass = DEFAULT_WIFI_PASS;
    prefs.putString("wifi_ssid", g_wifiSsid);
    prefs.putString("wifi_pass", g_wifiPass);
  }

  // Crop-agnostic thresholds
  g_thresh.soilLow   = prefs.getFloat("soil_low",   DEFAULT_SOIL_LOW);
  g_thresh.soilHigh  = prefs.getFloat("soil_high",  DEFAULT_SOIL_HIGH);
  g_thresh.tempHigh  = prefs.getFloat("temp_high",  DEFAULT_TEMP_HIGH);
  g_thresh.tempLow   = prefs.getFloat("temp_low",   DEFAULT_TEMP_LOW);
  g_thresh.lightLow  = prefs.getFloat("light_low",  DEFAULT_LIGHT_LOW);
  g_thresh.lightHigh = prefs.getFloat("light_high", DEFAULT_LIGHT_HIGH);
  prefs.end();

  Serial.printf("[NVS] Thresholds -> Soil: %.0f-%.0f%% | Temp: %.0f-%.0fC | Lux: %.0f-%.0f\n",
                g_thresh.soilLow, g_thresh.soilHigh, g_thresh.tempLow, g_thresh.tempHigh,
                g_thresh.lightLow, g_thresh.lightHigh);
}

void saveThresholdsToNVS() {
  prefs.begin("agri_cfg", false);
  prefs.putFloat("soil_low",   g_thresh.soilLow);
  prefs.putFloat("soil_high",  g_thresh.soilHigh);
  prefs.putFloat("temp_high",  g_thresh.tempHigh);
  prefs.putFloat("temp_low",   g_thresh.tempLow);
  prefs.putFloat("light_low",  g_thresh.lightLow);
  prefs.putFloat("light_high", g_thresh.lightHigh);
  prefs.end();
  Serial.println(F("[NVS] Updated crop thresholds saved to flash."));
}

// ============================================================================
// ARDUINO OTA SETUP
// ============================================================================
void setupOTA() {
  static bool otaInitialized = false;
  if (otaInitialized) return;

  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() {
    // Turn OFF all relays before flashing firmware for field safety
    g_actuators.pump = g_actuators.fan = g_actuators.light = g_actuators.buzzer = false;
    applyRelays();
    Serial.println(F("[OTA] Firmware update starting (Relays forced OFF)..."));
  });
  ArduinoOTA.onEnd([]() { Serial.println(F("\n[OTA] Update complete!")); });
  ArduinoOTA.onError([](ota_error_t err) { Serial.printf("[OTA] Error[%u]\n", err); });
  ArduinoOTA.begin();
  otaInitialized = true;
  Serial.printf("[OTA] Ready -> Hostname: %s.local\n", OTA_HOSTNAME);
}

// ============================================================================
// WIFI AUTO-RECONNECT WITH EXPONENTIAL BACKOFF
// ============================================================================
void connectWiFi() {
  unsigned long now = millis();
  if (now - g_lastWifiAttemptMs < g_wifiBackoffMs) return;
  g_lastWifiAttemptMs = now;

  Serial.printf("[WIFI] Connecting to %s (Attempt %u/%u)...\n",
                g_wifiSsid.c_str(), g_wifiFailCount + 1, WIFI_MAX_FAILS);
  WiFi.disconnect(true);
  WiFi.begin(g_wifiSsid.c_str(), g_wifiPass.c_str());

  // Short non-blocking wait (max 400ms check slice to respect <500ms rule)
  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - t0 < 400UL)) {
    delay(50);
    esp_task_wdt_reset();
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.printf("[WIFI] Connected! IP: %s | RSSI: %d dBm\n",
                  WiFi.localIP().toString().c_str(), WiFi.RSSI());
    digitalWrite(PIN_STATUS_LED, HIGH);
    configTime(GMT_OFFSET_SEC, 0, NTP_SERVER_1, NTP_SERVER_2);
    setupOTA();
    g_wifiFailCount = 0;
    g_wifiBackoffMs = 2000UL;
  } else {
    digitalWrite(PIN_STATUS_LED, LOW);
    g_wifiFailCount++;
    g_wifiBackoffMs = min(g_wifiBackoffMs * 2UL, 32000UL); // Exponential backoff up to 32s

    if (g_wifiFailCount >= WIFI_MAX_FAILS && g_wifiRestartSchedMs == 0) {
      g_wifiRestartSchedMs = now;
      Serial.println(F("[WIFI] 5 consecutive failures -> Restart scheduled in 30 sec (local automation active)"));
    }
  }
}

// ============================================================================
// MQTT RECONNECT + LWT + TOPIC SUBSCRIPTION
// ============================================================================
void connectMQTT() {
  unsigned long now = millis();
  if (now - g_lastMqttAttemptMs < g_mqttBackoffMs) return;
  g_lastMqttAttemptMs = now;

  String clientId = String(DEVICE_ID) + "-" + String((uint32_t)ESP.getEfuseMac(), HEX);
  const char* lwtMsg = "{\"deviceId\":\"" DEVICE_ID "\",\"online\":false,\"reason\":\"LWT\"}";

  Serial.printf("[MQTT] Connecting to %s:%d as %s...\n", MQTT_BROKER, MQTT_PORT, clientId.c_str());

  bool ok;
  if (strlen(MQTT_USER) > 0) {
    ok = mqttClient.connect(clientId.c_str(), MQTT_USER, MQTT_PASS, TOPIC_STATUS, 1, true, lwtMsg);
  } else {
    ok = mqttClient.connect(clientId.c_str(), TOPIC_STATUS, 1, true, lwtMsg);
  }

  if (ok) {
    Serial.println(F("[MQTT] Connected to broker!"));
    g_mqttBackoffMs = 2000UL;
    mqttClient.subscribe(TOPIC_CONTROL, 1); // QoS 1
    mqttClient.subscribe(TOPIC_CONFIG, 1);  // QoS 1
    Serial.printf("[MQTT] Subscribed: %s & %s (QoS 1)\n", TOPIC_CONTROL, TOPIC_CONFIG);
    publishStatus("ONLINE");
  } else {
    Serial.printf("[MQTT] Connect failed, rc=%d. Retry in %lu ms\n", mqttClient.state(), g_mqttBackoffMs);
    g_mqttBackoffMs = min(g_mqttBackoffMs * 2UL, 30000UL);
  }
}

// ============================================================================
// 10-SAMPLE TRIMMED MEAN FILTER (Discard Min & Max, Average Remaining 8)
// ============================================================================
int readFilteredADC(uint8_t pin) {
  int minVal = 4096;
  int maxVal = -1;
  long sum   = 0;

  for (int i = 0; i < ADC_SAMPLES; i++) {
    int val = analogRead(pin);
    if (val < minVal) minVal = val;
    if (val > maxVal) maxVal = val;
    sum += val;
    delay(10); // 10ms x 10 = 100ms total (< 500ms constraint)
  }
  return (int)((sum - minVal - maxVal) / (ADC_SAMPLES - 2));
}

// ============================================================================
// NOISE SPIKE REJECTION (>20% jump within 1 second)
// ============================================================================
bool isSpike(float prevVal, float newVal, unsigned long dtMs, float minSpan) {
  if (dtMs > 1500UL) return false; // Only enforce rapid-jump filter inside ~1s window
  float denom = max(fabsf(prevVal), minSpan);
  float pctChange = (fabsf(newVal - prevVal) / denom) * 100.0f;
  return (pctChange > MAX_SPIKE_PCT);
}

// ============================================================================
// READ ALL SENSORS (Graceful Failure Handling - Never NaN)
// ============================================================================
void readSensors() {
  unsigned long now = millis();
  unsigned long dt  = now - g_sensors.lastSampleMs;

  // --- 1. DHT22 Temperature & Humidity (Retry 3 times on NaN) ---
  float t = NAN, h = NAN;
  for (int attempt = 0; attempt < 3; attempt++) {
    t = dht.readTemperature();
    h = dht.readHumidity();
    if (!isnan(t) && !isnan(h) && t > -10.0f && t < 70.0f && h >= 0.0f && h <= 100.0f) {
      break;
    }
    delay(250); // < 500ms non-blocking-safe retry gap
    esp_task_wdt_reset();
  }

  if (!isnan(t) && !isnan(h)) {
    g_sensors.dhtError = false;
    if (!g_sensors.hasValidBase || !isSpike(g_sensors.temperature, t, dt, 10.0f)) {
      g_sensors.temperature = roundf(t * 10.0f) / 10.0f;
    }
    if (!g_sensors.hasValidBase || !isSpike(g_sensors.humidity, h, dt, 10.0f)) {
      g_sensors.humidity = roundf(h * 10.0f) / 10.0f;
    }
  } else {
    g_sensors.dhtError = true;
    Serial.println(F("[SENSOR] WARNING: DHT22 read failed (3 retries). Retaining last valid value."));
  }

  // --- 2. Capacitive Soil Moisture (GPIO 34, Dry=3200, Wet=1300) ---
  int soilRaw = readFilteredADC(PIN_SOIL_ADC);
  if (soilRaw < 100 || soilRaw > 4050) {
    g_sensors.soilError = true;
    Serial.printf("[SENSOR] WARNING: Soil ADC out of range (%d). Probe disconnected/shorted!\n", soilRaw);
  } else {
    g_sensors.soilError = false;
    float pct = ((float)(SOIL_DRY_RAW - soilRaw) * 100.0f) / (float)(SOIL_DRY_RAW - SOIL_WET_RAW);
    pct = constrain(pct, 0.0f, 100.0f);
    if (!g_sensors.hasValidBase || !isSpike(g_sensors.soilMoisture, pct, dt, 10.0f)) {
      g_sensors.soilMoisture = roundf(pct * 10.0f) / 10.0f;
    }
  }

  // --- 3. LDR Light Sensor (GPIO 35 -> Approx Lux & Light %) ---
  int ldrRaw = readFilteredADC(PIN_LDR_ADC);
  int lightPct = constrain(map(ldrRaw, 4095, 0, 0, 100), 0, 100);
  // Non-linear approximate Lux curve (0 - 2000 Lux indoor/shade, up to 10000 Lux sun)
  int approxLux = (int)(pow((float)lightPct / 100.0f, 2.0f) * 5000.0f);
  if (!g_sensors.hasValidBase || !isSpike((float)g_sensors.lightLux, (float)approxLux, dt, 100.0f)) {
    g_sensors.lightPercent = lightPct;
    g_sensors.lightLux     = approxLux;
  }

  // --- 4. DS18B20 Soil Temperature (Optional - Never Crash) ---
  if (g_ds18b20Present) {
    ds18b20.requestTemperatures();
    float st = ds18b20.getTempCByIndex(0);
    if (st != DEVICE_DISCONNECTED_C && st > -20.0f && st < 85.0f) {
      g_sensors.soilTemp      = roundf(st * 10.0f) / 10.0f;
      g_sensors.soilTempValid = true;
    } else {
      g_sensors.soilTempValid = false;
    }
  } else {
    g_sensors.soilTempValid = false;
  }

  // --- 5. Battery Level (GPIO 32 via 100k/100k divider) ---
  int batRaw = readFilteredADC(PIN_BATTERY_ADC);
  float batVolt = ((float)batRaw / 4095.0f) * 3.3f * BAT_DIVIDER_RATIO;
  if (batVolt < 1.0f) {
    // Powered via USB/12V adapter without battery divider attached
    g_sensors.batteryPct = 100;
  } else {
    int bp = (int)(((batVolt - BAT_VOLT_MIN) / (BAT_VOLT_MAX - BAT_VOLT_MIN)) * 100.0f);
    g_sensors.batteryPct = constrain(bp, 0, 100);
  }

  g_sensors.hasValidBase = true;
  g_sensors.lastSampleMs = now;

  Serial.printf("[SENSORS] Soil: %.1f%% | Temp: %.1fC | Hum: %.1f%% | Lux: %d (%d%%) | SoilTemp: %s | Bat: %d%%\n",
                g_sensors.soilMoisture, g_sensors.temperature, g_sensors.humidity,
                g_sensors.lightLux, g_sensors.lightPercent,
                g_sensors.soilTempValid ? String(g_sensors.soilTemp, 1).c_str() : "null",
                g_sensors.batteryPct);
}

// ============================================================================
// LOCAL AUTOMATION ENGINE (Runs in AUTO and AUTO-OFFLINE Modes)
// ============================================================================
void localAutomation() {
  bool changed = false;

  // 1. Water Pump Hysteresis (Fail-safe: do NOT turn ON if soil sensor is faulty)
  if (g_sensors.soilError) {
    if (g_actuators.pump) { g_actuators.pump = false; changed = true; }
    g_actuators.buzzer = true;
  } else {
    g_actuators.buzzer = false;
    if (g_sensors.soilMoisture < g_thresh.soilLow && !g_actuators.pump) {
      g_actuators.pump = true;
      changed = true;
      Serial.printf("[AUTO] Soil %.1f%% < %.1f%% -> PUMP ON\n", g_sensors.soilMoisture, g_thresh.soilLow);
    } else if (g_sensors.soilMoisture > g_thresh.soilHigh && g_actuators.pump) {
      g_actuators.pump = false;
      changed = true;
      Serial.printf("[AUTO] Soil %.1f%% > %.1f%% -> PUMP OFF\n", g_sensors.soilMoisture, g_thresh.soilHigh);
    }
  }

  // 2. Exhaust Fan Hysteresis
  if (!g_sensors.dhtError) {
    if (g_sensors.temperature > g_thresh.tempHigh && !g_actuators.fan) {
      g_actuators.fan = true;
      changed = true;
      Serial.printf("[AUTO] Temp %.1fC > %.1fC -> FAN ON\n", g_sensors.temperature, g_thresh.tempHigh);
    } else if (g_sensors.temperature < g_thresh.tempLow && g_actuators.fan) {
      g_actuators.fan = false;
      changed = true;
      Serial.printf("[AUTO] Temp %.1fC < %.1fC -> FAN OFF\n", g_sensors.temperature, g_thresh.tempLow);
    }
  }

  // 3. Grow Light Hysteresis
  if (g_sensors.lightLux < g_thresh.lightLow && !g_actuators.light) {
    g_actuators.light = true;
    changed = true;
    Serial.printf("[AUTO] Light %d Lux < %.0f -> LIGHT ON\n", g_sensors.lightLux, g_thresh.lightLow);
  } else if (g_sensors.lightLux > g_thresh.lightHigh && g_actuators.light) {
    g_actuators.light = false;
    changed = true;
    Serial.printf("[AUTO] Light %d Lux > %.0f -> LIGHT OFF\n", g_sensors.lightLux, g_thresh.lightHigh);
  }

  applyRelays();

  if (changed && mqttClient.connected()) {
    publishStatus("LOCAL_AUTO");
  }
}

// ============================================================================
// DRIVE ACTIVE-LOW RELAY OUTPUTS
// ============================================================================
void applyRelays() {
  digitalWrite(PIN_RELAY_PUMP,   g_actuators.pump   ? RELAY_ON : RELAY_OFF);
  digitalWrite(PIN_RELAY_FAN,    g_actuators.fan    ? RELAY_ON : RELAY_OFF);
  digitalWrite(PIN_RELAY_LIGHT,  g_actuators.light  ? RELAY_ON : RELAY_OFF);
  digitalWrite(PIN_RELAY_BUZZER, g_actuators.buzzer ? RELAY_ON : RELAY_OFF);
}

// ============================================================================
// PUBLISH TELEMETRY JSON TO farm/001/sensors (ArduinoJson v6)
// ============================================================================
void publishData(bool isCritical) {
  StaticJsonDocument<384> doc;

  doc["deviceId"]     = DEVICE_ID;
  doc["timestamp"]    = getUnixTimestamp();
  doc["soilMoisture"] = g_sensors.soilMoisture;
  doc["temperature"]  = g_sensors.temperature;
  doc["humidity"]     = g_sensors.humidity;
  doc["lightLux"]     = g_sensors.lightLux;

  if (g_sensors.soilTempValid) {
    doc["soilTemp"] = g_sensors.soilTemp;
  } else {
    doc["soilTemp"] = nullptr; // Clean JSON null when optional probe absent
  }

  doc["pumpStatus"]   = g_actuators.pump ? "ON" : "OFF";
  doc["fanStatus"]    = g_actuators.fan  ? "ON" : "OFF";
  doc["wifiRSSI"]     = WiFi.RSSI();
  doc["battery"]      = g_sensors.batteryPct;

  // Include error flag only if a sensor fault occurred (or always false for clarity)
  if (g_sensors.dhtError || g_sensors.soilError) {
    doc["sensorError"] = true;
  }

  char payload[384];
  serializeJson(doc, payload, sizeof(payload));

  bool ok = mqttClient.publish(TOPIC_SENSORS, payload, false); // Retain = false
  Serial.printf("[MQTT] %s Publish -> %s | %s\n",
                isCritical ? "CRITICAL" : "PERIODIC",
                ok ? "SUCCESS" : "FAILED",
                payload);
}

// ============================================================================
// HTTP POST LONG-TERM TELEMETRY TO THINGSPEAK (Every 15 min, 2 Retries Max)
// ============================================================================
void sendToThingSpeak() {
  if (WiFi.status() != WL_CONNECTED) return;

  String postBody = "api_key=" + String(THINGSPEAK_WRITE_KEY) +
                    "&field1=" + String(g_sensors.soilMoisture, 1) +
                    "&field2=" + String(g_sensors.temperature, 1) +
                    "&field3=" + String(g_sensors.humidity, 1) +
                    "&field4=" + String(g_sensors.lightLux) +
                    "&field6=" + String(g_actuators.pump ? 1 : 0) +
                    "&field7=" + String(g_sensors.batteryPct);

  if (g_sensors.soilTempValid) {
    postBody += "&field5=" + String(g_sensors.soilTemp, 1);
  }

  WiFiClient tsClient;
  HTTPClient http;

  for (int attempt = 1; attempt <= 2; attempt++) {
    esp_task_wdt_reset();
    http.setTimeout(3000); // Short 3s timeout so MQTT stays responsive
    http.begin(tsClient, THINGSPEAK_URL);
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");

    int httpCode = http.POST(postBody);
    String resp  = (httpCode > 0) ? http.getString() : "";
    http.end();

    if (httpCode == 200 && resp.toInt() > 0) {
      Serial.printf("[THINGSPEAK] Upload OK (Entry #%s)\n", resp.c_str());
      return;
    }
    Serial.printf("[THINGSPEAK] Attempt %d failed (HTTP %d). %s\n",
                  attempt, httpCode, (attempt < 2) ? "Retrying..." : "Skipping cycle.");
    delay(300); // <= 500ms non-blocking-safe retry gap
  }
}

// ============================================================================
// PUBLISH ACTUATOR & MODE FEEDBACK TO farm/001/status
// ============================================================================
void publishStatus(const char* eventReason) {
  StaticJsonDocument<320> doc;

  // Read back physical GPIO states to verify relay actuation
  bool pumpVerified  = (digitalRead(PIN_RELAY_PUMP)  == RELAY_ON);
  bool fanVerified   = (digitalRead(PIN_RELAY_FAN)   == RELAY_ON);
  bool lightVerified = (digitalRead(PIN_RELAY_LIGHT) == RELAY_ON);

  doc["deviceId"]    = DEVICE_ID;
  doc["online"]      = true;
  doc["event"]       = eventReason;
  doc["mode"]        = modeToString(g_actuators.mode);
  doc["pump"]        = pumpVerified  ? "ON" : "OFF";
  doc["fan"]         = fanVerified   ? "ON" : "OFF";
  doc["light"]       = lightVerified ? "ON" : "OFF";
  doc["sensorError"] = (g_sensors.dhtError || g_sensors.soilError);
  doc["timestamp"]   = getUnixTimestamp();

  char payload[320];
  serializeJson(doc, payload, sizeof(payload));

  bool ok = mqttClient.publish(TOPIC_STATUS, payload, true); // Retain = true
  Serial.printf("[MQTT] Status Feedback (%s) -> %s | %s\n",
                eventReason, ok ? "SUCCESS" : "FAILED", payload);
}

// ============================================================================
// HANDLE INCOMING MQTT CONTROL & CONFIG MESSAGES
// ============================================================================
void handleControl(char* topic, byte* payload, unsigned int length) {
  StaticJsonDocument<384> doc;
  DeserializationError err = deserializeJson(doc, payload, length);
  if (err) {
    Serial.printf("[MQTT] JSON Parse Error on %s: %s\n", topic, err.c_str());
    return;
  }

  Serial.printf("[MQTT] Received on %s\n", topic);

  // 1. Handle Dynamic Threshold Updates (via farm/001/config OR nested "thresholds")
  JsonObject th = (strcmp(topic, TOPIC_CONFIG) == 0) ? doc.as<JsonObject>() : doc["thresholds"].as<JsonObject>();
  if (!th.isNull()) {
    if (th.containsKey("soilLow"))   g_thresh.soilLow   = th["soilLow"].as<float>();
    if (th.containsKey("soilHigh"))  g_thresh.soilHigh  = th["soilHigh"].as<float>();
    if (th.containsKey("tempHigh"))  g_thresh.tempHigh  = th["tempHigh"].as<float>();
    if (th.containsKey("tempLow"))   g_thresh.tempLow   = th["tempLow"].as<float>();
    if (th.containsKey("lightLow"))  g_thresh.lightLow  = th["lightLow"].as<float>();
    if (th.containsKey("lightHigh")) g_thresh.lightHigh = th["lightHigh"].as<float>();
    saveThresholdsToNVS();
    publishStatus("CONFIG_UPDATED");
    if (strcmp(topic, TOPIC_CONFIG) == 0) return;
  }

  // 2. Handle Mode Switch ("AUTO" / "MANUAL")
  if (doc.containsKey("mode")) {
    const char* m = doc["mode"];
    if (strcasecmp(m, "MANUAL") == 0) {
      g_actuators.mode = MODE_MANUAL;
    } else if (strcasecmp(m, "AUTO") == 0) {
      g_actuators.mode = MODE_AUTO;
      localAutomation();
    }
  }

  // 3. Apply Manual Relay Commands only when in MANUAL mode
  if (g_actuators.mode == MODE_MANUAL) {
    if (doc.containsKey("pump"))   g_actuators.pump   = (strcasecmp(doc["pump"],   "ON") == 0);
    if (doc.containsKey("fan"))    g_actuators.fan    = (strcasecmp(doc["fan"],    "ON") == 0);
    if (doc.containsKey("light"))  g_actuators.light  = (strcasecmp(doc["light"],  "ON") == 0);
    if (doc.containsKey("buzzer")) g_actuators.buzzer = (strcasecmp(doc["buzzer"], "ON") == 0);
    applyRelays();
    Serial.printf("[CTRL] MANUAL Applied -> Pump:%s Fan:%s Light:%s\n",
                  g_actuators.pump ? "ON" : "OFF",
                  g_actuators.fan ? "ON" : "OFF",
                  g_actuators.light ? "ON" : "OFF");
  }

  // Trigger physical GPIO verification & status publish within 200ms (< 2 sec requirement)
  g_pendingStatusFbMs = millis();
  g_statusFeedbackDue = true;
}

// ============================================================================
// UTILITY HELPERS
// ============================================================================
uint32_t getUnixTimestamp() {
  time_t now;
  time(&now);
  if (now > 1700000000) return (uint32_t)now;
  return (uint32_t)(millis() / 1000UL); // Fallback uptime seconds when offline
}

const char* modeToString(OperatingMode m) {
  switch (m) {
    case MODE_MANUAL:       return "MANUAL";
    case MODE_AUTO_OFFLINE: return "AUTO-OFFLINE";
    default:                return "AUTO";
  }
}
