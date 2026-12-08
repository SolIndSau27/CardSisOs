/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Settings.cpp — Lectura/escritura de configuración con Preferences,
 * más una copia en la microSD para sobrevivir a una grabación completa.
 */
#include "Settings.h"
#include "core/hal/Hal.h"
#include <Preferences.h>
#include <SD.h>
#include <stdlib.h>
#include <string.h>

namespace settings {

static Values s_values;
static bool   s_empty = false;
static const char* NS = "cardsisos";
static const char* BACKUP_DIR  = "/cardsisos";
static const char* BACKUP_FILE = "/cardsisos/config.txt";

// Versión del esquema: al estrenar el estilo Moderno (v2) se aplica una vez
// a quien venía con el estilo por omisión anterior.
static constexpr uint8_t SCHEMA = 2;

void load() {
    Preferences p;
    if (!p.begin(NS, true)) { s_empty = true; return; }   // primera vez o memoria borrada
    s_empty = !p.isKey("style") && !p.isKey("ssid");
    s_values.brightness = p.getUChar("bright", s_values.brightness);
    s_values.volume     = p.getUChar("volume", s_values.volume);
    s_values.keyClick   = p.getBool("click", s_values.keyClick);
    s_values.uiStyle    = p.getUChar("style", s_values.uiStyle);
    s_values.animations = p.getBool("anim", s_values.animations);
    s_values.wifiMode   = p.getUChar("wmode", s_values.wifiMode);
    p.getString("tzName", s_values.tzName, sizeof(s_values.tzName));
    p.getString("tzPosix", s_values.tzPosix, sizeof(s_values.tzPosix));
    p.getString("ntp", s_values.ntpServer, sizeof(s_values.ntpServer));
    p.getString("ssid", s_values.wifiSsid, sizeof(s_values.wifiSsid));
    p.getString("pass", s_values.wifiPass, sizeof(s_values.wifiPass));
    uint8_t schema = p.getUChar("schema", 1);
    p.end();
    if (schema < 2 && s_values.uiStyle == 0) s_values.uiStyle = 3;   // Carbón por omisión → Moderno
    if (schema < SCHEMA && !s_empty) save();
}

static void saveNvs() {
    Preferences p;
    if (!p.begin(NS, false)) return;
    p.putUChar("bright", s_values.brightness);
    p.putUChar("volume", s_values.volume);
    p.putBool("click", s_values.keyClick);
    p.putUChar("style", s_values.uiStyle);
    p.putBool("anim", s_values.animations);
    p.putUChar("wmode", s_values.wifiMode);
    p.putString("tzName", s_values.tzName);
    p.putString("tzPosix", s_values.tzPosix);
    p.putString("ntp", s_values.ntpServer);
    p.putString("ssid", s_values.wifiSsid);
    p.putString("pass", s_values.wifiPass);
    p.putUChar("schema", SCHEMA);
    p.end();
}

void save() {
    saveNvs();
    backupToSd();
}

Values& get() { return s_values; }
bool wasEmpty() { return s_empty; }

void backupToSd() {
    if (!hal::sdMounted()) return;
    if (!SD.exists(BACKUP_DIR)) SD.mkdir(BACKUP_DIR);
    File f = SD.open(BACKUP_FILE, FILE_WRITE);
    if (!f) return;
    f.printf("# CardSisOs: copia de la configuración (se restaura sola si se borra la memoria)\n");
    f.printf("bright=%u\nvolume=%u\nclick=%u\nstyle=%u\nanim=%u\nwmode=%u\n",
             s_values.brightness, s_values.volume, s_values.keyClick, s_values.uiStyle,
             s_values.animations, s_values.wifiMode);
    f.printf("tzName=%s\ntzPosix=%s\nntp=%s\nssid=%s\npass=%s\n", s_values.tzName, s_values.tzPosix,
             s_values.ntpServer, s_values.wifiSsid, s_values.wifiPass);
    f.close();
}

static void copyStr(char* dst, size_t n, const char* v) { strncpy(dst, v, n - 1); dst[n - 1] = 0; }

bool restoreFromSd() {
    if (!hal::sdMounted() || !SD.exists(BACKUP_FILE)) return false;
    File f = SD.open(BACKUP_FILE, FILE_READ);
    if (!f) return false;
    int found = 0;
    while (f.available()) {
        String line = f.readStringUntil('\n');
        line.trim();
        if (!line.length() || line[0] == '#') continue;
        int eq = line.indexOf('=');
        if (eq <= 0) continue;
        String k = line.substring(0, eq), v = line.substring(eq + 1);
        const char* c = v.c_str();
        int n = atoi(c);
        ++found;
        if      (k == "bright")  s_values.brightness = (uint8_t)n;
        else if (k == "volume")  s_values.volume = (uint8_t)n;
        else if (k == "click")   s_values.keyClick = n != 0;
        else if (k == "style")   s_values.uiStyle = (uint8_t)n;
        else if (k == "anim")    s_values.animations = n != 0;
        else if (k == "wmode")   s_values.wifiMode = (uint8_t)n;
        else if (k == "tzName")  copyStr(s_values.tzName, sizeof(s_values.tzName), c);
        else if (k == "tzPosix") copyStr(s_values.tzPosix, sizeof(s_values.tzPosix), c);
        else if (k == "ntp")     copyStr(s_values.ntpServer, sizeof(s_values.ntpServer), c);
        else if (k == "ssid")    copyStr(s_values.wifiSsid, sizeof(s_values.wifiSsid), c);
        else if (k == "pass")    copyStr(s_values.wifiPass, sizeof(s_values.wifiPass), c);
        else --found;
    }
    f.close();
    if (!found) return false;
    saveNvs();
    s_empty = false;
    return true;
}

}  // namespace settings
