/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Settings.cpp — Lectura/escritura de configuración con Preferences.
 */
#include "Settings.h"
#include <Preferences.h>

namespace settings {

static Values s_values;
static const char* NS = "cardsisos";

void load() {
    Preferences p;
    if (!p.begin(NS, true)) return;          // primera vez: valores por omisión
    s_values.brightness = p.getUChar("bright", s_values.brightness);
    s_values.volume     = p.getUChar("volume", s_values.volume);
    s_values.keyClick   = p.getBool("click", s_values.keyClick);
    s_values.uiStyle    = p.getUChar("style", s_values.uiStyle);
    s_values.wifiMode   = p.getUChar("wmode", s_values.wifiMode);
    p.getString("tzName", s_values.tzName, sizeof(s_values.tzName));
    p.getString("tzPosix", s_values.tzPosix, sizeof(s_values.tzPosix));
    p.getString("ntp", s_values.ntpServer, sizeof(s_values.ntpServer));
    p.getString("ssid", s_values.wifiSsid, sizeof(s_values.wifiSsid));
    p.getString("pass", s_values.wifiPass, sizeof(s_values.wifiPass));
    p.end();
}

void save() {
    Preferences p;
    if (!p.begin(NS, false)) return;
    p.putUChar("bright", s_values.brightness);
    p.putUChar("volume", s_values.volume);
    p.putBool("click", s_values.keyClick);
    p.putUChar("style", s_values.uiStyle);
    p.putUChar("wmode", s_values.wifiMode);
    p.putString("tzName", s_values.tzName);
    p.putString("tzPosix", s_values.tzPosix);
    p.putString("ntp", s_values.ntpServer);
    p.putString("ssid", s_values.wifiSsid);
    p.putString("pass", s_values.wifiPass);
    p.end();
}

Values& get() { return s_values; }

}  // namespace settings
