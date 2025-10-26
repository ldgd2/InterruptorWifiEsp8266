#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>
#include <DNSServer.h>
#include "Config.h"
#include "LogManager.h"

/*
 * NetManager — Wi-Fi + AP + DNS cautivo + mDNS
 *
 * API principal:
 *   NetManager(LogManager& logs);
 *   void  begin();                               // engancha eventos
 *   bool  connectStaLockingBssid(const String& ssid, const String& pass);
 *   bool  connectSta(const String& ssid, const String& pass);
 *   void  startAp(const String& customSsid = String());
 *   void  stopAp();
 *   bool  startMdns(const String& mdnsName);
 *   void  stopMdns();
 *   void  loop();                                 // DNS + mDNS (alias poll())
 *   void  poll() { loop(); }
 *
 *   bool        inApMode() const;
 *   IPAddress   apIP() const;
 *   IPAddress   staIP() const;
 */

#ifndef AP_CHANNEL
#define AP_CHANNEL 1
#endif

#ifndef DNS_PORT
#define DNS_PORT 53
#endif

#ifndef AP_PASSWORD
#define AP_PASSWORD "config123"
#endif

#ifndef WIFI_CONNECT_TIMEOUT_MS
#define WIFI_CONNECT_TIMEOUT_MS 25000
#endif

class NetManager {
public:
  explicit NetManager(LogManager& logs);

  void begin();

  bool connectStaLockingBssid(const String& ssid, const String& pass);
  bool connectSta(const String& ssid, const String& pass);

  void startAp(const String& customSsid = String());
  void stopAp();

  bool startMdns(const String& mdnsName);
  void stopMdns();

  void loop();              // procesa DNS cautivo + MDNS.update()

  // helpers/estado
  bool       inApMode() const { return inApMode_; }
  IPAddress  apIP() const     { return apIP_; }
  IPAddress  staIP() const    { return WiFi.localIP(); }

private:
  void attachWifiEvents();
  String maskPass(const String& p) const;
  String chipSuffix() const;
  String sanitizeMdns(const String& s) const;
  String reasonToStr(uint8 r) const;

private:
  LogManager&  logs_;
  DNSServer    dns_;
  bool         inApMode_     = false;
  bool         mdnsStarted_  = false;
  IPAddress    apIP_         = IPAddress(192,168,4,1);

  // Handlers de eventos
  WiFiEventHandler evStaConn_, evStaDisc_, evStaIP_, evApStaConn_, evApStaDisc_;
    String normalizeSsid(const String& s) const;
};
