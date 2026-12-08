/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/NetTools.cpp
 *
 * Ping: sesión de ICMP del ESP-IDF (ping_sock). Equipos: se hace ping a cada
 * dirección de la /24 en tandas de 6; un equipo cuenta como presente si
 * contesta el ping o si contestó a la petición ARP que el ping provoca
 * (muchos celulares y PCs bloquean el ping pero no pueden ignorar el ARP).
 * Velocidad: descarga por HTTPS el firmware publicado (≈1.3 MB) y mide.
 */
#include "NetTools.h"
#include "Net.h"
#include "core/Version.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <string.h>
#include <errno.h>
#include <fcntl.h>
#include "lwip/sockets.h"

extern "C" {
#include "lwip/etharp.h"
#include "lwip/netif.h"
#include "lwip/priv/tcpip_priv.h"
#include "ping/ping_sock.h"
}

extern const uint8_t ca_bundle_start[] asm("_binary_data_x509_crt_bundle_bin_start");

namespace nettools {

void ipToStr(uint32_t ip, char* out, int n) {
    snprintf(out, n, "%u.%u.%u.%u", (unsigned)(ip & 0xFF), (unsigned)((ip >> 8) & 0xFF),
             (unsigned)((ip >> 16) & 0xFF), (unsigned)(ip >> 24));
}

static esp_ping_handle_t makeSession(uint32_t ip, uint32_t count, uint32_t intervalMs, uint32_t timeoutMs,
                                     const esp_ping_callbacks_t& cbs) {
    esp_ping_config_t cfg = ESP_PING_DEFAULT_CONFIG();
    cfg.target_addr.type = IPADDR_TYPE_V4;
    cfg.target_addr.u_addr.ip4.addr = ip;
    cfg.count = count;
    cfg.interval_ms = intervalMs;
    cfg.timeout_ms = timeoutMs;
    cfg.task_stack_size = 2560;
    esp_ping_handle_t h = nullptr;
    if (esp_ping_new_session(&cfg, &cbs, &h) != ESP_OK) return nullptr;
    return h;
}

// --- Ping continuo -------------------------------------------------------------

static PingStats         s_ping = {};
static esp_ping_handle_t s_pingH = nullptr;
static TaskHandle_t      s_resolveTask = nullptr;
static constexpr int     HIST = 100;
static int16_t           s_hist[HIST];
static int               s_histN = 0;
static portMUX_TYPE      s_mux = portMUX_INITIALIZER_UNLOCKED;
static double            s_sum = 0;

static void pushHist(int v) {
    portENTER_CRITICAL(&s_mux);
    if (s_histN == HIST) { memmove(s_hist, s_hist + 1, sizeof(int16_t) * (HIST - 1)); --s_histN; }
    s_hist[s_histN++] = (int16_t)v;
    portEXIT_CRITICAL(&s_mux);
}

static void onPingOk(esp_ping_handle_t h, void*) {
    uint32_t t = 0;
    esp_ping_get_profile(h, ESP_PING_PROF_TIMEGAP, &t, sizeof(t));
    s_ping.sent++; s_ping.recv++;
    s_ping.lastMs = (int)t;
    if (s_ping.minMs < 0 || (int)t < s_ping.minMs) s_ping.minMs = t;
    if ((int)t > s_ping.maxMs) s_ping.maxMs = t;
    s_sum += t;
    s_ping.avgMs = (float)(s_sum / s_ping.recv);
    pushHist((int)t);
}
static void onPingTimeout(esp_ping_handle_t, void*) { s_ping.sent++; s_ping.lastMs = -1; pushHist(-1); }

static void resolveTask(void*) {
    IPAddress ip;
    if (!ip.fromString(s_ping.host) && !WiFi.hostByName(s_ping.host, ip)) {
        s_ping.resolveFailed = true;
        s_ping.running = false;
    } else if (s_ping.running) {
        s_ping.ip = (uint32_t)ip;
        esp_ping_callbacks_t cbs = {};
        cbs.on_ping_success = onPingOk;
        cbs.on_ping_timeout = onPingTimeout;
        s_pingH = makeSession(s_ping.ip, 0 /* infinito */, 1000, 1000, cbs);
        if (s_pingH) esp_ping_start(s_pingH); else s_ping.running = false;
    }
    s_resolveTask = nullptr;
    vTaskDelete(nullptr);
}

bool pingStart(const char* host) {
    pingStop();
    if (!net::connected() || s_resolveTask) return false;
    memset(&s_ping, 0, sizeof(s_ping));
    strncpy(s_ping.host, host, sizeof(s_ping.host) - 1);
    s_ping.minMs = -1;
    s_ping.lastMs = -1;
    s_ping.running = true;
    s_sum = 0;
    s_histN = 0;
    return xTaskCreatePinnedToCore(resolveTask, "ping_dns", 4096, nullptr, 1, &s_resolveTask, 0) == pdPASS;
}

void pingStop() {
    s_ping.running = false;
    if (s_pingH) { esp_ping_stop(s_pingH); esp_ping_delete_session(s_pingH); s_pingH = nullptr; }
}

const PingStats& ping() { return s_ping; }

int pingHistory(int16_t* out, int max) {
    portENTER_CRITICAL(&s_mux);
    int n = s_histN < max ? s_histN : max;
    memcpy(out, s_hist + s_histN - n, sizeof(int16_t) * n);
    portEXIT_CRITICAL(&s_mux);
    return n;
}

// --- Barrido de la red local -------------------------------------------------

static constexpr int MAX_DEV = 64;
static Device        s_dev[MAX_DEV];
static volatile int  s_devN = 0;
static volatile int  s_progress = 0;
static volatile bool s_sweeping = false;
static volatile bool s_sweepStop = false;
static TaskHandle_t  s_sweepTask = nullptr;

struct Slot { uint32_t ip; volatile bool done, ok; volatile uint32_t rtt; esp_ping_handle_t h; };

static void slotOk(esp_ping_handle_t h, void* a) {
    Slot* s = (Slot*)a; uint32_t t = 0;
    esp_ping_get_profile(h, ESP_PING_PROF_TIMEGAP, &t, sizeof(t));
    s->ok = true; s->rtt = t;
}
static void slotEnd(esp_ping_handle_t, void* a) { ((Slot*)a)->done = true; }

struct ArpCall { tcpip_api_call_data call; uint32_t ip; uint8_t mac[6]; bool found; };
static err_t arpLookup(tcpip_api_call_data* c) {
    ArpCall* a = (ArpCall*)c;
    ip4_addr_t ip; ip.addr = a->ip;
    struct eth_addr* eth = nullptr; const ip4_addr_t* ipr = nullptr;
    struct netif* nif = netif_default;
    if (nif && etharp_find_addr(nif, &ip, &eth, &ipr) >= 0 && eth) { memcpy(a->mac, eth->addr, 6); a->found = true; }
    return ERR_OK;
}

static void sweepTask(void*) {
    uint32_t self = net::localIp();
    uint32_t base = self & 0x00FFFFFF;              // /24 (orden de red: el último octeto va arriba)
    const int BATCH = 6;
    for (int host = 1; host <= 254 && !s_sweepStop && net::connected(); host += BATCH) {
        Slot slots[BATCH] = {};
        int n = 0;
        for (int k = 0; k < BATCH && host + k <= 254; ++k) {
            uint32_t ip = base | ((uint32_t)(host + k) << 24);
            if (ip == self) continue;
            Slot& s = slots[n];
            s.ip = ip;
            esp_ping_callbacks_t cbs = {};
            cbs.cb_args = &s;
            cbs.on_ping_success = slotOk;
            cbs.on_ping_end = slotEnd;
            s.h = makeSession(ip, 1, 0, 400, cbs);
            if (s.h) { esp_ping_start(s.h); ++n; }
        }
        uint32_t t0 = millis();
        for (bool all = false; !all && millis() - t0 < 1500;) {
            vTaskDelay(pdMS_TO_TICKS(20));
            all = true;
            for (int i = 0; i < n; ++i) if (!slots[i].done) all = false;
        }
        for (int i = 0; i < n; ++i) {
            Slot& s = slots[i];
            esp_ping_stop(s.h);
            esp_ping_delete_session(s.h);
            ArpCall a = {};
            a.ip = s.ip;
            tcpip_api_call(arpLookup, &a.call);
            if ((s.ok || a.found) && s_devN < MAX_DEV) {
                Device& d = s_dev[s_devN];
                d.ip = s.ip;
                d.hasMac = a.found;
                memcpy(d.mac, a.mac, 6);
                d.rttMs = s.ok ? (int16_t)s.rtt : -1;
                s_devN = s_devN + 1;
            }
        }
        s_progress = host + BATCH - 1 > 254 ? 254 : host + BATCH - 1;
    }
    s_sweeping = false;
    s_sweepTask = nullptr;
    vTaskDelete(nullptr);
}

bool sweepStart() {
    if (s_sweeping || !net::connected()) return false;
    s_devN = 0; s_progress = 0; s_sweepStop = false; s_sweeping = true;
    // Este equipo primero.
    s_dev[0].ip = net::localIp();
    s_dev[0].hasMac = WiFi.macAddress(s_dev[0].mac) != nullptr;
    s_dev[0].rttMs = 0;
    s_devN = 1;
    if (xTaskCreatePinnedToCore(sweepTask, "lan_scan", 4096, nullptr, 1, &s_sweepTask, 0) != pdPASS) { s_sweeping = false; return false; }
    return true;
}
void sweepStop()               { s_sweepStop = true; }
bool sweeping()                { return s_sweeping; }
int  sweepProgress()           { return s_progress; }
int  deviceCount()             { return s_devN; }
const Device& device(int i)    { return s_dev[i]; }

// --- Puertos ----------------------------------------------------------------------

struct PortDef { uint16_t port; const char* name; bool risky; };
static const PortDef kPorts[] = {
    {21, "FTP", true}, {22, "SSH", false}, {23, "Telnet", true}, {25, "SMTP", false}, {53, "DNS", false},
    {80, "HTTP (web)", false}, {102, "Siemens S7", true}, {110, "POP3", false}, {135, "RPC Windows", true},
    {139, "NetBIOS", true}, {143, "IMAP", false}, {443, "HTTPS (web)", false}, {445, "SMB compartido", true},
    {502, "Modbus TCP", true}, {554, "RTSP (cámara)", false}, {631, "Impresora IPP", false},
    {1883, "MQTT", true}, {1900, "UPnP", false}, {3306, "MySQL", true}, {3389, "Escritorio remoto", true},
    {4840, "OPC UA", false}, {5000, "UPnP / web", false}, {5432, "PostgreSQL", true}, {5900, "VNC", true},
    {7547, "TR-069 (módem)", true}, {8000, "Web alterna", false}, {8080, "Web alterna", false},
    {8443, "HTTPS alterna", false}, {8883, "MQTT seguro", false}, {9100, "Impresora", false},
    {20000, "DNP3", true}, {44818, "EtherNet/IP", true}, {49152, "UPnP / Windows", false},
    {62078, "iPhone sync", false},
};
static constexpr int N_PORTS = sizeof(kPorts) / sizeof(kPorts[0]);
static OpenPort      s_open[N_PORTS];
static volatile int  s_openN = 0, s_portDone = 0;
static volatile bool s_portScanning = false;
static uint32_t      s_portIp = 0;

// Lee un saludo corto del servicio para identificarlo (como 'nmap -sV' ligero).
static void grabBanner(int fd, uint16_t port, char* out, int n) {
    out[0] = 0;
    bool http = port == 80 || port == 8080 || port == 8000 || port == 5000 || port == 443 || port == 8443 || port == 631;
    // El socket es no bloqueante: damos un respiro para la respuesta.
    if (http) {
        const char* req = "HEAD / HTTP/1.0\r\n\r\n";
        lwip_send(fd, req, strlen(req), 0);
    }
    char buf[256];
    uint32_t t0 = millis();
    int got = 0;
    while (millis() - t0 < 350 && got < (int)sizeof(buf) - 1) {
        int r = lwip_recv(fd, buf + got, sizeof(buf) - 1 - got, MSG_DONTWAIT);
        if (r > 0) got += r;
        else if (r == 0) break;
        else { if (errno != EWOULDBLOCK && errno != EAGAIN) break; vTaskDelay(pdMS_TO_TICKS(20)); }
    }
    if (got <= 0) return;
    buf[got] = 0;
    if (http) {
        // Buscar el encabezado Server:
        for (char* p = buf; *p; ++p) if (!strncasecmp(p, "server:", 7)) {
            p += 7; while (*p == ' ') ++p;
            int k = 0; while (p[k] && p[k] != '\r' && p[k] != '\n' && k < n - 1) { out[k] = p[k]; ++k; } out[k] = 0;
            return;
        }
        // Código de estado de la primera línea.
        if (!strncmp(buf, "HTTP/", 5)) { int k = 0; while (buf[k] && buf[k] != '\r' && k < n - 1) { out[k] = buf[k]; ++k; } out[k] = 0; }
        return;
    }
    // Servicios de texto (FTP, SSH, SMTP, Telnet): primera línea imprimible.
    int k = 0;
    for (int i = 0; i < got && k < n - 1; ++i) {
        char c = buf[i];
        if (c == '\r' || c == '\n') { if (k) break; else continue; }
        if (c >= 0x20 && c < 0x7F) out[k++] = c;
    }
    out[k] = 0;
}

static void portTask(void*) {
    const int BATCH = 8;
    for (int i = 0; i < N_PORTS && net::connected(); i += BATCH) {
        int fds[BATCH]; int n = 0;
        for (int k = 0; k < BATCH && i + k < N_PORTS; ++k) {
            int s = lwip_socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
            fds[n++] = s;
            if (s < 0) continue;
            lwip_fcntl(s, F_SETFL, lwip_fcntl(s, F_GETFL, 0) | O_NONBLOCK);
            sockaddr_in a = {};
            a.sin_family = AF_INET;
            a.sin_port = htons(kPorts[i + k].port);
            a.sin_addr.s_addr = s_portIp;
            lwip_connect(s, (sockaddr*)&a, sizeof(a));
        }
        // Esperar hasta 800 ms a que las conexiones se resuelvan.
        uint32_t t0 = millis();
        bool pending = true;
        while (pending && millis() - t0 < 800) {
            fd_set wr; FD_ZERO(&wr); int maxfd = -1;
            for (int k = 0; k < n; ++k) if (fds[k] >= 0) { FD_SET(fds[k], &wr); if (fds[k] > maxfd) maxfd = fds[k]; }
            if (maxfd < 0) break;
            timeval tv = {0, 100000};
            int r = lwip_select(maxfd + 1, nullptr, &wr, nullptr, &tv);
            if (r <= 0) continue;
            pending = false;
            for (int k = 0; k < n; ++k) {
                if (fds[k] < 0) continue;
                if (!FD_ISSET(fds[k], &wr)) { pending = true; continue; }
                int err = 0; socklen_t len = sizeof(err);
                lwip_getsockopt(fds[k], SOL_SOCKET, SO_ERROR, &err, &len);
                if (err == 0 && s_openN < N_PORTS) {
                    const PortDef& d = kPorts[i + k];
                    OpenPort op; op.port = d.port; op.name = d.name; op.risky = d.risky;
                    grabBanner(fds[k], d.port, op.banner, sizeof(op.banner));
                    s_open[s_openN] = op;
                    s_openN = s_openN + 1;
                }
                lwip_close(fds[k]);
                fds[k] = -1;
            }
        }
        for (int k = 0; k < n; ++k) if (fds[k] >= 0) lwip_close(fds[k]);
        s_portDone = (i + BATCH > N_PORTS) ? N_PORTS : i + BATCH;
    }
    s_portScanning = false;
    vTaskDelete(nullptr);
}

bool portScanStart(uint32_t ip) {
    if (s_portScanning || !net::connected()) return false;
    s_portIp = ip; s_openN = 0; s_portDone = 0; s_portScanning = true;
    if (xTaskCreatePinnedToCore(portTask, "port_scan", 4096, nullptr, 1, nullptr, 0) != pdPASS) { s_portScanning = false; return false; }
    return true;
}
bool portScanning()            { return s_portScanning; }
int  portScanProgress()        { return s_portDone; }
int  portScanTotal()           { return N_PORTS; }
uint32_t portScanIp()          { return s_portIp; }
int  openPortCount()           { return s_openN; }
const OpenPort& openPort(int i){ return s_open[i]; }

// --- Velocidad -----------------------------------------------------------------

static volatile SpeedState s_speed = SpeedState::Idle;
static volatile uint32_t   s_bytes = 0;
static volatile float      s_mbps = 0;
static char                s_speedErr[48] = "";
static TaskHandle_t        s_speedTask = nullptr;

static void speedTask(void*) {
    WiFiClientSecure client;
    HTTPClient http;
    client.setCACertBundle(ca_bundle_start);
    client.setTimeout(15);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setTimeout(15000);
    http.setUserAgent(CARDSISOS_NAME "/" CARDSISOS_VERSION);
    http.begin(client, "https://github.com/SolIndSau27/cardsisos-releases/releases/latest/download/firmware.bin");
    int code = http.GET();
    if (code != 200) {
        snprintf(s_speedErr, sizeof(s_speedErr), code < 0 ? "Sin conexión con el servidor" : "El servidor respondió %d", code);
        s_speed = SpeedState::Failed;
    } else {
        WiFiClient* st = http.getStreamPtr();
        int total = http.getSize();
        static uint8_t buf[2048];
        uint32_t t0 = millis(), lastData = t0;
        while (http.connected() && (total < 0 || (int)s_bytes < total) && millis() - lastData < 8000) {
            size_t av = st->available();
            if (!av) { vTaskDelay(1); continue; }
            int r = st->readBytes(buf, av > sizeof(buf) ? sizeof(buf) : av);
            if (r > 0) { s_bytes += r; lastData = millis(); }
            uint32_t dt = millis() - t0;
            if (dt > 200) s_mbps = s_bytes * 8.0f / 1000.0f / dt;   // Mbit/s
        }
        s_speed = s_bytes > 0 ? SpeedState::Done : SpeedState::Failed;
        if (!s_bytes) snprintf(s_speedErr, sizeof(s_speedErr), "No llegaron datos");
    }
    http.end();
    s_speedTask = nullptr;
    vTaskDelete(nullptr);
}

bool speedStart() {
    if (s_speed == SpeedState::Running || !net::connected()) return false;
    s_bytes = 0; s_mbps = 0; s_speedErr[0] = 0;
    s_speed = SpeedState::Running;
    if (xTaskCreatePinnedToCore(speedTask, "speed", 8192, nullptr, 1, &s_speedTask, 0) != pdPASS) {
        s_speed = SpeedState::Failed; snprintf(s_speedErr, sizeof(s_speedErr), "Memoria insuficiente");
        return false;
    }
    return true;
}
SpeedState  speedState() { return s_speed; }
float       speedMbps()  { return s_mbps; }
uint32_t    speedBytes() { return s_bytes; }
const char* speedError() { return s_speedErr; }

int auditBuild(AuditItem* out, int max, int routerOpenPorts, const bool* portRisky) {
    int n = 0;
    auto add = [&](uint8_t lv, const char* t) { if (n < max) { out[n].level = lv; snprintf(out[n].text, sizeof(out[n].text), "%s", t); ++n; } };
    if (routerOpenPorts < 0) add(0, "Revisa los puertos del módem (Equipos > módem > P)");
    else {
        int risky = 0;
        if (portRisky) for (int i = 0; i < routerOpenPorts; ++i) if (portRisky[i]) ++risky;
        if (risky) add(2, "El módem tiene servicios de riesgo expuestos");
        else if (routerOpenPorts) add(1, "El módem responde en algunos puertos");
        else add(0, "El módem no deja puertos comunes abiertos");
    }
    return n;
}

void stopAll() { pingStop(); sweepStop(); }

}  // namespace nettools
