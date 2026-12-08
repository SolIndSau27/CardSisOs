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
bool wasEmpty() { return false; }
bool restoreFromSd() { return false; }
void backupToSd() {}
}
namespace net {
State state() { return State::Connected; }
bool connected() { return true; }
int rssi() { return -55; }
const char* ssid() { return "INFINITUM"; }
void startScan() {}
bool scanning() { return false; }
static const char* kS[] = {"INFINITUM", "Totalplay-5F2A", "IZZI-88C1", "Oficina", "HP-Print-3B", "(oculta)"};
static const int kR[] = {-48, -63, -71, -77, -84, -90};
static const int kC[] = {6, 1, 11, 6, 3, 9};
int scanCount() { return 6; }
const char* scanSsid(int i) { return kS[i]; }
int scanRssi(int i) { return kR[i]; }
int scanChannel(int i) { return kC[i]; }
const char* scanAuth(int i) { return i == 4 ? "Abierta" : "WPA2"; }
void scanBssid(int, char* o, int n) { snprintf(o, n, "A4:2B:B0:11:22:33"); }
void gatewayString(char* o, int n) { snprintf(o, n, "192.168.1.254"); }
void ipString(char* o, int n) { snprintf(o, n, "192.168.1.77"); }
uint32_t localIp() { return 0x4D01A8C0; }
uint32_t subnetMask() { return 0x00FFFFFF; }
int channel() { return 6; }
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
App* createSerialMonitorApp() { return nullptr; }
App* createModbusApp() { return nullptr; }
App* createSensorsApp() { return nullptr; }
namespace hal { bool groveAcquire(const void*, const char*) { return true; } void groveRelease(const void*) {} const char* groveOwnerName() { return ""; } }

#include "core/net/NetTools.h"
namespace nettools {
static PingStats s_p = {"192.168.1.254", 0xFE01A8C0, true, false, 42, 41, 4, 2, 31, 6.2f};
bool pingStart(const char*) { return true; } void pingStop() {}
const PingStats& ping() { return s_p; }
int pingHistory(int16_t* o, int m) { int n = m < 42 ? m : 42; for (int i = 0; i < n; ++i) o[i] = i == 20 ? -1 : 3 + (i * 7) % 11; return n; }
static Device s_d[] = {{0x4D01A8C0, {0x24,0x58,0x7C,1,2,3}, true, 0}, {0xFE01A8C0, {0xA4,0x2B,0xB0,1,2,3}, true, 2},
                       {0x0A01A8C0, {0x3C,0x22,0xFB,9,8,7}, true, 12}, {0x2101A8C0, {0xF0,0x9F,0xC2,4,5,6}, true, -1}};
bool sweepStart() { return true; } void sweepStop() {} bool sweeping() { return false; } int sweepProgress() { return 254; }
int deviceCount() { return 4; } const Device& device(int i) { return s_d[i]; }
static OpenPort s_o[] = {{23, "Telnet", true, "BusyBox telnetd"}, {80, "HTTP (web)", false, "lighttpd 1.4"}, {443, "HTTPS (web)", false, ""}, {7547, "TR-069 (módem)", true, ""}};
bool portScanStart(uint32_t) { return true; } bool portScanning() { return false; } int portScanProgress() { return 34; }
int portScanTotal() { return 34; } uint32_t portScanIp() { return 0xFE01A8C0; } int openPortCount() { return 4; }
const OpenPort& openPort(int i) { return s_o[i]; }
int auditBuild(AuditItem*, int, int, const bool*) { return 0; }
bool speedStart() { return true; } SpeedState speedState() { return SpeedState::Done; } float speedMbps() { return 7.4f; }
uint32_t speedBytes() { return 1278416; } const char* speedError() { return ""; } void stopAll() {}
void ipToStr(uint32_t ip, char* out, int n) { snprintf(out, n, "%u.%u.%u.%u", ip & 255, (ip >> 8) & 255, (ip >> 16) & 255, ip >> 24); }
}

// --- Apps de usuario (Lua) y Tienda: sólo en el dispositivo -----------------------
#include "apps/AppRegistry.h"
App* createStoreApp() { return nullptr; }
namespace apps {
static AppInfo kUser[] = {
    {"culebrita", "Culebrita", "Culebrita", ui::Icon::Game, AppCategory::User, false, nullptr},
    {"clima", "Clima", "Clima", ui::Icon::Weather, AppCategory::User, false, nullptr},
};
void scanUserApps() {}
int userCount() { return 2; }
const AppInfo& userAt(int i) { return kUser[i]; }
const char* userPath(const AppInfo*) { return nullptr; }
}
namespace kernel { void notify(const char*) {} }
