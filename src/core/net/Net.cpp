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
#include <esp_heap_caps.h>
#include <esp_wifi.h>
#include <lwip/dns.h>
#include <lwip/netif.h>
#include <esp_netif.h>
#include <esp_netif_net_stack.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

// Acceso a los bits de estado del WiFi de Arduino (protegidos en la clase base).
struct WiFiBits : public WiFiGenericClass {
    static void set(int b)   { setStatusBits(b); }
    static void clear(int b) { clearStatusBits(b); }
};

namespace net {

static State    s_state = State::Off;
static bool     s_justConnected = false;
static uint32_t s_connectStart = 0;
static bool     s_scanning = false;
static int      s_scanCount = 0;
static int      s_scanError = 0;      // código de error del último escaneo (0 = bien)
static bool     s_reconnectAfterScan = false;
static uint32_t s_scanStart = 0;
static volatile bool s_scanDoneEvt = false;   // llegó el evento de fin de escaneo
static volatile int  s_scanEvtCount = 0;      // redes que reporta ese evento
static bool     s_scanStopSent = false;       // ya se pidió cortar un escaneo lento
static bool     s_autoRecBefore = false;      // autorreconexión antes de escanear
static bool     s_wasConnected = false;       // estaba conectado al empezar a escanear
static uint32_t s_recheckAt = 0;
static bool     s_scanRetried = false;        // ya se reinició el radio una vez              // revisar la conexión tras escanear
static char     s_diag[64] = "";          // diagnóstico del último fallo de escaneo
static bool     s_radioOk = false;
static volatile uint8_t s_lastReason = 0;   // motivo de la última desconexión (wifi_err_reason_t)

// --- Bitácora de diagnóstico (se ve en Configuración › Diagnóstico WiFi) ---
static constexpr int LOG_LINES = 10;
static char s_log[LOG_LINES][40];
static int  s_logHead = 0, s_logCount = 0;
static portMUX_TYPE s_logMux = portMUX_INITIALIZER_UNLOCKED;

static void logLine(const char* fmt, ...) {
    char buf[40];
    int n = snprintf(buf, sizeof(buf), "%3u.%u ", (unsigned)(millis() / 1000), (unsigned)(millis() / 100 % 10));
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf + n, sizeof(buf) - n, fmt, ap);
    va_end(ap);
    log_i("[wifi] %s", buf);
    portENTER_CRITICAL(&s_logMux);
    memcpy(s_log[s_logHead], buf, sizeof(buf));
    s_logHead = (s_logHead + 1) % LOG_LINES;
    if (s_logCount < LOG_LINES) ++s_logCount;
    portEXIT_CRITICAL(&s_logMux);
}

static void onAnyEvent(arduino_event_id_t id, arduino_event_info_t info) {
    switch (id) {
        case ARDUINO_EVENT_WIFI_STA_START:        logLine("radio encendido"); break;
        case ARDUINO_EVENT_WIFI_STA_STOP:         logLine("radio apagado"); break;
        case ARDUINO_EVENT_WIFI_STA_CONNECTED:    logLine("asociado, canal %u", info.wifi_sta_connected.channel); break;
        case ARDUINO_EVENT_WIFI_STA_DISCONNECTED: logLine("desconexión, motivo %u", info.wifi_sta_disconnected.reason); break;
        case ARDUINO_EVENT_WIFI_STA_GOT_IP:       logLine("IP recibida"); break;
        case ARDUINO_EVENT_WIFI_STA_LOST_IP:      logLine("IP perdida"); break;
        case ARDUINO_EVENT_WIFI_SCAN_DONE:
            // Arduino ya guardó los resultados (WiFi.SSID(i)...) antes de avisarnos.
            s_scanEvtCount = info.wifi_scan_done.status == 0 ? info.wifi_scan_done.number : 0;
            s_scanDoneEvt = true;
            logLine("escaneo listo: %u redes", info.wifi_scan_done.number);
            break;
        case ARDUINO_EVENT_WIFI_STA_AUTHMODE_CHANGE: logLine("cambio de seguridad"); break;
        default:                                  logLine("evento %d", (int)id); break;
    }
}

// Fases de la conexión, para explicar en qué paso se atoró.
static volatile bool s_associated = false;   // el módem aceptó la contraseña
static esp_err_t     s_beginErr   = ESP_OK;  // error al pedir la conexión
static char          s_failBuf[40] = "";
static int           s_tries = 0;         // formas probadas en esta ronda

static void onAssociated(arduino_event_id_t, arduino_event_info_t) {
    s_associated = true;
    log_i("[wifi] asociado al módem, esperando IP");
}

static void onDisconnected(arduino_event_id_t, arduino_event_info_t info) {
    s_associated = false;
    uint8_t r = info.wifi_sta_disconnected.reason;
    if (r != WIFI_REASON_ASSOC_LEAVE) s_lastReason = r;   // ASSOC_LEAVE = lo desconectamos nosotros
    log_i("[wifi] desconectado, motivo %u", r);
}

static void setDiag(const char* what, esp_err_t err) {
    snprintf(s_diag, sizeof(s_diag), "%s: %s · %uK libres", what, esp_err_to_name(err),
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    log_e("[wifi] %s", s_diag);
}

// Enciende el radio en modo estación. Devuelve false si el chip lo rechaza.
static bool ensureRadio() {
    wifi_mode_t m = WIFI_MODE_NULL;
    if (esp_wifi_get_mode(&m) == ESP_OK && (m & WIFI_MODE_STA)) return true;
    if (!WiFi.mode(WIFI_STA)) {
        wifi_mode_t mm; setDiag("No enciende el WiFi", esp_wifi_get_mode(&mm));
        return false;
    }
    delay(100);
    return true;
}

static constexpr uint32_t CONNECT_TIMEOUT_MS = 20000;

// --- Formas de conexión ------------------------------------------------------------
// Algunos módems rechazan la asociación (motivo 203) con la configuración por
// omisión. Se prueban variantes una tras otra y se recuerda la que funcionó:
//   0  Arduino por omisión (WPA2/WPA3, PMF opcional, 802.11 b/g/n)
//   1  punto de acceso fijo (BSSID + canal), WPA2, sin PMF
//   2  igual que 1 pero sólo 802.11 b/g (sin "n")
//   3  igual que 1, con PMF opcional y potencia de 11 dBm
static constexpr int WIFI_MODES = 4;
static int s_mode = 0;

static void startModeCustom(int mode) {
    const auto& cfg = settings::get();
    WiFi.setAutoReconnect(false);            // los reintentos los manejamos aquí
    esp_wifi_disconnect();
    delay(100);

    // Buscar el punto de acceso con esa red (el de mejor señal).
    uint8_t bssid[6] = {0};
    int ch = 0, auth = -1;
    int n = WiFi.scanNetworks(false, false, false, 200, 0, cfg.wifiSsid);
    for (int i = 0; i < n; ++i) {
        if (WiFi.SSID(i) == cfg.wifiSsid) {
            memcpy(bssid, WiFi.BSSID(i), 6);
            ch = WiFi.channel(i);
            auth = WiFi.encryptionType(i);
            break;
        }
    }
    WiFi.scanDelete();
    logLine("modo %d: canal %d, seg %d", mode, ch, auth);

    esp_wifi_set_protocol(WIFI_IF_STA, mode == 2 ? (WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G)
                                                 : (WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N));
    WiFi.setTxPower(mode == 3 ? WIFI_POWER_11dBm : WIFI_POWER_19_5dBm);

    wifi_config_t conf;
    memset(&conf, 0, sizeof(conf));
    strncpy((char*)conf.sta.ssid, cfg.wifiSsid, sizeof(conf.sta.ssid));
    strncpy((char*)conf.sta.password, cfg.wifiPass, sizeof(conf.sta.password));
    if (ch > 0) {
        conf.sta.bssid_set = 1;
        memcpy(conf.sta.bssid, bssid, 6);
        conf.sta.channel = ch;
    }
    conf.sta.threshold.authmode = cfg.wifiPass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
    conf.sta.pmf_cfg.capable = mode == 3;
    conf.sta.pmf_cfg.required = false;
    conf.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
    conf.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
    s_beginErr = esp_wifi_set_config(WIFI_IF_STA, &conf);
    if (s_beginErr == ESP_OK) s_beginErr = esp_wifi_connect();
    if (s_beginErr != ESP_OK) logLine("modo %d: %s", mode, esp_err_to_name(s_beginErr));
}

static void startConnect() {
    const auto& cfg = settings::get();
    if (!cfg.wifiSsid[0]) { s_state = State::Off; return; }
    if (!ensureRadio()) { s_state = State::Failed; return; }
    s_lastReason = 0;
    s_associated = false;
    s_beginErr = ESP_OK;
    esp_wifi_scan_stop();                     // por si quedó un escaneo en curso
    if (s_mode > 0) {
        startModeCustom(s_mode);
        s_state = s_beginErr == ESP_OK ? State::Connecting : State::Failed;
        s_connectStart = millis();
        return;
    }
    esp_wifi_set_protocol(WIFI_IF_STA, WIFI_PROTOCOL_11B | WIFI_PROTOCOL_11G | WIFI_PROTOCOL_11N);
    WiFi.setAutoReconnect(true);
    // Acepta también WPA (TKIP), que usan algunos módems viejos; Arduino
    // por omisión sólo acepta WPA2 o superior.
    WiFi.setMinSecurity(cfg.wifiPass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN);
    wl_status_t r = WiFi.begin(cfg.wifiSsid, cfg.wifiPass);
    logLine("begin = %d (%u car. clave)", (int)r, (unsigned)strlen(cfg.wifiPass));
    if (r == WL_CONNECT_FAILED) {
        // Segundo intento directo con el ESP-IDF para conocer el error exacto.
        wifi_config_t conf;
        memset(&conf, 0, sizeof(conf));
        strncpy((char*)conf.sta.ssid, cfg.wifiSsid, sizeof(conf.sta.ssid));
        strncpy((char*)conf.sta.password, cfg.wifiPass, sizeof(conf.sta.password));
        conf.sta.threshold.authmode = cfg.wifiPass[0] ? WIFI_AUTH_WPA_PSK : WIFI_AUTH_OPEN;
        conf.sta.pmf_cfg.capable = true;
        conf.sta.scan_method = WIFI_ALL_CHANNEL_SCAN;
        conf.sta.sort_method = WIFI_CONNECT_AP_BY_SIGNAL;
        esp_wifi_disconnect();
        delay(50);
        s_beginErr = esp_wifi_set_config(WIFI_IF_STA, &conf);
        if (s_beginErr == ESP_OK) s_beginErr = esp_wifi_connect();
        logLine("directo: %s", esp_err_to_name(s_beginErr));
    }
    s_state = s_beginErr == ESP_OK ? State::Connecting : State::Failed;
    s_connectStart = millis();
}

void begin() {
    WiFi.persistent(false);              // la red se guarda en nuestra NVS, no en la del WiFi
    WiFi.onEvent(onAnyEvent);            // todos los eventos, para la bitácora
    WiFi.onEvent(onDisconnected, ARDUINO_EVENT_WIFI_STA_DISCONNECTED);
    WiFi.onEvent(onAssociated, ARDUINO_EVENT_WIFI_STA_CONNECTED);
    s_mode = settings::get().wifiMode % WIFI_MODES;
    s_tries = 0;
    s_radioOk = ensureRadio();           // encendido desde el arranque (ver Kernel::begin)
    log_i("[wifi] radio %s", s_radioOk ? "listo" : "FALLÓ");
    startConnect();
}

static void radioRestart();
static esp_err_t beginIdfScan();

void update(uint32_t now) {
    if (s_scanning) {
        const uint32_t el = now - s_scanStart;
        // Un aviso que llega casi al instante es del escaneo viejo que se cortó.
        if (s_scanDoneEvt && el < 400) s_scanDoneEvt = false;
        if (s_scanDoneEvt) {
            s_scanCount = s_scanEvtCount; s_scanning = false;
        } else if (el > 8000 && !s_scanStopSent) {
            // Escaneo atorado: cortarlo; el ESP32 entrega lo que alcanzó a ver.
            s_scanStopSent = true;
            logLine("escaneo lento, cortando");
            esp_wifi_scan_stop();
        } else if (el > 10000 && !s_scanRetried) {
            // Sigue atorado: reiniciar el radio y volver a intentar una vez.
            s_scanRetried = true;
            logLine("escaneo atorado, reiniciando radio");
            if (s_wasConnected) { s_reconnectAfterScan = true; s_wasConnected = false; s_state = State::Off; }
            radioRestart();
            if (beginIdfScan() != ESP_OK) s_scanStart = now - 20000;   // forzar el error
        } else if (el > 10000) {
            WiFiBits::clear(WIFI_SCANNING_BIT);
            s_scanCount = 0; s_scanError = -3; s_scanning = false;
            snprintf(s_diag, sizeof(s_diag), "Tiempo agotado al escanear");
        }
        if (!s_scanning) {
            log_i("[wifi] escaneo terminado: %d redes (error %d)", s_scanCount, s_scanError);
            WiFi.setAutoReconnect(s_autoRecBefore);
            if (s_reconnectAfterScan) { s_reconnectAfterScan = false; startConnect(); }
            else if (s_wasConnected) s_recheckAt = now + 3000;

        }
        // Mientras se escanea estando conectado, WiFi.status() parpadea: no dejar
        // que la máquina de estados crea que se perdió la conexión y reconecte
        // (eso cancelaría el escaneo y la lista saldría vacía).
        if (s_scanning) return;
    }

    bool up = WiFi.status() == WL_CONNECTED;
    // Si durante la búsqueda se cayó la conexión (la autorreconexión estaba
    // en pausa), reconectar; se da un margen porque el estado parpadea.
    if (s_recheckAt && (int32_t)(now - s_recheckAt) >= 0) {
        s_recheckAt = 0;
        if (!up && settings::get().wifiSsid[0]) { logLine("se perdió al buscar, reconectando"); startConnect(); return; }
    }
    switch (s_state) {
        case State::Connecting:
            if (up) {
                s_state = State::Connected;
                s_justConnected = true;
                logLine("conectado (modo %d)", s_mode);
                // DNS de respaldo por si el del módem/teléfono no responde.
                { ip_addr_t d; IP_ADDR4(&d, 1, 1, 1, 1); dns_setserver(1, &d); }
                // Paquetes más chicos (MTU 1280): los hotspots de teléfono suelen
                // tirar los grandes y el saludo HTTPS se quedaba atorado.
                if (esp_netif_t* en = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF")) {
                    if (struct netif* ni = (struct netif*)esp_netif_get_netif_impl(en)) ni->mtu = 1280;
                }
                s_tries = 0;
                if (settings::get().wifiMode != s_mode) { settings::get().wifiMode = (uint8_t)s_mode; settings::save(); }
                WiFi.setAutoReconnect(true);
                const auto& cfg = settings::get();
                sysclock::startNtp(cfg.ntpServer, cfg.tzPosix);
            } else if (now - s_connectStart > 1500 &&
                       (s_lastReason == WIFI_REASON_ASSOC_FAIL || s_lastReason == WIFI_REASON_ASSOC_EXPIRE ||
                        s_lastReason == WIFI_REASON_CONNECTION_FAIL ||
                        (s_lastReason == 0 && !s_associated && now - s_connectStart > CONNECT_TIMEOUT_MS))) {
                // El módem rechazó la asociación o no respondió: probar la siguiente forma.
                if (++s_tries < WIFI_MODES) {
                    s_mode = (s_mode + 1) % WIFI_MODES;
                    logLine("motivo %u: probando modo %d", (unsigned)s_lastReason, s_mode);
                    startConnect();
                } else {
                    logLine("ninguna forma funcionó");
                    s_state = State::Failed;
                }
            } else if (now - s_connectStart > CONNECT_TIMEOUT_MS) {
                logLine("tiempo agotado");
                s_state = State::Failed;
            } else if (s_lastReason == WIFI_REASON_AUTH_FAIL || s_lastReason == WIFI_REASON_AUTH_EXPIRE ||
                       s_lastReason == WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT ||
                       s_lastReason == WIFI_REASON_HANDSHAKE_TIMEOUT || s_lastReason == WIFI_REASON_NO_AP_FOUND) {
                // Contraseña mala o red inexistente: avisar ya, sin esperar el tiempo límite.
                if (now - s_connectStart > 4000) s_state = State::Failed;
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

int logCount() { return s_logCount; }
void logGet(int i, char* out, int n) {        // 0 = la más antigua
    portENTER_CRITICAL(&s_logMux);
    int idx = (s_logHead - s_logCount + i + LOG_LINES) % LOG_LINES;
    strncpy(out, s_log[idx], n);
    portEXIT_CRITICAL(&s_logMux);
    out[n - 1] = 0;
}

void connect(const char* ssid, const char* pass) {
    // Red nueva: empezar por el modo que funcionó antes (o el normal).
    bool same = strcmp(ssid, settings::get().wifiSsid) == 0;
    s_mode = same ? settings::get().wifiMode % WIFI_MODES : 0;
    s_tries = 0;
    logLine("conectar a %.20s", ssid);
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

// Reinicia el radio (sin perder la configuración) para salir de cualquier
// intento de conexión o escaneo atorado dentro del controlador WiFi.
static void radioRestart() {
    esp_wifi_scan_stop();
    esp_wifi_disconnect();
    esp_wifi_stop();
    delay(80);
    esp_wifi_start();
    delay(250);
}

static esp_err_t beginIdfScan() {
    wifi_scan_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.scan_type = WIFI_SCAN_TYPE_ACTIVE;
    cfg.scan_time.active.min = 80;
    cfg.scan_time.active.max = 250;
    WiFi.scanDelete();
    s_scanDoneEvt = false;
    s_scanStopSent = false;
    WiFiBits::clear(WIFI_SCAN_DONE_BIT);
    WiFiBits::set(WIFI_SCANNING_BIT);
    esp_err_t err = esp_wifi_scan_start(&cfg, false);
    if (err == ESP_OK) s_scanStart = millis();
    else WiFiBits::clear(WIFI_SCANNING_BIT);
    log_i("[wifi] inicio de escaneo: %s", esp_err_to_name(err));
    return err;
}

void startScan() {
    if (s_scanning) return;
    s_scanError = 0;
    s_diag[0] = 0;
    if (!ensureRadio()) { s_scanError = -2; s_scanCount = 0; return; }

    // Mientras busca, nada debe pedir una conexión: la autorreconexión de
    // Arduino (cuando la red guardada no está cerca) cancelaba el escaneo y
    // éste se quedaba colgado (error -3).
    s_autoRecBefore = WiFi.getAutoReconnect();
    WiFi.setAutoReconnect(false);
    s_wasConnected = s_state == State::Connected;
    s_scanRetried = false;
    // Si no está conectado, puede haber un intento de conexión en curso que
    // bloquea el escaneo: se reinicia el radio para empezar limpio y se
    // reanuda la conexión al terminar.
    if (!s_wasConnected) {
        s_reconnectAfterScan = settings::get().wifiSsid[0] != 0;
        s_state = State::Off;
        radioRestart();
    } else {
        esp_wifi_scan_stop();
    }
    esp_err_t err = beginIdfScan();
    if (err != ESP_OK && s_wasConnected) {   // conectado pero rechazado: forzar
        s_reconnectAfterScan = true;
        s_state = State::Off;
        radioRestart();
        err = beginIdfScan();
    }
    if (err == ESP_OK) { s_scanning = true; s_scanCount = -1; return; }

    WiFiBits::clear(WIFI_SCANNING_BIT);
    setDiag("Escaneo rechazado", err);
    s_scanError = -2;
    s_scanCount = 0;
    WiFi.setAutoReconnect(s_autoRecBefore);
    if (s_reconnectAfterScan) { s_reconnectAfterScan = false; startConnect(); }
}

const char* scanDiag() { return s_diag; }

const char* failReason() {
    static char buf[32];
    switch (s_lastReason) {
        case 0:
            if (s_state != State::Failed) return "";
            if (s_beginErr != ESP_OK) {
                snprintf(s_failBuf, sizeof(s_failBuf), "No inicia: %s", esp_err_to_name(s_beginErr));
                return s_failBuf;
            }
            if (s_associated) return "Conectado, el módem no da IP";
            return "Sin respuesta del módem";
        case WIFI_REASON_AUTH_EXPIRE:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_802_1X_AUTH_FAILED:
        case WIFI_REASON_MIC_FAILURE:             return "Contraseña incorrecta";
        case WIFI_REASON_NO_AP_FOUND:             return "No se encuentra la red";
        case WIFI_REASON_ASSOC_FAIL:
        case WIFI_REASON_ASSOC_TOOMANY:           return "El módem rechazó la conexión";
        case WIFI_REASON_BEACON_TIMEOUT:          return "Señal débil";
        case WIFI_REASON_CONNECTION_FAIL:         return "No se pudo conectar";
        default: snprintf(buf, sizeof(buf), "Error del WiFi %u", (unsigned)s_lastReason); return buf;
    }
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
int  scanChannel(int i)   { return WiFi.channel(i); }
const char* scanAuth(int i) {
    switch (WiFi.encryptionType(i)) {
        case WIFI_AUTH_OPEN:            return "Abierta";
        case WIFI_AUTH_WEP:             return "WEP";
        case WIFI_AUTH_WPA_PSK:         return "WPA";
        case WIFI_AUTH_WPA2_PSK:        return "WPA2";
        case WIFI_AUTH_WPA_WPA2_PSK:    return "WPA/WPA2";
        case WIFI_AUTH_WPA2_ENTERPRISE: return "WPA2-Ent";
        case WIFI_AUTH_WPA3_PSK:        return "WPA3";
        case WIFI_AUTH_WPA2_WPA3_PSK:   return "WPA2/WPA3";
        default:                        return "?";
    }
}
void scanBssid(int i, char* out, int n) {
    const uint8_t* b = WiFi.BSSID(i);
    if (!b) { strncpy(out, "-", n); return; }
    snprintf(out, n, "%02X:%02X:%02X:%02X:%02X:%02X", b[0], b[1], b[2], b[3], b[4], b[5]);
}
void gatewayString(char* out, int n) {
    if (!connected()) { strncpy(out, "-", n); return; }
    strncpy(out, WiFi.gatewayIP().toString().c_str(), n);
    out[n - 1] = 0;
}
uint32_t localIp()   { return connected() ? (uint32_t)WiFi.localIP() : 0; }
uint32_t subnetMask(){ return connected() ? (uint32_t)WiFi.subnetMask() : 0; }
int  channel()       { return connected() ? WiFi.channel() : 0; }

}  // namespace net

namespace net {

void usePublicDns() {
    ip_addr_t a, b;
    IP_ADDR4(&a, 1, 1, 1, 1);
    IP_ADDR4(&b, 8, 8, 8, 8);
    dns_setserver(0, &a);
    dns_setserver(1, &b);
    logLine("DNS públicos 1.1.1.1 / 8.8.8.8");
}

bool diagnose(const char* host, char* out, int n) {
    if (!connected()) { snprintf(out, n, "Sin WiFi"); return false; }
    IPAddress ip;
    if (!WiFi.hostByName(host, ip)) {
        logLine("DNS falló: %s", host);
        usePublicDns();
        if (!WiFi.hostByName(host, ip)) { snprintf(out, n, "No resuelve %s (DNS). ¿El teléfono tiene datos?", host); return false; }
        snprintf(out, n, "El DNS de la red falló; se usará 1.1.1.1");
        return true;
    }
    WiFiClient tcp;
    if (!tcp.connect(ip, 443, 6000)) {
        snprintf(out, n, "No conecta a %s: la red bloquea o no hay internet", ip.toString().c_str());
        logLine("TCP falló %s", ip.toString().c_str());
        return false;
    }
    tcp.stop();
    snprintf(out, n, "Falló el cifrado (memoria %uK, bloque %uK)",
             (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
             (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024));
    logLine("TLS falló, %uK", (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024));
    return false;
}

}  // namespace net
