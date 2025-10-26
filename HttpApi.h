#pragma once
#include <functional>
#include <ESP8266WebServer.h>
#include <ArduinoJson.h>
#include "LogManager.h"
#include "ConfigStore.h"
#include "NetManager.h"

// Pequeña estructura de métricas internas de la API (opcional para debug)
struct ApiStats {
  unsigned long lastProvisionAt = 0;
  bool          lastProvisionOK = false;
  int           lastScanCount   = 0;
  String        lastProvisionBody;
  String        lastError;
};

class HttpApi {
public:
  using SetRelayFn    = std::function<void(int /*idx0*/, bool /*on*/)>; // 0..N-1
  using GetRelayFn    = std::function<bool(int /*idx0*/)>;              // 0..N-1
  using RelayCountFn  = std::function<int(void)>;

  HttpApi(LogManager& logs, ConfigStore& store, NetManager& net);

  // Define cómo la API toca los relés (las implementas en el .ino)
  void setRelayHooks(SetRelayFn setter, GetRelayFn getter, RelayCountFn count);

  // Pasa la configuración viva (se leerá/actualizará aquí)
  void begin(DeviceConfig* cfg);

  // Llamar en loop()
  void handle();

  // Exponer server (por si quieres añadir rutas propias fuera)
  ESP8266WebServer& server() { return server_; }

  // Acceso a métricas de debug
  const ApiStats& stats() const { return stats_; }

private:
  // Handlers HTTP
  void handleRoot();
  void handlePing();
  void handleStatus();
  void handleRelay();
  void handleProvision();
  void handleScan();
  void handleConnection();
  void handleLogs();
  void handleDebug();
  void handleOptions();
  void handleNotFound();

  // Utilidades
  void sendCORS();
  void dumpArgsToLog();
  void logHttp(const __FlashStringHelper* tag);
  static String maskPass(const String& p);
  static String sanitizeMdns(const String& in);
  static String trimCopy(String s);

private:
  LogManager&    logs_;
  ConfigStore&   store_;
  NetManager&    net_;
  DeviceConfig*  cfg_ = nullptr;

  // Web server propio de la API
  ESP8266WebServer server_;

  // Hooks de relés
  SetRelayFn   setRelayFn_;
  GetRelayFn   getRelayFn_;
  RelayCountFn relayCountFn_;

  // Estado / métricas
  ApiStats stats_;
};
