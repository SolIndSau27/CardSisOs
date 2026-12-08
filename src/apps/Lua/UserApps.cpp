/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Lua/UserApps.cpp — Apps Lua instaladas en la microSD.
 *
 * Cada app es un archivo /apps/<id>.lua. Las primeras líneas pueden traer
 * datos para el menú:
 *     -- titulo: Culebrita
 *     -- etiqueta: Culebra
 *     -- icono: juego        (juego, reloj, clima, red, musica, nota, app)
 */
#include "apps/AppRegistry.h"
#include "core/hal/Hal.h"
#include <Arduino.h>
#include <SD.h>
#include <ctype.h>
#include <string.h>

App* createLuaApp(const char* path, const char* id);

namespace {

constexpr int MAX_USER = 20;

struct UserApp {
    AppInfo info;
    char id[24];
    char title[32];
    char label[12];
    char path[48];
};

UserApp s_user[MAX_USER];
int     s_count = 0;

template <int N> App* createSlot() { return createLuaApp(s_user[N].path, s_user[N].id); }

App* (*const kFactories[MAX_USER])() = {
    &createSlot<0>,  &createSlot<1>,  &createSlot<2>,  &createSlot<3>,  &createSlot<4>,
    &createSlot<5>,  &createSlot<6>,  &createSlot<7>,  &createSlot<8>,  &createSlot<9>,
    &createSlot<10>, &createSlot<11>, &createSlot<12>, &createSlot<13>, &createSlot<14>,
    &createSlot<15>, &createSlot<16>, &createSlot<17>, &createSlot<18>, &createSlot<19>,
};

ui::Icon iconFromName(const char* n) {
    if (!strcmp(n, "juego"))  return ui::Icon::Game;
    if (!strcmp(n, "reloj"))  return ui::Icon::Clock;
    if (!strcmp(n, "clima"))  return ui::Icon::Weather;
    if (!strcmp(n, "red"))    return ui::Icon::Network;
    if (!strcmp(n, "musica")) return ui::Icon::Accordion;
    if (!strcmp(n, "nota"))   return ui::Icon::Notepad;
    if (!strcmp(n, "calculadora")) return ui::Icon::Calculator;
    if (!strcmp(n, "sensor")) return ui::Icon::Sensor;
    return ui::Icon::Script;
}

// "-- clave: valor" → copia el valor si la clave coincide.
bool meta(const String& line, const char* key, char* out, size_t n) {
    String l = line;
    l.trim();
    if (!l.startsWith("--")) return false;
    l = l.substring(2);
    l.trim();
    String k = String(key) + ":";
    if (!l.startsWith(k)) return false;
    String v = l.substring(k.length());
    v.trim();
    strncpy(out, v.c_str(), n - 1);
    out[n - 1] = 0;
    return true;
}

}  // namespace

namespace apps {

void scanUserApps() {
    s_count = 0;
    if (!hal::sdMounted()) return;
    if (!SD.exists("/apps")) { SD.mkdir("/apps"); return; }
    File dir = SD.open("/apps");
    if (!dir) return;
    // Se recogen los nombres y se ordenan para que el orden sea estable.
    char names[MAX_USER][24];
    int n = 0;
    for (File f = dir.openNextFile(); f && n < MAX_USER; f = dir.openNextFile()) {
        if (f.isDirectory()) continue;
        const char* nm = f.name();
        const char* slash = strrchr(nm, '/');
        if (slash) nm = slash + 1;
        size_t l = strlen(nm);
        if (l < 5 || l > 23 || strcasecmp(nm + l - 4, ".lua") != 0) continue;
        strncpy(names[n], nm, 23); names[n][23] = 0;
        names[n][l - 4] = 0;                       // sin extensión
        ++n;
    }
    dir.close();
    for (int a = 1; a < n; ++a)
        for (int b = a; b > 0 && strcasecmp(names[b - 1], names[b]) > 0; --b) {
            char t[24]; memcpy(t, names[b], 24); memcpy(names[b], names[b - 1], 24); memcpy(names[b - 1], t, 24);
        }

    for (int i = 0; i < n; ++i) {
        UserApp& u = s_user[s_count];
        snprintf(u.id, sizeof(u.id), "%s", names[i]);
        snprintf(u.path, sizeof(u.path), "/apps/%s.lua", names[i]);
        snprintf(u.title, sizeof(u.title), "%s", names[i]);
        u.title[0] = (char)toupper((unsigned char)u.title[0]);
        snprintf(u.label, sizeof(u.label), "%.9s", u.title);
        char icon[16] = "app";
        bool hasLabel = false;
        File f = SD.open(u.path);
        if (f) {
            for (int k = 0; k < 8 && f.available(); ++k) {
                String line = f.readStringUntil('\n');
                char tmp[32];
                if (meta(line, "titulo", u.title, sizeof(u.title))) continue;
                if (meta(line, "etiqueta", tmp, sizeof(tmp))) { snprintf(u.label, sizeof(u.label), "%.9s", tmp); hasLabel = true; continue; }
                meta(line, "icono", icon, sizeof(icon));
            }
            f.close();
        }
        if (!hasLabel) snprintf(u.label, sizeof(u.label), "%.9s", u.title);
        u.info = AppInfo{u.id, u.title, u.label, iconFromName(icon), AppCategory::User, false, kFactories[s_count]};
        ++s_count;
    }
}

int userCount() { return s_count; }
const AppInfo& userAt(int i) { return s_user[i].info; }

const char* userPath(const AppInfo* info) {
    for (int i = 0; i < s_count; ++i) if (&s_user[i].info == info) return s_user[i].path;
    return nullptr;
}

}  // namespace apps
