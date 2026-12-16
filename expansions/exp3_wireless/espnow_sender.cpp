/**
 * Expansion 3A - ESP-NOW Field Sensor Sender (No WiFi Router Needed, 200-500m)
 * Sends compact 24-byte struct to Farmhouse ESP32 Gateway every 60s.
 */
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>

// Replace with Farmhouse Gateway ESP32 MAC Address (print WiFi.macAddress() on Gateway)
uint8_t GATEWAY_MAC[] = {0x24, 0x6F, 0x28, 0xAA, 0xBB, 0xCC};

typedef struct __attribute__((packed)) {
  uint16_t farmId;
  float    soilMoisture;
  float    temperature;
  float    humidity;
  uint16_t lightLux;
  uint8_t  batteryPct;
  uint8_t  pumpOn;
} AgriEspNowPacket;

void onDataSent(const uint8_t* mac, esp_now_send_status_t status) {
  Serial.printf("[ESP-NOW] Delivery -> %s\n", status == ESP_NOW_SEND_SUCCESS ? "OK" : "FAIL");
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW init failed"); ESP.restart(); }

  esp_now_register_send_cb(onDataSent);
  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, GATEWAY_MAC, 6);
  peer.channel = 0;
  peer.encrypt = false;
  esp_now_add_peer(&peer);
}

void loop() {
  AgriEspNowPacket pkt = { 1, 41.5f, 29.2f, 62.0f, 820, 86, 0 };
  esp_now_send(GATEWAY_MAC, (uint8_t*)&pkt, sizeof(pkt));
  delay(60000);
}
