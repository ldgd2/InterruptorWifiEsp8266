#include "CaptiveDns.h"

CaptiveDns::CaptiveDns()
: running_(false), port_(53), redirectIP_(IPAddress(192,168,4,1)) {}

bool CaptiveDns::start(uint16_t port, const IPAddress& redirectIP) {
  // Si ya está corriendo con la misma IP/puerto, no reiniciar
  if (running_ && port_ == port && redirectIP_ == redirectIP) {
    return true;
  }

  // Si estaba corriendo con otros parámetros, detener primero
  if (running_) {
    dns_.stop();
    running_ = false;
  }

  port_ = port;
  redirectIP_ = redirectIP;

  // Opcional: ajustar código de error (no es obligatorio)
  dns_.setErrorReplyCode(DNSReplyCode::NoError);

  // Redirige todo ("*") hacia redirectIP_
  bool ok = dns_.start(port_, "*", redirectIP_);
  running_ = ok;
  return ok;
}

void CaptiveDns::stop() {
  if (!running_) return;
  dns_.stop();
  running_ = false;
}

void CaptiveDns::process() {
  if (!running_) return;
  dns_.processNextRequest();
}
