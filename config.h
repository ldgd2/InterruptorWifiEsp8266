#pragma once
#include <Arduino.h>      // String, pin defs, IPAddress
#include <ESP8266WiFi.h>  // IPAddress en ESP8266

// Estructura de configuración que persistes en LittleFS
struct DeviceConfig {
  String ssid;
  String pass;
  String mdns;
};

namespace CFG {

// ------------- Wi-Fi / Red -------------
extern const char*   AP_PASSWORD;                // "config123"
extern const uint8_t AP_CHANNEL;                 // 1
extern const uint16_t DNS_PORT;                  // 53
extern const uint16_t SERVER_PORT;               // 80

extern const IPAddress AP_IP;                    // 192.168.4.1
extern const IPAddress AP_MASK;                  // 255.255.255.0
extern const IPAddress AP_GW;                    // igual que AP_IP

extern const uint32_t WIFI_CONNECT_TIMEOUT_MS;   // 25000 ms

// ------------- Botón reset -------------
extern const uint8_t  RESET_BTN_PIN;             // D7
extern const uint32_t RESET_HOLD_MS;             // 5000 ms

// ------------- Relés -------------------
extern const bool     RELAY_ACTIVE_LOW;          // true si activo-bajo
extern const int      RELAY_COUNT;               // 4
extern const uint8_t  RELAY_PINS[];              // { D1, D2, D5, D6 }

// ------------- Helpers -----------------
String chipSuffix();                // "ABC123" con el chip ID
String sanitizeMdns(const String&); // deja alfanum/ - _ en minúscula; fallback "esp-<chip>"
String maskPass(const String&);     // enmascara pass para logs

// Útil para normalizar strings de entrada
inline String trimCopy(String s) { s.trim(); return s; }

} // namespace CFG
