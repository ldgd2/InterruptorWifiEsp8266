/*
  IOT.ino — Bootstrap del firmware modular
*/
#include <Arduino.h>
#include "config.h"       // <- usa el namespace CFG
#include "LogManager.h"
#include "configStore.h"
#include "NetManager.h"
#include "HttpApi.h"

// ================= Relés =================
#define RELAY_COUNT 4
const uint8_t RELAY_PINS[RELAY_COUNT] = { D1, D2, D5, D6 };
#define RELAY_ACTIVE_LOW true

// ================= Estado =================
LogManager   LOGS;
ConfigStore  STORE;
NetManager   NET(LOGS);
HttpApi      API(LOGS, STORE, NET);

DeviceConfig gCfg;
bool gRelays[RELAY_COUNT] = {false,false,false,false};

unsigned long gResetPressStart = 0;
bool gResetWasLow = false;

// ================= Relés helpers =================
static inline void setRelayIdx0(int idx0, bool on) {
  if (idx0 < 0 || idx0 >= RELAY_COUNT) return;
  gRelays[idx0] = on;
  const bool level = RELAY_ACTIVE_LOW ? !on : on;
  digitalWrite(RELAY_PINS[idx0], level ? HIGH : LOW);
}
static inline bool getRelayIdx0(int idx0) {
  if (idx0 < 0 || idx0 >= RELAY_COUNT) return false;
  return gRelays[idx0];
}
static inline int relayCount() { return RELAY_COUNT; }

static void applyRelaysInitial() {
  for (int i = 0; i < RELAY_COUNT; ++i) {
    pinMode(RELAY_PINS[i], OUTPUT);
    setRelayIdx0(i, false);
  }
}

// ================= Botón reset =================
static void checkResetButton() {
  const int state = digitalRead(CFG::RESET_BTN_PIN); // LOW = presionado
  if (state == LOW) {
    if (!gResetWasLow) {
      gResetWasLow = true;
      gResetPressStart = millis();
    } else if (millis() - gResetPressStart >= CFG::RESET_HOLD_MS) {
      LOGS.add(F("[RESET] Mantención detectada. Borrando credenciales..."));
      STORE.erase();
      delay(250);
      ESP.restart();
    }
  } else {
    gResetWasLow = false;
  }
}

// ================= setup/loop =================
void setup() {
  Serial.begin(115200);
  delay(80);

  LOGS.begin(&Serial);
  LOGS.add(F("[BOOT]"));
  LOGS.add(String(F("SDK: ")) + ESP.getSdkVersion());

  pinMode(CFG::RESET_BTN_PIN, INPUT_PULLUP);
  applyRelaysInitial();

  NET.begin();

  const bool have = STORE.load(gCfg);
  LOGS.add(String(F("[CFG] have=")) + (have ? F("true") : F("false")));

  if (have) {
    if (NET.connectSta(gCfg.ssid, gCfg.pass)) {
      NET.startMdns(gCfg.mdns);
    } else {
      NET.startAp();
    }
  } else {
    NET.startAp();
  }

  API.setRelayHooks(
    [](int i, bool on){ setRelayIdx0(i, on); },
    [](int i){ return getRelayIdx0(i); },
    [](){ return relayCount(); }
  );
  API.begin(&gCfg);
  //STORE.erase(); LOGS.add(F("[WIPE] Credenciales borradas. Reiniciando...")); delay(200); ESP.restart();
}

void loop() {
  API.handle();   // HTTP
  NET.loop();     // DNS cautivo + mDNS
  checkResetButton();
}
