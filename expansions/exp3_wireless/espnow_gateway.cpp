/**
 * Expansion 3A - ESP-NOW Farmhouse Gateway (Receives ESP-NOW -> Publishes MQTT)
 */
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>

const char* WIFI_SSID   = "FarmHouse_WiFi";
const char* WIFI_PASS   = "AgriSmart@2026";
const char* MQTT_BROKER = "broker.hivemq.com";

WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

typedef struct __attribute__((packed)) {
  uint16_t farmId;
  float    soilMoisture;
  float    temperature;
  float    humidity;
  uint16_t lightLux;
  uint8_t  batteryPct;
  uint8_t  pumpOn;
} AgriEspNowPacket;

volatile bool g_hasPacket = false;
AgriEspNowPacket g_rxPkt;

void onDataRecv(const uint8_t* mac, const uint8_t* data, int len) {
  if (len == sizeof(AgriEspNowPacket)) {
    memcpy((void*)&g_rxPkt, data, sizeof(AgriEspNowPacket));
    g_hasPacket = true;
  }
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_AP_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) delay(300);
  Serial.printf("[GW] MAC: %s | IP: %s\n", WiFi.macAddress().c_str(), WiFi.localIP().toString().c_str());

  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW init failed"); ESP.restart(); }
  esp_now_register_recv_cb(onDataRecv);
  mqtt.setServer(MQTT_BROKER, 1883);
}

void loop() {
  if (!mqtt.connected()) mqtt.connect("AGRI-ESPNOW-GW");
  mqtt.loop();

  if (g_hasPacket) {
    g_hasPacket = false;
    StaticJsonDocument<256> doc;
    doc["deviceId"]     = String("FARM-00") + String(g_rxPkt.farmId);
    doc["soilMoisture"] = g_rxPkt.soilMoisture;
    doc["temperature"]  = g_rxPkt.temperature;
    doc["humidity"]     = g_rxPkt.humidity;
    doc["lightLux"]     = g_rxPkt.lightLux;
    doc["battery"]      = g_rxPkt.batteryPct;
    doc["pumpStatus"]   = g_rxPkt.pumpOn ? "ON" : "OFF";

    char buf[256];
    serializeJson(doc, buf);
    mqtt.publish("farm/001/sensors", buf);
    Serial.printf("[GW] Forwarded to MQTT: %s\n", buf);
  }
}
