#pragma once
#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <DNSServer.h>

/**
 * Wrapper minimal para el portal cautivo basado en DNSServer.
 * - Evita llamadas dobles a start/stop.
 * - Redirige cualquier dominio ("*") a la IP del AP.
 *
 * Uso:
 *   CaptiveDns cdns;
 *   cdns.start(53, WiFi.softAPIP());   // al entrar en modo AP
 *   ...
 *   cdns.process();                    // en loop mientras estés en AP
 *   ...
 *   cdns.stop();                       // al salir del AP
 */
class CaptiveDns {
public:
  CaptiveDns();

  // Inicia el DNS cautivo (redirige todo a 'redirectIP').
  // Devuelve true si se inició correctamente o ya estaba corriendo con esos parámetros.
  bool start(uint16_t port, const IPAddress& redirectIP);

  // Detiene el DNS si estaba corriendo.
  void stop();

  // Procesa una petición DNS si existe. Llamar frecuentemente en loop cuando el AP está activo.
  void process();

  // Estado
  bool isRunning() const { return running_; }
  uint16_t port()  const { return port_; }
  IPAddress redirectIP() const { return redirectIP_; }

private:
  DNSServer dns_;
  bool running_;
  uint16_t port_;
  IPAddress redirectIP_;
};
