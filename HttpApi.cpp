#include "HttpApi.h"
#include <ESP8266WiFi.h>
#include <ESP8266mDNS.h>

// ======================= Helpers estáticos =======================
String HttpApi::trimCopy(String s) { s.trim(); return s; }

String HttpApi::maskPass(const String& p) {
  if (p.length() <= 2) return String("*");
  if (p.length() <= 4) return String("**");
  return p.substring(0,2) + String("***") + p.substring(p.length()-2);
}

String HttpApi::sanitizeMdns(const String& in) {
  String s = in;
  s.toLowerCase();
  String out;
  for (size_t i=0;i<s.length();++i) {
    char c = s[i];
    if (isalnum(c) || c=='-' || c=='_') out += c;
  }
  if (out.length() == 0) out = String("esp-") + String(ESP.getChipId(), HEX);
  return out;
}

// ======================= HttpApi =======================
HttpApi::HttpApi(LogManager& logs, ConfigStore& store, NetManager& net)
: logs_(logs), store_(store), net_(net), server_(80) {}

void HttpApi::setRelayHooks(SetRelayFn setter, GetRelayFn getter, RelayCountFn count) {
  setRelayFn_   = setter;
  getRelayFn_   = getter;
  relayCountFn_ = count;
}

void HttpApi::begin(DeviceConfig* cfg) {
  cfg_ = cfg;

  // Rutas
  server_.on("/", HTTP_GET, std::bind(&HttpApi::handleRoot, this));
  server_.on("/ping", HTTP_GET, std::bind(&HttpApi::handlePing, this));
  server_.on("/status", HTTP_GET, std::bind(&HttpApi::handleStatus, this));

  server_.on("/relay", HTTP_POST, std::bind(&HttpApi::handleRelay, this));

  // /provision soporta GET (params) y POST (JSON o form)
  server_.on("/provision", HTTP_OPTIONS, std::bind(&HttpApi::handleOptions, this));
  server_.on("/provision", HTTP_ANY,     std::bind(&HttpApi::handleProvision, this));

  server_.on("/scan", HTTP_GET, std::bind(&HttpApi::handleScan, this));

  server_.on("/connection", HTTP_ANY, std::bind(&HttpApi::handleConnection, this));
  server_.on("/conection",  HTTP_ANY, std::bind(&HttpApi::handleConnection, this)); // compat

  server_.on("/logs",  HTTP_GET, std::bind(&HttpApi::handleLogs, this));
  server_.on("/debug", HTTP_GET, std::bind(&HttpApi::handleDebug, this));

  server_.onNotFound(std::bind(&HttpApi::handleNotFound, this));

  server_.begin();
  logs_.add(F("[HTTP] Iniciado"));
}

void HttpApi::handle() {
  server_.handleClient();
}

// ======================= Utils HTTP =======================
void HttpApi::sendCORS() {
  server_.sendHeader("Access-Control-Allow-Origin", "*");
  server_.sendHeader("Access-Control-Allow-Methods", "GET,POST,OPTIONS");
  server_.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void HttpApi::dumpArgsToLog() {
  String msg = F("ARGS[");
  msg += server_.args();
  msg += F("]: ");
  for (int i=0; i<server_.args(); ++i) {
    msg += server_.argName(i);
    msg += '=';
    msg += server_.arg(i);
    if (i < server_.args()-1) msg += F(", ");
  }
  logs_.add(msg);
}

void HttpApi::logHttp(const __FlashStringHelper* tag) {
  WiFiClient client = server_.client();
  IPAddress rip = client.remoteIP();
  String method = (server_.method() == HTTP_GET)     ? F("GET") :
                  (server_.method() == HTTP_POST)    ? F("POST") :
                  (server_.method() == HTTP_OPTIONS) ? F("OPTIONS") :
                  (server_.method() == HTTP_PUT)     ? F("PUT") :
                  (server_.method() == HTTP_DELETE)  ? F("DELETE") : F("OTHER");
  String line;
  line.reserve(96);
  line += F("[HTTP] ");
  line += String(tag);
  line += ' ';
  line += method;
  line += ' ';
  line += server_.uri();
  line += F(" from ");
  line += rip.toString();
  logs_.add(line);
  dumpArgsToLog();
}

// ======================= Handlers =======================
void HttpApi::handleOptions() {
  logHttp(F("OPTIONS"));
  sendCORS();
  server_.send(204);
}

void HttpApi::handleRoot() {
  logHttp(F("/"));
  if (net_.inApMode()) {
    static const char* HTML =
      "<!doctype html><html><head><meta charset='utf-8'><title>ESP Setup</title>"
      "<meta name='viewport' content='width=device-width, initial-scale=1'></head>"
      "<body style='font-family:sans-serif;padding:16px'>"
      "<h2>ESP Setup</h2>"
      "<p>Usa la app o haz POST a <code>/provision</code> con JSON {ssid,pass,mdns}.</p>"
      "<p><code>/status</code> | <code>/ping</code> | <code>/scan</code> | <code>/logs</code> | <code>/debug</code></p>"
      "</body></html>";
    sendCORS();
    server_.send(200, "text/html", HTML);
  } else {
    handleStatus();
  }
}

void HttpApi::handlePing() {
  logHttp(F("/ping"));
  sendCORS();
  server_.send(200, "text/plain", "ok");
}

void HttpApi::handleStatus() {
  logHttp(F("/status"));

  const int n = relayCountFn_ ? relayCountFn_() : 0;

  StaticJsonDocument<384> doc;
  doc["ip"]     = (WiFi.status() == WL_CONNECTED) ? WiFi.localIP().toString() : WiFi.softAPIP().toString();
  doc["online"] = (WiFi.status() == WL_CONNECTED);
  doc["mdns"]   = cfg_ ? cfg_->mdns : "";

  JsonArray arr = doc.createNestedArray("relays");
  for (int i=0; i<n; ++i) {
    bool on = getRelayFn_ ? getRelayFn_(i) : false;
    arr.add(on);
  }

  String out; serializeJson(doc, out);
  sendCORS();
  server_.send(200, "application/json", out);
}

void HttpApi::handleRelay() {
  logHttp(F("/relay"));
  if (!setRelayFn_) { sendCORS(); server_.send(500, "text/plain", "relay hook missing"); return; }
  if (!server_.hasArg("ch") || !server_.hasArg("on")) {
    sendCORS(); server_.send(400, "text/plain", "missing ch/on"); return;
  }
  const int ch1 = server_.arg("ch").toInt(); // 1..N
  const int on  = server_.arg("on").toInt(); // 0/1
  const int n   = relayCountFn_ ? relayCountFn_() : 0;

  if (ch1 < 1 || ch1 > n) { sendCORS(); server_.send(400, "text/plain", "invalid ch"); return; }
  setRelayFn_(ch1 - 1, on == 1);
  logs_.add(String("[RELAY] ch=") + ch1 + " on=" + (on==1 ? "1" : "0"));

  StaticJsonDocument<128> doc;
  doc["ok"] = true; doc["ch"] = ch1; doc["on"] = (on==1);
  String out; serializeJson(doc, out);
  sendCORS(); server_.send(200, "application/json", out);
}

void HttpApi::handleProvision() {
  logHttp(F("/provision"));
  String inSsid, inPass, inMdns;

  if (server_.method() == HTTP_GET) {
    inSsid = server_.hasArg("ssid") ? server_.arg("ssid") : "";
    inPass = server_.hasArg("pass") ? server_.arg("pass") : "";
    inMdns = server_.hasArg("mdns") ? server_.arg("mdns") : "";

  } else if (server_.method() == HTTP_POST) {
    if (server_.hasArg("plain") && server_.arg("plain").length() > 0) {
      stats_.lastProvisionBody = server_.arg("plain");
      StaticJsonDocument<256> doc;
      auto err = deserializeJson(doc, stats_.lastProvisionBody);
      if (!err) {
        inSsid = String(doc["ssid"] | "");
        inPass = String(doc["pass"] | "");
        inMdns = String(doc["mdns"] | "");
      } else {
        inSsid = server_.hasArg("ssid") ? server_.arg("ssid") : "";
        inPass = server_.hasArg("pass") ? server_.arg("pass") : "";
        inMdns = server_.hasArg("mdns") ? server_.arg("mdns") : "";
      }
    } else {
      inSsid = server_.hasArg("ssid") ? server_.arg("ssid") : "";
      inPass = server_.hasArg("pass") ? server_.arg("pass") : "";
      inMdns = server_.hasArg("mdns") ? server_.arg("mdns") : "";
    }
  } else {
    sendCORS(); server_.send(405, "text/plain", "GET or POST only"); return;
  }

  // SOLO mdns se normaliza; SSID/PASS van EXACTOS (sin trim).
  inMdns = trimCopy(inMdns);

  if (!cfg_) { sendCORS(); server_.send(500, "text/plain", "cfg not set"); return; }

  cfg_->ssid = inSsid;                 // <- EXACTO (puede terminar en espacio)
  cfg_->pass = inPass;                 // <- EXACTO
  cfg_->mdns = sanitizeMdns(inMdns);

  logs_.add(String("[PROVISION] ssid='") + cfg_->ssid + "', pass=" + maskPass(cfg_->pass) + ", mdns=" + cfg_->mdns);

  if (cfg_->ssid.length() == 0 || cfg_->pass.length() == 0) {
    stats_.lastProvisionOK = false;
    sendCORS(); server_.send(400, "text/plain", "missing ssid/pass"); return;
  }

  store_.save(*cfg_);
  stats_.lastProvisionAt = millis();

  // 1) Intentar conectar ANTES de responder (manteniendo AP vivo; ver cambio #2)
  bool joined = net_.connectStaLockingBssid(cfg_->ssid, cfg_->pass);
  stats_.lastProvisionOK = joined;

  if (joined) {
    net_.startMdns(cfg_->mdns);

    // 2) Responder YA en este punto con IP y mdns (el teléfono aún está en el AP)
    StaticJsonDocument<192> ok;
    ok["ok"]     = true;
    ok["mdns"]   = cfg_->mdns;
    ok["sta_ip"] = net_.staIP().toString();
    String out; serializeJson(ok, out);
    sendCORS(); server_.send(200, "application/json", out);

    // 3) Tras responder, cerrar AP para que el teléfono vuelva a su Wi-Fi
    delay(100);
    if (net_.inApMode()) {
      logs_.add(F("[PROVISION] Conectado. Cerrando AP+DNS."));
      net_.stopAp();
    }
  } else {
    // Conexión falló: mantener AP para reintentar
    StaticJsonDocument<160> ko;
    ko["ok"]     = false;
    ko["reason"] = "join_failed";
    ko["mdns"]   = cfg_->mdns;
    String out; serializeJson(ko, out);
    sendCORS(); server_.send(200, "application/json", out);

    if (!net_.inApMode()) net_.startAp();
  }
}


void HttpApi::handleScan() {
  logHttp(F("/scan"));
  int n = WiFi.scanNetworks();
  stats_.lastScanCount = n;
  logs_.add(String("[SCAN] redes: ") + n);

  StaticJsonDocument<1024> doc;
  JsonArray arr = doc.createNestedArray("nets");
  for (int i = 0; i < n; i++) {
    JsonObject o = arr.createNestedObject();
    o["ssid"] = WiFi.SSID(i);
    o["rssi"] = WiFi.RSSI(i);
  }
  String out; serializeJson(doc, out);
  sendCORS();
  server_.send(200, "application/json", out);
  WiFi.scanDelete();
}

void HttpApi::handleConnection() {
  logHttp(F("/connection"));
  const String ready = server_.hasArg("ready") ? server_.arg("ready") : "";
  StaticJsonDocument<96> doc;
  if (ready == "1") {
    doc["ok"]   = true;
    doc["mode"] = net_.inApMode() ? "ap" : "sta";
  } else {
    doc["ok"] = false;
  }
  String out; serializeJson(doc, out);
  sendCORS(); server_.send(200, "application/json", out);
}

void HttpApi::handleLogs() {
  logHttp(F("/logs"));
  String out = logs_.dumpText();
  if (out.length() == 0) out = F("no logs yet\n");
  sendCORS();
  server_.send(200, "text/plain", out);
}

void HttpApi::handleDebug() {
  logHttp(F("/debug"));
  StaticJsonDocument<768> doc;
  doc["ap"]       = net_.inApMode();
  doc["ap_ip"]    = WiFi.softAPIP().toString();
  doc["sta_ip"]   = WiFi.localIP().toString();
  doc["wifi_st"]  = (int)WiFi.status();
  doc["mdns"]     = cfg_ ? cfg_->mdns : "";
  doc["last_scan_count"]   = stats_.lastScanCount;
  doc["last_provision_ms"] = stats_.lastProvisionAt;
  doc["last_provision_ok"] = stats_.lastProvisionOK;
  doc["last_error"]        = stats_.lastError;

  JsonObject lp = doc.createNestedObject("last_provision");
  lp["raw_body"]  = stats_.lastProvisionBody;
  lp["ssid"]      = cfg_ ? cfg_->ssid : "";
  lp["pass_mask"] = cfg_ ? maskPass(cfg_->pass) : "";

  String out; serializeJson(doc, out);
  sendCORS();
  server_.send(200, "application/json", out);
}

void HttpApi::handleNotFound() {
  logHttp(F("404"));
  if (net_.inApMode()) {
    sendCORS();
    server_.sendHeader("Location", String("http://") + WiFi.softAPIP().toString() + "/");
    server_.send(302, "text/plain", "");
  } else {
    sendCORS();
    server_.send(404, "text/plain", "not found");
  }
}
