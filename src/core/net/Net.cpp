/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/Net.cpp
 */
#include "Net.h"
#include "core/Clock.h"
#include "core/Settings.h"
#include <WiFi.h>
#include <string.h>

namespace net {

static State    s_state = State::Off;
static bool     s_justConnected = false;
static uint32_t s_connectStart = 0;
static bool     s_scanning = false;
static int      s_scanCount = 0;
static int      s_scanError = 0;      // código de error del último escaneo (0 = bien)
static bool     s_reconnectAfterScan = false;

static constexpr uint32_t CONNECT_TIMEOUT_MS = 15000;

static void startConnect() {
    const auto& cfg = settings::get();
    if (!cfg.wifiSsid[0]) { s_state = State::Off; return; }
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(cfg.wifiSsid, cfg.wifiPass);
    s_state = State::Connecting;
    s_connectStart = millis();
}

void begin() {
    WiFi.persistent(false);              // la red se guarda en nuestra NVS, no en la del WiFi
    startConnect();
}

void update(uint32_t now) {
    if (s_scanning) {
        int n = WiFi.scanComplete();
        if (n >= 0) { s_scanCount = n; s_scanning = false; }
        else if (n == WIFI_SCAN_FAILED) { s_scanCount = 0; s_scanError = n; s_scanning = false; }
        if (!s_scanning) {
            log_i("[wifi] escaneo terminado: %d redes (error %d)", s_scanCount, s_scanError);
            if (s_reconnectAfterScan) { s_reconnectAfterScan = false; startConnect(); }
        }
    }

    bool up = WiFi.status() == WL_CONNECTED;
    switch (s_state) {
        case State::Connecting:
            if (up) {
                s_state = State::Connected;
                s_justConnected = true;
                const auto& cfg = settings::get();
                sysclock::startNtp(cfg.ntpServer, cfg.tzPosix);
            } else if (now - s_connectStart > CONNECT_TIMEOUT_MS) {
                s_state = State::Failed;
            }
            break;
        case State::Connected:
            if (!up) { s_state = State::Connecting; s_connectStart = now; }   // autorreconexión
            break;
        case State::Failed:
            if (up) { s_state = State::Connected; s_justConnected = true; }
            break;
        default: break;
    }
}

State state()     { return s_state; }
bool  connected() { return s_state == State::Connected; }

bool justConnected() {
    bool j = s_justConnected;
    s_justConnected = false;
    return j;
}

void connect(const char* ssid, const char* pass) {
    auto& cfg = settings::get();
    strncpy(cfg.wifiSsid, ssid, sizeof(cfg.wifiSsid) - 1);
    cfg.wifiSsid[sizeof(cfg.wifiSsid) - 1] = 0;
    strncpy(cfg.wifiPass, pass, sizeof(cfg.wifiPass) - 1);
    cfg.wifiPass[sizeof(cfg.wifiPass) - 1] = 0;
    settings::save();
    WiFi.disconnect();
    startConnect();
}

void disconnect() {
    WiFi.disconnect(true);
    WiFi.mode(WIFI_OFF);
    s_state = State::Off;
}

const char* ssid() { return settings::get().wifiSsid; }

void ipString(char* out, int n) {
    if (!connected()) { strncpy(out, "-", n); return; }
    strncpy(out, WiFi.localIP().toString().c_str(), n);
    out[n - 1] = 0;
}

int rssi() { return connected() ? WiFi.RSSI() : 0; }

void startScan() {
    if (s_scanning) return;
    s_scanError = 0;
    if (WiFi.getMode() == WIFI_OFF) {
        WiFi.mode(WIFI_STA);
        delay(100);
    }
    // El ESP32 rechaza escanear mientras intenta conectarse: se pausa el
    // intento y se reanuda al terminar la búsqueda.
    if (s_state == State::Connecting || s_state == State::Failed) {
        WiFi.disconnect();
        delay(100);
        s_reconnectAfterScan = settings::get().wifiSsid[0] != 0;
        s_state = State::Off;
    }
    WiFi.scanDelete();
    int r = WiFi.scanNetworks(true);     // asíncrono
    log_i("[wifi] inicio de escaneo: %d", r);
    if (r == WIFI_SCAN_FAILED) {
        // Segundo intento, bloqueante (máx. ~5 s).
        delay(200);
        r = WiFi.scanNetworks(false);
        log_i("[wifi] escaneo bloqueante: %d", r);
        s_scanCount = r < 0 ? 0 : r;
        s_scanError = r < 0 ? r : 0;
        s_scanning = false;
        if (s_reconnectAfterScan) { s_reconnectAfterScan = false; startConnect(); }
        return;
    }
    s_scanning = true;
    s_scanCount = -1;
}

int scanError() { return s_scanError; }

bool scanning()           { return s_scanning; }
int  scanCount()          { return s_scanning ? -1 : s_scanCount; }
const char* scanSsid(int i) {
    static String tmp;
    tmp = WiFi.SSID(i);
    return tmp.c_str();
}
int  scanRssi(int i)      { return WiFi.RSSI(i); }
bool scanOpen(int i)      { return WiFi.encryptionType(i) == WIFI_AUTH_OPEN; }

}  // namespace net
