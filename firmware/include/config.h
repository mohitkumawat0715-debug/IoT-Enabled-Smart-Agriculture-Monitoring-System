#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// ============================================================================
// 1. DEVICE & FARM IDENTITY
// ============================================================================
#define DEVICE_ID           "FARM-001"
#define FARM_ID             "001"
#define FIRMWARE_VERSION    "1.0.0"

// ============================================================================
// 2. WIFI CREDENTIALS (Seeded to NVS on first boot; update before flashing)
// ============================================================================
#define DEFAULT_WIFI_SSID   "FarmWiFi_2.4G"
#define DEFAULT_WIFI_PASS   "AgriSmart@2026"
#define WIFI_MAX_FAILS      5
#define WIFI_RESTART_DELAY  30000UL   // 30s non-blocking delay before reboot

// ============================================================================
// 3. MQTT BROKER CONFIGURATION
// ============================================================================
// Set USE_MQTT_TLS to 1 for HiveMQ Cloud / EMQX Cloud / AWS IoT (Port 8883)
// Set USE_MQTT_TLS to 0 for local Mosquitto or test.mosquitto.org (Port 1883)
#define USE_MQTT_TLS        0

#if USE_MQTT_TLS
  #define MQTT_BROKER       "your-cluster.s1.eu.hivemq.cloud"
  #define MQTT_PORT         8883
  #define MQTT_USER         "farm_001_user"
  #define MQTT_PASS         "StrongMqttPass!2026"
#else
  #define MQTT_BROKER       "test.mosquitto.org"
  #define MQTT_PORT         1883
  #define MQTT_USER         ""
  #define MQTT_PASS         ""
#endif

#define MQTT_KEEPALIVE_SEC  60
#define MQTT_BUFFER_SIZE    512

// MQTT Topics (Matches Step 1 Architecture)
#define TOPIC_SENSORS       "farm/" FARM_ID "/sensors"
#define TOPIC_CONTROL       "farm/" FARM_ID "/control"
#define TOPIC_STATUS        "farm/" FARM_ID "/status"
#define TOPIC_CONFIG        "farm/" FARM_ID "/config"

// ============================================================================
// 4. OTA & WATCHDOG SETTINGS
// ============================================================================
#define OTA_HOSTNAME        "FARM-001"
#define OTA_PASSWORD        "AgriOTA2026!"
#define WDT_TIMEOUT_SEC     30

// ============================================================================
// 5. CONFLICT-FREE ESP32 PIN MAP (Matches Step 2 Final Pin Map)
// ============================================================================
#define PIN_DHT22           4         // Digital 1-Wire (10k pull-up to 3.3V)
#define PIN_DS18B20         5         // Dallas 1-Wire  (4.7k pull-up to 3.3V)
#define PIN_SOIL_ADC        34        // ADC1_CH6 (Input-only, WiFi-safe)
#define PIN_LDR_ADC         35        // ADC1_CH7 (Input-only, WiFi-safe)
#define PIN_BATTERY_ADC     32        // ADC1_CH4 (100k/100k voltage divider)

// 4-Channel Opto-Isolated Relay Module (Active-LOW, Step 2 conflict-free map)
#define PIN_RELAY_PUMP      23        // IN1 - Water Pump (via Contactor)
#define PIN_RELAY_FAN       25        // IN2 - Exhaust Fan
#define PIN_RELAY_LIGHT     26        // IN3 - Grow Light
#define PIN_RELAY_BUZZER    27        // IN4 - Field Alarm Buzzer

#define PIN_STATUS_LED      2         // Built-in status LED

#define DHT_TYPE            DHT22
#define RELAY_ON            LOW       // Active-LOW opto-isolated relay
#define RELAY_OFF           HIGH

// ============================================================================
// 6. SENSOR CALIBRATION & FILTERING
// ============================================================================
#define SOIL_DRY_RAW        3200      // ADC reading in dry air (0%)
#define SOIL_WET_RAW        1300      // ADC reading in water (100%)
#define ADC_SAMPLES         10        // 10 samples -> drop min/max -> avg 8
#define MAX_SPIKE_PCT       20.0f     // Ignore >20% jump within 1 second

// Battery 18650 voltage range (via 100k/100k divider -> factor 2.0)
#define BAT_DIVIDER_RATIO   2.0f
#define BAT_VOLT_MIN        3.30f     // 0%
#define BAT_VOLT_MAX        4.20f     // 100%
#define BAT_LOW_PCT         20        // Reduce publish interval to 5 min

// ============================================================================
// 7. TIMING INTERVALS (Non-blocking millis)
// ============================================================================
#define SENSOR_READ_MS      30000UL   // Read sensors every 30 sec
#define PUBLISH_NORMAL_MS   60000UL   // Publish every 60 sec
#define PUBLISH_LOWBAT_MS   300000UL  // Publish every 5 min when battery < 20%
#define CRITICAL_DEBOUNCE   10000UL   // Min gap between critical alerts (10s)
#define OFFLINE_TIMEOUT_MS  120000UL  // Switch to AUTO-OFFLINE after 2 min

// ============================================================================
// 8. DEFAULT CROP-AGNOSTIC THRESHOLDS (Persisted in NVS, Overridable via MQTT)
// ============================================================================
#define DEFAULT_SOIL_LOW    30.0f     // Pump ON  if Soil < 30%
#define DEFAULT_SOIL_HIGH   60.0f     // Pump OFF if Soil > 60%
#define DEFAULT_TEMP_HIGH   35.0f     // Fan ON   if Temp > 35C
#define DEFAULT_TEMP_LOW    30.0f     // Fan OFF  if Temp < 30C
#define DEFAULT_LIGHT_LOW   200.0f    // Light ON  if Lux < 200
#define DEFAULT_LIGHT_HIGH  500.0f    // Light OFF if Lux > 500

// Critical immediate-publish triggers
#define CRITICAL_SOIL_PCT   25.0f
#define CRITICAL_TEMP_C     40.0f

// NTP Server for Unix Epoch Timestamp (IST = UTC+5:30 = 19800s)
#define NTP_SERVER_1        "pool.ntp.org"
#define NTP_SERVER_2        "time.nist.gov"
#define GMT_OFFSET_SEC      0         // Keep Unix timestamp in UTC epoch

// ============================================================================
// 9. THINGSPEAK CLOUD ANALYTICS (HTTP POST every 15 min, parallel to MQTT)
// ============================================================================
#define THINGSPEAK_ENABLED     1
#define THINGSPEAK_URL         "http://api.thingspeak.com/update"
#define THINGSPEAK_CHANNEL_ID  "YOUR_CHANNEL_ID"
#define THINGSPEAK_WRITE_KEY   "YOUR_THINGSPEAK_WRITE_API_KEY"
#define THINGSPEAK_INTERVAL_MS 900000UL  // 15 minutes (respects 15s free-tier limit)

#endif // CONFIG_H
