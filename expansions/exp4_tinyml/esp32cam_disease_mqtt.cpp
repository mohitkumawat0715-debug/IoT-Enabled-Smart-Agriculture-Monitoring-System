/**
 * Expansion 4 - TinyML Crop Disease Detection on ESP32-CAM (OV2640)
 * Model: Edge Impulse MobileNetV2 0.1 (96x96 RGB, INT8 Quantized -> ~145 KB Peak RAM < 200 KB)
 * Classes: Healthy | Early Blight | Late Blight
 * Captures leaf photo every 6h -> Runs on-device inference -> Publishes to farm/001/disease
 */
#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "esp_camera.h"
// Exported from Edge Impulse Studio -> Deployment -> Arduino Library:
#include <smart_agri_leaf_disease_inferencing.h>

#define WIFI_SSID       "FarmWiFi_2.4G"
#define WIFI_PASS       "AgriSmart@2026"
#define MQTT_BROKER     "broker.hivemq.com"
#define TOPIC_DISEASE   "farm/001/disease"
#define CONFIDENCE_MIN  0.80f
#define CAPTURE_MS      21600000UL // Every 6 hours

// AI-Thinker ESP32-CAM OV2640 Pin Definitions
#define PWDN_GPIO_NUM  32
#define RESET_GPIO_NUM -1
#define XCLK_GPIO_NUM   0
#define SIOD_GPIO_NUM  26
#define SIOC_GPIO_NUM  27
#define Y9_GPIO_NUM    35
#define Y8_GPIO_NUM    34
#define Y7_GPIO_NUM    39
#define Y6_GPIO_NUM    36
#define Y5_GPIO_NUM    21
#define Y4_GPIO_NUM    19
#define Y3_GPIO_NUM    18
#define Y2_GPIO_NUM     5
#define VSYNC_GPIO_NUM 25
#define HREF_GPIO_NUM  23
#define PCLK_GPIO_NUM  22

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);
unsigned long lastCaptureMs = 0;

bool initCamera() {
  camera_config_t cfg = {};
  cfg.ledc_channel = LEDC_CHANNEL_0; cfg.ledc_timer = LEDC_TIMER_0;
  cfg.pin_d0 = Y2_GPIO_NUM; cfg.pin_d1 = Y3_GPIO_NUM; cfg.pin_d2 = Y4_GPIO_NUM; cfg.pin_d3 = Y5_GPIO_NUM;
  cfg.pin_d4 = Y6_GPIO_NUM; cfg.pin_d5 = Y7_GPIO_NUM; cfg.pin_d6 = Y8_GPIO_NUM; cfg.pin_d7 = Y9_GPIO_NUM;
  cfg.pin_xclk = XCLK_GPIO_NUM; cfg.pin_pclk = PCLK_GPIO_NUM; cfg.pin_vsync = VSYNC_GPIO_NUM;
  cfg.pin_href = HREF_GPIO_NUM; cfg.pin_sccb_sda = SIOD_GPIO_NUM; cfg.pin_sccb_scl = SIOC_GPIO_NUM;
  cfg.pin_pwdn = PWDN_GPIO_NUM; cfg.pin_reset = RESET_GPIO_NUM;
  cfg.xclk_freq_hz = 20000000;
  cfg.pixel_format = PIXFORMAT_RGB565;
  cfg.frame_size   = FRAMESIZE_96X96; // Direct 96x96 input for MobileNetV2 (< 200KB RAM)
  cfg.fb_count     = 1;
  return (esp_camera_init(&cfg) == ESP_OK);
}

static camera_fb_t* g_activeFb = nullptr;

static int getCameraPixelData(size_t offset, size_t length, float* out_ptr) {
  for (size_t i = 0; i < length; i++) {
    uint16_t px = ((uint16_t*)g_activeFb->buf)[offset + i];
    uint32_t r = ((px >> 11) & 0x1F) << 3;
    uint32_t g = ((px >> 5)  & 0x3F) << 2;
    uint32_t b = (px & 0x1F) << 3;
    out_ptr[i] = (float)((r << 16) | (g << 8) | b);
  }
  return 0;
}

void runLeafInspection() {
  g_activeFb = esp_camera_fb_get();
  if (!g_activeFb) { Serial.println("[CAM] Capture failed"); return; }

  ei_impulse_result_t result = {0};
  signal_t signal;
  signal.total_length = EI_CLASSIFIER_INPUT_WIDTH * EI_CLASSIFIER_INPUT_HEIGHT;
  signal.get_data = &getCameraPixelData;

  if (run_classifier(&signal, &result, false) == EI_IMPULSE_OK) {
    float bestScore = 0.0f;
    const char* bestLabel = "Healthy";
    for (size_t ix = 0; ix < EI_CLASSIFIER_LABEL_COUNT; ix++) {
      if (result.classification[ix].value > bestScore) {
        bestScore = result.classification[ix].value;
        bestLabel = result.classification[ix].label;
      }
    }

    Serial.printf("[TINYML] Prediction: %s (%.2f)\n", bestLabel, bestScore);
    if (strcmp(bestLabel, "Healthy") != 0 && bestScore >= CONFIDENCE_MIN) {
      StaticJsonDocument<192> doc;
      doc["deviceId"]   = "FARM-001";
      doc["disease"]    = bestLabel;
      doc["confidence"] = roundf(bestScore * 100.0f) / 100.0f;
      char buf[192];
      serializeJson(doc, buf);
      mqtt.publish(TOPIC_DISEASE, buf);
      Serial.printf("[MQTT] Disease Alert Published -> %s\n", buf);
    }
  }
  esp_camera_fb_return(g_activeFb);
  g_activeFb = nullptr;
}

void setup() {
  Serial.begin(115200);
  if (!initCamera()) { Serial.println("Camera init failed!"); return; }
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(300);
  mqtt.setServer(MQTT_BROKER, 1883);
}

void loop() {
  if (!mqtt.connected()) mqtt.connect("FARM-001-CAM");
  mqtt.loop();
  if (millis() - lastCaptureMs >= CAPTURE_MS || lastCaptureMs == 0) {
    lastCaptureMs = millis();
    runLeafInspection();
  }
}
