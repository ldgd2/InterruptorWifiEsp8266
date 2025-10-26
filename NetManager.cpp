#include "NetManager.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

NetManager::NetManager(LogManager& logs)
: logs_(logs) {}

void NetManager::begin() {
  attachWifiEvents();
}

String NetManager::maskPass(const String& p) const {
  if (p.length() <= 2) return String("*");
  if (p.length() <= 4) return String("**");
  return p.substring(0,2) + F("***") + p.substring(p.length()-2);
}

String NetManager::chipSuffix() const {
  uint32_t id = ESP.getChipId();
  char buf[9];
  snprintf(buf, sizeof(buf), "%06X", id & 0xFFFFFF);
  return String(buf);
}

String NetManager::sanitizeMdns(const String& s) const {
  String out;
  for (char c : s) {
    if (isalnum(c) || c=='-' || c=='_') out += (char)tolower(c);
  }
  if (out.length() == 0) out = "esp-" + chipSuffix();
  return out;
}

String NetManager::reasonToStr(uint8 r) const {
  if (r == 201) return F("201 (NO_AP_FOUND / handshake timeout)");
  if (r == 2)   return F("2 (AUTH_EXPIRE)");
  return String(r);
}

bool NetManager::connectSta(const String& ssid, const String& pass) {
  WiFi.mode(inApMode_ ? WIFI_AP_STA : WIFI_STA);
  WiFi.begin(ssid.c_str(), pass.c_str());
  logs_.add(String(F("[STA] Conectando a '")) + ssid + F("' (pass:") + maskPass(pass) + F(")..."));

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_CONNECT_TIMEOUT_MS) {
    delay(300);
  }
  if (WiFi.status() == WL_CONNECTED) {
    logs_.add(String(F("[STA] OK. IP: ")) + WiFi.localIP().toString());
    return true;
  }
  logs_.add(F("[STA] Falló conexión."));
  return false;
}

bool NetManager::connectStaLockingBssid(const String& ssidRaw, const String& passRaw) {
  String wantRaw = ssidRaw;                    // lo que vino de la app/config (sin tocar)
  String wantNrm = normalizeSsid(wantRaw);     // normalizado (NBSP->espacio, trim)
  String pass    = passRaw;                    // NO trim a la pass (puede tener espacios válidos)

  WiFi.mode(inApMode_ ? WIFI_AP_STA : WIFI_STA);
  logs_.add(String(F("[STA] Escaneando para fijar BSSID de '")) + wantRaw + F("'..."));

  int n = WiFi.scanNetworks();                 // <--- FALTABA
  int best = -1, bestRssi = -1000, bestChannel = 0;
  uint8_t bestBssid[6] = {0};
  String  bestSsid;                            // guardamos el SSID EXACTO del scan

  for (int i = 0; i < n; i++) {
    String s    = WiFi.SSID(i);                // SSID tal cual lo ve el ESP
    String sNrm = normalizeSsid(s);            // versión normalizada solo para comparar

    int ch = WiFi.channel(i);
    int rssi = WiFi.RSSI(i);
    uint8_t* b = WiFi.BSSID(i);
    char bbuf[18]; snprintf(bbuf, sizeof(bbuf), "%02X:%02X:%02X:%02X:%02X:%02X",
      b[0],b[1],b[2],b[3],b[4],b[5]);

    logs_.add(String(F("  - '")) + s + F("'(len=") + s.length() +
              F(") norm='") + sNrm + F("' ch=") + ch +
              F(" rssi=") + rssi + F(" bssid=") + bbuf);

    // match por nombre normalizado (tolera espacios/NBSP al final/inicio)
    if (sNrm == wantNrm && rssi > bestRssi) {
      best = i; bestRssi = rssi; bestChannel = ch;
      memcpy(bestBssid, b, 6);
      bestSsid = s;                             // <--- GUARDA el SSID EXACTO AQUÍ
    }
  }
  WiFi.scanDelete();

  if (best >= 0 && bestSsid.length() > 0) {
    char bbuf[18]; snprintf(bbuf, sizeof(bbuf), "%02X:%02X:%02X:%02X:%02X:%02X",
      bestBssid[0],bestBssid[1],bestBssid[2],bestBssid[3],bestBssid[4],bestBssid[5]);

    logs_.add(String(F("[STA] Intentando con SSID exacto '")) + bestSsid +
              F("' BSSID=") + bbuf + F(" ch=") + bestChannel);

    WiFi.begin(bestSsid.c_str(), pass.c_str(), bestChannel, bestBssid, true);
  } else {
    logs_.add(F("[STA] SSID no encontrado; intento genérico con el nombre recibido."));
    WiFi.begin(wantRaw.c_str(), pass.c_str()); // usa lo que guardaste, SIN trim
  }

  unsigned long t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < WIFI_CONNECT_TIMEOUT_MS) {
    delay(300);
  }

  if (WiFi.status() == WL_CONNECTED) {
    logs_.add(String(F("[STA] OK. IP: ")) + WiFi.localIP().toString());
    return true;
  }
  logs_.add(F("[STA] Falló conexión."));
  return false;
}



void NetManager::startAp(const String& customSsid) {
  String ssid = customSsid.length() ? customSsid : (String(F("ESP-Setup-")) + chipSuffix());

  WiFi.mode(WIFI_AP_STA); // AP + STA permite conmutar luego
  WiFi.softAPConfig(apIP_, apIP_, IPAddress(255,255,255,0));
  bool ok = WiFi.softAP(ssid.c_str(), AP_PASSWORD, AP_CHANNEL, false, 4);
  delay(100);

  // DNS cautivo a 192.168.4.1
  dns_.start(DNS_PORT, "*", apIP_);

  inApMode_ = true;
  logs_.add(String(F("[AP] ")) + (ok ? F("OK ") : F("FAIL ")) + ssid +
            F(" pass:") + AP_PASSWORD + F(" IP:") + WiFi.softAPIP().toString());
}

void NetManager::stopAp() {
  if (!inApMode_) return;
  WiFi.softAPdisconnect(true);
  dns_.stop();
  inApMode_ = false;
  logs_.add(F("[AP] detenido"));
}

bool NetManager::startMdns(const String& mdnsName) {
  String name = sanitizeMdns(mdnsName);
  mdnsStarted_ = MDNS.begin(name.c_str());
  if (mdnsStarted_) {
    MDNS.addService("http", "tcp", 80);
    logs_.add(String(F("[mDNS] ")) + name + F(".local publicado"));
  } else {
    logs_.add(F("[mDNS] No pudo iniciar."));
  }
  return mdnsStarted_;
}

void NetManager::stopMdns() {
  if (mdnsStarted_) {
    // La lib ESP8266mDNS no expone 'end()', así que solo dejamos de actualizar.
    mdnsStarted_ = false;
    logs_.add(F("[mDNS] detenido"));
  }
}

void NetManager::loop() {
  if (inApMode_) {
    dns_.processNextRequest();
  }
  if (mdnsStarted_) {
    MDNS.update();
  }
}

void NetManager::attachWifiEvents() {
  evStaConn_ = WiFi.onStationModeConnected([this](const WiFiEventStationModeConnected& ev) {
    logs_.add(String(F("[EV] STA connected to: ")) + ev.ssid);
  });
  evStaIP_ = WiFi.onStationModeGotIP([this](const WiFiEventStationModeGotIP& ev) {
    logs_.add(String(F("[EV] STA got IP: ")) + ev.ip.toString());
  });
  evStaDisc_ = WiFi.onStationModeDisconnected([this](const WiFiEventStationModeDisconnected& ev) {
    logs_.add(String(F("[EV] STA disconnected, reason=")) + reasonToStr(ev.reason));
  });
  evApStaConn_ = WiFi.onSoftAPModeStationConnected([this](const WiFiEventSoftAPModeStationConnected& ev) {
    char mac[18]; snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
      ev.mac[0],ev.mac[1],ev.mac[2],ev.mac[3],ev.mac[4],ev.mac[5]);
    logs_.add(String(F("[EV] AP station connected: ")) + mac);
  });
  evApStaDisc_ = WiFi.onSoftAPModeStationDisconnected([this](const WiFiEventSoftAPModeStationDisconnected& ev) {
    char mac[18]; snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
      ev.mac[0],ev.mac[1],ev.mac[2],ev.mac[3],ev.mac[4],ev.mac[5]);
    logs_.add(String(F("[EV] AP station disconnected: ")) + mac);
  });
}

String NetManager::normalizeSsid(const String& in) const {
  String out; out.reserve(in.length());
  for (size_t i = 0; i < in.length(); ++i) {
    uint8_t c = (uint8_t)in[i];
    if (c == 0xC2 && i + 1 < in.length() && (uint8_t)in[i + 1] == 0xA0) {
      out += ' ';           // reemplaza 0xC2 0xA0 por espacio
      ++i;                  // salta el 0xA0
    } else if (c == 0xA0) {
      out += ' ';           // por si llega 0xA0 suelto
    } else {
      out += (char)c;
    }
  }
  // trim de espacios/control al inicio/fin SOLO para comparar
  int start = 0;
  while (start < (int)out.length() && (uint8_t)out[start] <= ' ') start++;
  int end = (int)out.length() - 1;
  while (end >= start && (uint8_t)out[end] <= ' ') end--;
  if (end < start) return String();
  return out.substring(start, end + 1);
}


