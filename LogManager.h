#pragma once
#include <Arduino.h>

/**
 * LogManager
 * - Buffer circular de Strings con timestamp "XXXms ".
 * - Eco opcional a un Print (ej: Serial) con begin(&Serial).
 * - API mínima usada por el proyecto:
 *     void   begin(Print* out);
 *     void   add(const __FlashStringHelper* fmsg);
 *     void   add(const String& msg);
 *     String dumpText() const;
 */
class LogManager {
public:
  explicit LogManager(size_t capacity = 120);
  ~LogManager();

  // Establece a dónde se hace eco (por ej. &Serial). Puede ser null.
  void begin(Print* out);

  // Inserta una línea desde PROGMEM (F("..."))
  void add(const __FlashStringHelper* fmsg);

  // Inserta una línea normal
  void add(const String& msg);

  // (Opcional) C-strings
  void add(const char* cstr) { add(String(cstr ? cstr : "")); }

  // Devuelve todos los logs en orden cronológico (líneas separadas por '\n')
  String dumpText() const;

  // Utilidades
  void   clear();
  size_t size() const { return count_; }
  size_t capacity() const { return cap_; }

private:
  // Inserta línea ya construida en el ring buffer (sin timestamp extra)
  void pushLine(const String& line);

private:
  Print*  out_   = nullptr; // destino de eco (Serial, etc.)
  String* buf_   = nullptr; // ring buffer
  size_t  cap_   = 0;       // capacidad
  size_t  head_  = 0;       // próximo índice de escritura
  size_t  count_ = 0;       // elementos válidos (<= cap_)
  String normalizeSsid(const String& in) const;

};
