/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/Updater.cpp
 */
#include "Updater.h"
#include "Net.h"
#include "core/Version.h"
#include <Arduino.h>
#include <HTTPClient.h>
#include <esp_heap_caps.h>
#include <Update.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>
#include <stdlib.h>
#include <string.h>

// Certificados raíz (Mozilla) incrustados desde data/x509_crt_bundle.bin.
extern const uint8_t ca_bundle_start[] asm("_binary_data_x509_crt_bundle_bin_start");

// El core de Arduino marca la app como válida al arrancar, salvo que esta
// función devuelva true: así la confirmamos nosotros cuando todo cargó bien.
extern "C" bool verifyRollbackLater() { return true; }

namespace updater {

static volatile State s_state = State::Idle;
static volatile int   s_progress = 0;
static char s_version[16] = "";
static char s_url[256]    = "";
static char s_md5[33]     = "";
static char s_notes[96]   = "";
static char s_error[64]   = "";
static uint32_t s_size = 0;
static TaskHandle_t s_task = nullptr;

State       state()         { return s_state; }
int         progress()      { return s_progress; }
const char* latestVersion() { return s_version; }
const char* notes()         { return s_notes; }
const char* error()         { return s_error; }

int compareVersions(const char* a, const char* b) {
    for (int i = 0; i < 3; ++i) {
        long x = strtol(a, (char**)&a, 10), y = strtol(b, (char**)&b, 10);
        if (x != y) return x < y ? -1 : 1;
        if (*a == '.') ++a;
        if (*b == '.') ++b;
    }
    return 0;
}

// Lector mínimo de JSON plano: busca "clave": "texto" o "clave": número.
static bool jsonGet(const String& js, const char* key, char* out, size_t n) {
    String k = String("\"") + key + "\"";
    int p = js.indexOf(k);
    if (p < 0) return false;
    p = js.indexOf(':', p + k.length());
    if (p < 0) return false;
    ++p;
    while (p < (int)js.length() && isspace((unsigned char)js[p])) ++p;
    size_t o = 0;
    if (js[p] == '"') {
        ++p;
        while (p < (int)js.length() && js[p] != '"' && o + 1 < n) {
            if (js[p] == '\\' && p + 1 < (int)js.length()) ++p;
            out[o++] = js[p++];
        }
    } else {
        while (p < (int)js.length() && (isdigit((unsigned char)js[p]) || js[p] == '.') && o + 1 < n) out[o++] = js[p++];
    }
    out[o] = 0;
    return o > 0;
}

static void fail(const char* msg) {
    strncpy(s_error, msg, sizeof(s_error) - 1);
    s_error[sizeof(s_error) - 1] = 0;
    s_state = State::Error;
}

static void beginHttps(HTTPClient& http, WiFiClientSecure& client, const char* url) {
    client.setCACertBundle(ca_bundle_start);
    client.setTimeout(15);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);   // GitHub redirige a su CDN
    http.setTimeout(15000);
    http.setUserAgent(CARDSISOS_NAME "/" CARDSISOS_VERSION);
    http.begin(client, url);
}

// La conexión segura (TLS) necesita ~45 KB libres y bloques de 16 KB.
static bool enoughMemory() {
    uint32_t freeK = heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024;
    uint32_t blockK = heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024;
    if (freeK >= 48 && blockK >= 18) return true;
    char msg[64];
    snprintf(msg, sizeof(msg), "Poca memoria (%uK, bloque %uK): reinicia y actualiza primero", (unsigned)freeK, (unsigned)blockK);
    fail(msg);
    return false;
}

static void checkTask(void*) {
    if (!enoughMemory()) { s_task = nullptr; vTaskDelete(nullptr); return; }
    WiFiClientSecure client;
    HTTPClient http;
    // Hasta 3 intentos: con hotspots de teléfono la primera conexión a veces falla.
    int code = -1;
    char diag[64] = "";
    for (int attempt = 0; attempt < 3; ++attempt) {
        if (attempt) { http.end(); client.stop(); delay(1000); }
        beginHttps(http, client, MANIFEST_URL);
        code = http.GET();
        if (code == HTTP_CODE_OK || code > 0) break;
        // Averiguar en qué paso falla; si es el DNS se cambia y se reintenta.
        http.end(); client.stop();
        bool retry = net::diagnose("github.com", diag, sizeof(diag));
        if (!retry && attempt >= 1) break;
    }
    if (code != HTTP_CODE_OK) {
        char msg[64];
        if (code < 0 && diag[0])
            snprintf(msg, sizeof(msg), "%s", diag);
        else if (code < 0)
            snprintf(msg, sizeof(msg), "Sin conexión al servidor (%d · %uK)", code,
                     (unsigned)(ESP.getFreeHeap() / 1024));
        else
            snprintf(msg, sizeof(msg), "Servidor respondió %d", code);
        fail(msg);
    } else {
        String js = http.getString();
        char size[16] = "";
        if (!jsonGet(js, "version", s_version, sizeof(s_version)) ||
            !jsonGet(js, "url", s_url, sizeof(s_url)) ||
            !jsonGet(js, "size", size, sizeof(size))) {
            fail("Archivo de versión inválido");
        } else {
            s_size = strtoul(size, nullptr, 10);
            if (!jsonGet(js, "md5", s_md5, sizeof(s_md5))) s_md5[0] = 0;
            if (!jsonGet(js, "notes", s_notes, sizeof(s_notes))) s_notes[0] = 0;
            s_state = compareVersions(s_version, CARDSISOS_VERSION) > 0 ? State::Available : State::UpToDate;
        }
    }
    http.end();
    s_task = nullptr;
    vTaskDelete(nullptr);
}

static void installTask(void*) {
    if (!enoughMemory()) { s_task = nullptr; vTaskDelete(nullptr); return; }
    WiFiClientSecure client;
    HTTPClient http;
    beginHttps(http, client, s_url);
    int code = http.GET();
    int len = http.getSize();
    if (code != HTTP_CODE_OK) {
        char msg[48];
        snprintf(msg, sizeof(msg), "Descarga falló (%d)", code);
        fail(msg);
    } else if (len <= 0 || (s_size && (uint32_t)len != s_size)) {
        fail("Tamaño de archivo inesperado");
    } else if (!Update.begin(len, U_FLASH)) {
        fail("No cabe en la memoria");
    } else {
        if (s_md5[0]) Update.setMD5(s_md5);
        WiFiClient* stream = http.getStreamPtr();
        static uint8_t buf[2048];
        int done = 0;
        uint32_t lastData = millis();
        while (done < len) {
            size_t avail = stream->available();
            if (!avail) {
                if (!http.connected() || millis() - lastData > 20000) break;
                delay(5);
                continue;
            }
            int n = stream->readBytes(buf, avail > sizeof(buf) ? sizeof(buf) : avail);
            if (n <= 0) continue;
            if (Update.write(buf, n) != (size_t)n) break;
            done += n;
            lastData = millis();
            s_progress = (int)((int64_t)done * 100 / len);
        }
        if (done != len) {
            Update.abort();
            fail("Descarga interrumpida");
        } else if (!Update.end()) {
            fail(Update.getError() == UPDATE_ERROR_MD5 ? "Archivo dañado (MD5)" : "No se pudo instalar");
        } else {
            s_progress = 100;
            s_state = State::ReadyToReboot;
        }
    }
    http.end();
    s_task = nullptr;
    vTaskDelete(nullptr);
}

void checkAsync() {
    if (s_task) return;
    if (!net::connected()) { fail("Sin WiFi"); return; }
    s_state = State::Checking;
    // TLS necesita pila generosa; la tarea vive sólo durante la consulta.
    xTaskCreatePinnedToCore(checkTask, "upd_check", 8192, nullptr, 1, &s_task, 0);
}

void installAsync() {
    if (s_task || s_state != State::Available) return;
    s_progress = 0;
    s_state = State::Downloading;
    xTaskCreatePinnedToCore(installTask, "upd_install", 8192, nullptr, 1, &s_task, 0);
}

void confirmBootOk() {
    const esp_partition_t* running = esp_ota_get_running_partition();
    esp_ota_img_states_t st;
    if (esp_ota_get_state_partition(running, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
        esp_ota_mark_app_valid_cancel_rollback();
    }
}

bool rolledBack() {
    const esp_partition_t* last = esp_ota_get_last_invalid_partition();
    return last != nullptr;
}

}  // namespace updater
