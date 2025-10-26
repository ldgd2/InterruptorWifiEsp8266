#pragma once
#include <Arduino.h>
#include "Config.h"   // DeviceConfig, CFG::sanitizeMdns, CFG::trimCopy

class ConfigStore {
public:
  explicit ConfigStore(const char* path = "/config.json");

  // Lee desde LittleFS a 'out'. Devuelve true si hay datos válidos.
  bool load(DeviceConfig& out);

  // Escribe 'in' en LittleFS. Devuelve true si guardó bien.
  bool save(const DeviceConfig& in);

  // Borra el archivo de config. Devuelve true si quedó borrado (o no existía).
  bool erase();

  // ¿Existe el archivo?
  bool exists() const;

  // Último error (si algo falló)
  const String& lastError() const { return _lastError; }

private:
  bool ensureFS() const;

  String _path;
  mutable bool _fsOk;
  mutable String _lastError;
};
