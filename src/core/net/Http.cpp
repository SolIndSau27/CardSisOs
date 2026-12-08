/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/Http.cpp
 */
#include "Http.h"
#include "Net.h"
#include "core/Version.h"
#include "core/hal/Hal.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <stdio.h>
#include <string.h>

extern const uint8_t ca_bundle_start[] asm("_binary_data_x509_crt_bundle_bin_start");

namespace http {

// El cifrado TLS necesita unos 45 KB de memoria interna.
static constexpr uint32_t MIN_HEAP_TLS = 52 * 1024;

static int getImpl(const char* url, char* buf, char** pbuf, size_t max, size_t* len, char* err, size_t errLen);

int get(const char* url, char* buf, size_t max, size_t* len, char* err, size_t errLen) {
    return getImpl(url, buf, nullptr, max, len, err, errLen);
}

// Si pbuf no es nulo, la memoria se reserva DESPUÉS de la conexión segura
// (que necesita ~45 KB libres) y del tamaño justo del archivo.
static int getImpl(const char* url, char* buf, char** pbuf, size_t max, size_t* len, char* err, size_t errLen) {
    *len = 0;
    if (buf && max) buf[0] = 0;
    err[0] = 0;
    if (!net::connected()) { snprintf(err, errLen, "Sin WiFi"); return -1; }
    const bool tls = strncmp(url, "https://", 8) == 0;
    if (strncmp(url, "http://", 7) != 0 && !tls) { snprintf(err, errLen, "El enlace debe empezar con http(s)://"); return -2; }
    if (tls && hal::freeHeap() < MIN_HEAP_TLS) { snprintf(err, errLen, "Poca memoria (%uK): reinicia el Cardputer", (unsigned)(hal::freeHeap() / 1024)); return -3; }

    WiFiClientSecure secure;
    WiFiClient plain;
    HTTPClient h;
    if (tls) { secure.setCACertBundle(ca_bundle_start); secure.setTimeout(12); }
    h.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);     // GitHub redirige a su CDN
    h.setTimeout(12000);
    h.setUserAgent(CARDSISOS_NAME "/" CARDSISOS_VERSION);
    bool ok = tls ? h.begin(secure, url) : h.begin(plain, url);
    if (!ok) { snprintf(err, errLen, "Enlace inválido"); return -4; }
    int code = h.GET();
    if (code < 0) {
        // ¿DNS, conexión o cifrado? Si era el DNS, reintentar con DNS públicos.
        h.end();
        char host[64] = "";
        const char* hp = strstr(url, "://") + 3;
        size_t hl = strcspn(hp, "/:?");
        snprintf(host, sizeof(host), "%.*s", (int)(hl < 63 ? hl : 63), hp);
        if (net::diagnose(host, err, errLen)) {
            ok = tls ? h.begin(secure, url) : h.begin(plain, url);
            code = ok ? h.GET() : -1;
            if (code >= 0) err[0] = 0;
        }
        if (code < 0) { if (!err[0]) snprintf(err, errLen, "Sin conexión al servidor (%d)", code); h.end(); return code; }
    }
    if (code != HTTP_CODE_OK) {
        if (code < 0) snprintf(err, errLen, "Sin conexión al servidor (%d)", code);
        else if (code == 404) snprintf(err, errLen, "No existe en el servidor (404)");
        else snprintf(err, errLen, "El servidor respondió %d", code);
        h.end();
        return code;
    }
    int total = h.getSize();
    if (total > 0 && (size_t)total >= max) {
        snprintf(err, errLen, "Archivo muy grande (%d KB, máx. %u)", total / 1024, (unsigned)(max / 1024));
        h.end();
        return -5;
    }
    if (pbuf) {
        size_t want = total > 0 ? (size_t)total + 1 : max;
        buf = (char*)malloc(want);
        if (!buf) { snprintf(err, errLen, "Sin memoria para el archivo"); h.end(); return -7; }
        *pbuf = buf;
        max = want;
    }
    WiFiClient* s = h.getStreamPtr();
    uint32_t last = millis();
    size_t n = 0;
    while (h.connected() && (total < 0 || (int)n < total)) {
        int av = s->available();
        if (av > 0) {
            if (n + av >= max) { snprintf(err, errLen, "Archivo muy grande (máx. %u KB)", (unsigned)(max / 1024)); h.end(); return -5; }
            n += s->readBytes(buf + n, av);
            last = millis();
        } else {
            if (millis() - last > 10000) break;
            delay(2);
        }
    }
    buf[n] = 0;
    *len = n;
    h.end();
    if (total > 0 && (int)n < total) { snprintf(err, errLen, "Descarga incompleta"); return -6; }
    return code;
}

// --- Segundo plano -------------------------------------------------------------
static volatile bool s_busy = false, s_done = false;
static int    s_code = 0;
static char   s_err[64] = "";
static char*  s_buf = nullptr;
static size_t s_len = 0, s_max = 0;
static char   s_url[200];

static void task(void*) {
    s_code = getImpl(s_url, nullptr, &s_buf, s_max, &s_len, s_err, sizeof(s_err));
    s_busy = false;
    s_done = true;
    vTaskDelete(nullptr);
}

bool startAsync(const char* url, size_t max) {
    if (s_busy) return false;
    if (s_buf) { free(s_buf); s_buf = nullptr; }
    strncpy(s_url, url, sizeof(s_url) - 1); s_url[sizeof(s_url) - 1] = 0;
    s_max = max; s_len = 0; s_done = false; s_busy = true;
    if (xTaskCreatePinnedToCore(task, "http", 8192, nullptr, 1, nullptr, 0) != pdPASS) {
        s_busy = false; s_done = true; s_code = -8;
        snprintf(s_err, sizeof(s_err), "No se pudo iniciar la descarga");
    }
    return true;
}

bool        busy()        { return s_busy; }
bool        done()        { return s_done; }
int         resultCode()  { return s_code; }
const char* resultError() { return s_err; }

char* takeResult(size_t* len) {
    s_done = false;
    char* b = s_buf;
    s_buf = nullptr;
    *len = s_len;
    if (s_code != 200 && b) { free(b); b = nullptr; }
    return b;
}

}  // namespace http
