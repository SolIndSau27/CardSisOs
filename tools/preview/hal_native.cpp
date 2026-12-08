/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * tools/preview/hal_native.cpp — HAL falsa para renderizar la UI en una PC.
 * Demuestra que la UI depende sólo de la HAL, no del hardware.
 */
#include "core/hal/Hal.h"
#include "core/Clock.h"
#include <Arduino.h>
#include <stdio.h>

static uint32_t g_now = 0;
uint32_t millis() { return g_now; }
void delay(uint32_t ms) { g_now += ms; }
void preview_setTime(uint32_t t) { g_now = t; }

namespace hal {
static BoardConfig b{Model::CardputerADV, "Cardputer ADV (PC)", 0,0,0,0, 0,0, 0, true, true};
void begin() {}
void update() {}
Model model() { return b.model; }
const BoardConfig& board() { return b; }
int batteryLevel() { return 87; }
bool isCharging() { return false; }
float batteryVoltage() { return 4.0f; }
bool pollKey(KeyEvent&) { return false; }
bool anyKeyHeld() { return false; }
void beep(uint16_t, uint16_t) {}
void clickSound() {}
void toneWave(int, float, const uint8_t*, size_t, uint8_t) {}
void toneStop(int) {}
void toneStopAll() {}
}

namespace sysclock {
bool isValid() { return true; }
void formatHHMM(char* o, size_t n) { snprintf(o, n, "14:05"); }
void formatDate(char* o, size_t n) { snprintf(o, n, "08/12/2026"); }
}

// --- Partes nuevas (Fase 3) con valores de prueba ---------------------------------
#include "core/Settings.h"
#include "core/net/Net.h"
#include "core/net/Updater.h"
namespace hal {
uint32_t freeHeap() { return 142 * 1024; }
uint32_t totalHeap() { return 280 * 1024; }
uint32_t minFreeHeap() { return 120 * 1024; }
void setBrightness(uint8_t) {}
void setVolume(uint8_t) {}
void reboot() {}
}
namespace settings {
static Values v;
void load() {}
void save() {}
Values& get() { return v; }
}
namespace net {
State state() { return State::Connected; }
bool connected() { return true; }
int rssi() { return -55; }
const char* ssid() { return "INFINITUM"; }
void startScan() {}
bool scanning() { return false; }
int scanCount() { return 0; }
const char* scanSsid(int) { return ""; }
int scanRssi(int) { return 0; }
bool scanOpen(int) { return false; }
int scanError() { return 0; }
const char* scanDiag() { return ""; }
const char* failReason() { return ""; }
int logCount() { return 0; }
void logGet(int, char* o, int) { o[0] = 0; }
void connect(const char*, const char*) {}
void disconnect() {}
}
namespace updater {
State state() { return State::Idle; }
int progress() { return 0; }
const char* latestVersion() { return ""; }
const char* notes() { return ""; }
const char* error() { return ""; }
void checkAsync() {}
void installAsync() {}
}

// Apps que dependen de la microSD: no se dibujan en el renderizador de PC.
class App;
App* createFilesApp() { return nullptr; }
App* createNotepadApp() { return nullptr; }
App* createTerminalApp() { return nullptr; }
App* createTaskManagerApp() { return nullptr; }
