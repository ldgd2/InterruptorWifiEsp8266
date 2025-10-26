#include "ConfigStore.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

ConfigStore::ConfigStore(const char* path)
: _path(path), _fsOk(false), _lastError() {}

bool ConfigStore::ensureFS() const {
  if (_fsOk) return true;
  if (LittleFS.begin()) {
    _fsOk = true;
    return true;
  }
  _lastError = F("LittleFS.begin() failed");
  return false;
}

bool ConfigStore::exists() const {
  if (!ensureFS()) return false;
  return LittleFS.exists(_path);
}

bool ConfigStore::load(DeviceConfig& out) {
  if (!ensureFS()) return false;
  if (!LittleFS.exists(_path)) {
    _lastError = F("config file not found");
    return false;
  }

  File f = LittleFS.open(_path, "r");
  if (!f) {
    _lastError = F("open(r) failed");
    return false;
  }

  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, f);
  f.close();
  if (err) {
    _lastError = String(F("deserializeJson: ")) + err.c_str();
    return false;
  }

  // Normaliza/limpia

    out.ssid = String(doc["ssid"] | "");
    out.pass = String(doc["pass"] | "");
    out.mdns = CFG::sanitizeMdns(String(doc["mdns"] | ""));



  if (out.ssid.length() == 0) {
    _lastError = F("ssid empty");
    return false;
  }
  return true;
}

bool ConfigStore::save(const DeviceConfig& in) {
  if (!ensureFS()) return false;

  StaticJsonDocument<256> doc;
  doc["ssid"] = in.ssid;
  doc["pass"] = in.pass;
  doc["mdns"] = in.mdns;

  File f = LittleFS.open(_path, "w");
  if (!f) {
    _lastError = F("open(w) failed");
    return false;
  }
  if (serializeJson(doc, f) == 0) {
    _lastError = F("serializeJson wrote 0 bytes");
    f.close();
    return false;
  }
  f.flush();
  f.close();
  return true;
}

bool ConfigStore::erase() {
  if (!ensureFS()) return false;
  if (!LittleFS.exists(_path)) return true;
  if (!LittleFS.remove(_path)) {
    _lastError = F("remove failed");
    return false;
  }
  return true;
}
