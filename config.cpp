#include "Config.h"

namespace CFG {

// --------- Wi-Fi / Red ----------
const char*   AP_PASSWORD = "config123";
const uint8_t AP_CHANNEL  = 1;
const uint16_t DNS_PORT   = 53;
const uint16_t SERVER_PORT = 80;

const IPAddress AP_IP   (192,168,4,1);
const IPAddress AP_MASK (255,255,255,0);
const IPAddress AP_GW   (AP_IP);  // gateway = AP_IP

const uint32_t WIFI_CONNECT_TIMEOUT_MS = 25000;

// --------- Botón reset ----------
const uint8_t  RESET_BTN_PIN = D7;
const uint32_t RESET_HOLD_MS = 5000;

// --------- Relés ----------------
const bool     RELAY_ACTIVE_LOW = true;
const int      RELAY_COUNT      = 4;
const uint8_t  RELAY_PINS[RELAY_COUNT] = { D1, D2, D5, D6 };

// --------- Helpers --------------
String chipSuffix() {
  uint32_t id = ESP.getChipId();
  char buf[9];
  snprintf(buf, sizeof(buf), "%06X", id & 0xFFFFFF);
  return String(buf);
}

String sanitizeMdns(const String& in) {
  String out;
  out.reserve(in.length());
  for (size_t i = 0; i < in.length(); ++i) {
    char c = in.charAt(i);
    if (isalnum(c) || c == '-' || c == '_') {
      out += (char)tolower(c);
    }
  }
  if (out.length() == 0) {
    out = "esp-" + chipSuffix();
  }
  return out;
}

String maskPass(const String& p) {
  if (p.length() <= 2) return String("*");
  if (p.length() <= 4) return String("**");
  return p.substring(0,2) + String("***") + p.substring(p.length() - 2);
}

} // namespace CFG
