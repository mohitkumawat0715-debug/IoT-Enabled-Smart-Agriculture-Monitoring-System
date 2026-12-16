#ifndef LORA_INDIA_865_BINARY_H
#define LORA_INDIA_865_BINARY_H

#include <Arduino.h>

// India WPC Legal License-Free ISM Band: 865 - 867 MHz (Use SX1276 / RFM95W 868MHz hardware)
#define LORA_FREQ_INDIA_HZ  865200000L
#define LORA_TX_INTERVAL_MS 600000UL   // Send every 10 min (respects LoRa airtime)

/**
 * 12-Byte Compressed Binary Payload (vs ~260 bytes JSON = 95% airtime reduction!)
 * Byte 0-1: farmId (uint16)
 * Byte 2-3: soilMoisture * 10 (uint16)
 * Byte 4-5: temperature  * 10 (int16)
 * Byte 6-7: humidity     * 10 (uint16)
 * Byte 8-9: lightLux          (uint16)
 * Byte 10 : batteryPct        (uint8)
 * Byte 11 : flags (bit0=pump, bit1=fan, bit2=tankLow)
 */
inline void encodeLoRaPacket(uint8_t out[12], uint16_t farmId, float soil, float temp,
                             float hum, uint16_t lux, uint8_t bat, uint8_t flags) {
  uint16_t s10 = (uint16_t)(soil * 10.0f);
  int16_t  t10 = (int16_t)(temp * 10.0f);
  uint16_t h10 = (uint16_t)(hum  * 10.0f);

  out[0]  = farmId >> 8;  out[1]  = farmId & 0xFF;
  out[2]  = s10 >> 8;     out[3]  = s10 & 0xFF;
  out[4]  = t10 >> 8;     out[5]  = t10 & 0xFF;
  out[6]  = h10 >> 8;     out[7]  = h10 & 0xFF;
  out[8]  = lux >> 8;     out[9]  = lux & 0xFF;
  out[10] = bat;
  out[11] = flags;
}

inline void decodeLoRaPacket(const uint8_t in[12], uint16_t& farmId, float& soil, float& temp,
                             float& hum, uint16_t& lux, uint8_t& bat, uint8_t& flags) {
  farmId = ((uint16_t)in[0] << 8) | in[1];
  soil   = (((uint16_t)in[2] << 8) | in[3]) / 10.0f;
  temp   = ((int16_t)(((uint16_t)in[4] << 8) | in[5])) / 10.0f;
  hum    = (((uint16_t)in[6] << 8) | in[7]) / 10.0f;
  lux    = ((uint16_t)in[8] << 8) | in[9];
  bat    = in[10];
  flags  = in[11];
}

#endif // LORA_INDIA_865_BINARY_H
