#include "LogManager.h"

LogManager::LogManager(size_t capacity)
: cap_(capacity) {
  if (cap_ == 0) cap_ = 1;
  buf_ = new String[cap_];
}

LogManager::~LogManager() {
  delete[] buf_;
  buf_ = nullptr;
}

void LogManager::begin(Print* out) {
  out_ = out;
}

void LogManager::pushLine(const String& line) {
  // Guarda en el ring buffer
  buf_[head_] = line;
  head_ = (head_ + 1) % cap_;
  if (count_ < cap_) count_++;

  // Eco inmediato si hay destino configurado
  if (out_) {
    out_->println(line);
  }
}

void LogManager::add(const __FlashStringHelper* fmsg) {
  // Convierte desde PROGMEM a String
  String msg(fmsg);
  // Construye "xxxxms <msg>"
  String line;
  line.reserve(msg.length() + 16);
  line += String(millis());
  line += F("ms ");
  line += msg;
  pushLine(line);
}

void LogManager::add(const String& msg) {
  String line;
  line.reserve(msg.length() + 16);
  line += String(millis());
  line += F("ms ");
  line += msg;
  pushLine(line);
}

String LogManager::dumpText() const {
  if (count_ == 0) return String();

  // Recorre en orden cronológico (del más viejo al más nuevo)
  String out;
  // Estima tamaño para evitar muchas realocaciones
  out.reserve(count_ * 32);

  size_t start = (head_ + cap_ - count_) % cap_;
  for (size_t i = 0; i < count_; ++i) {
    size_t idx = (start + i) % cap_;
    if (buf_[idx].length()) {
      out += buf_[idx];
      out += '\n';
    }
  }
  return out;
}

void LogManager::clear() {
  for (size_t i = 0; i < cap_; ++i) buf_[i] = String();
  head_ = 0;
  count_ = 0;
}
