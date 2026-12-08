/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Store/StoreApp.cpp — Tienda de apps Lua.
 *
 *   Catálogo   apps publicadas por Soluciones Saucedo (apps.json de la
 *              última versión en cardsisos-releases)
 *   Instaladas abrir o borrar las apps de /apps en la microSD
 *   Enlace     instalar un .lua desde cualquier dirección http(s)
 *
 * Las apps instaladas aparecen en Inicio › Mis apps.
 */
#include "apps/App.h"
#include "apps/AppRegistry.h"
#include "core/Kernel.h"
#include "core/Theme.h"
#include "core/WindowManager.h"
#include "core/hal/Hal.h"
#include "core/net/Http.h"
#include "core/net/Net.h"
#include "ui/Icons.h"
#include "ui/LineEdit.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <SD.h>
#include <ctype.h>
#include <string.h>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
}

namespace {

constexpr const char* CATALOG_BASE = "https://github.com/SolIndSau27/cardsisos-releases/releases/latest/download/";
constexpr size_t MAX_APP = 48 * 1024;
constexpr int HEAD_H = 15;
constexpr int ROW_H = 22;

enum Tab { T_CATALOG, T_INSTALLED, T_LINK, T_COUNT };
const char* kTabs[T_COUNT] = {"Catálogo", "Instaladas", "Enlace"};

struct CatItem {
    char id[20];
    char title[28];
    char desc[52];
    char file[24];
    char icon[12];
};

class StoreApp : public App {
public:
    ~StoreApp() override { free(_cat); }
    void onOpen() override { loadCatalog(); }
    void onKey(const KeyEvent& e) override;
    void onTick(uint32_t now) override;
    void onDraw(LovyanGFX& g, const Rect& a) override;

private:
    enum class Job : uint8_t { None, Catalog, Install };

    void loadCatalog();
    void install(const char* url, const char* id);
    void finishJob();
    void parseCatalog(const char* js);
    bool isInstalled(const char* id) const;
    void removeApp(int idx);
    void drawTabs(LovyanGFX& g, const Rect& a);
    void drawList(LovyanGFX& g, const Rect& a);
    void drawLink(LovyanGFX& g, const Rect& a);
    void setStatus(const char* s, bool err) { snprintf(_status, sizeof(_status), "%s", s); _statusErr = err; requestRedraw(); }

    int      _tab = T_CATALOG;
    int      _sel = 0, _scroll = 0;
    Job      _job = Job::None;
    char     _jobId[24] = "";
    CatItem* _cat = nullptr;
    int      _catCount = 0;
    char     _status[72] = "";
    bool     _statusErr = false;
    int      _confirmDel = -1;
    LineEdit _url;
    uint32_t _spin = 0;
};

// --- Utilidades JSON mínimas para el formato fijo de apps.json -------------------------
bool jsonStr(const char* obj, const char* end, const char* key, char* out, size_t n) {
    char k[24];
    snprintf(k, sizeof(k), "\"%s\"", key);
    const char* p = strstr(obj, k);
    if (!p || p > end) { out[0] = 0; return false; }
    p = strchr(p + strlen(k), ':');
    if (!p) return false;
    p = strchr(p, '"');
    if (!p || p > end) return false;
    ++p;
    size_t i = 0;
    while (*p && *p != '"' && p < end && i + 1 < n) {
        if (*p == '\\' && p[1]) ++p;
        out[i++] = *p++;
    }
    out[i] = 0;
    return true;
}

bool validId(const char* s) {
    if (!s[0] || strlen(s) > 19) return false;
    for (const char* p = s; *p; ++p)
        if (!(islower((unsigned char)*p) || isdigit((unsigned char)*p) || *p == '_' || *p == '-')) return false;
    return true;
}

void StoreApp::parseCatalog(const char* js) {
    free(_cat);
    _cat = nullptr;
    _catCount = 0;
    int n = 0;
    for (const char* p = js; (p = strchr(p, '{')); ++p) ++n;
    if (!n) return;
    if (n > 40) n = 40;
    _cat = (CatItem*)calloc(n, sizeof(CatItem));
    if (!_cat) return;
    const char* p = js;
    while (_catCount < n && (p = strchr(p, '{'))) {
        const char* end = strchr(p, '}');
        if (!end) break;
        CatItem& c = _cat[_catCount];
        jsonStr(p, end, "id", c.id, sizeof(c.id));
        jsonStr(p, end, "titulo", c.title, sizeof(c.title));
        jsonStr(p, end, "desc", c.desc, sizeof(c.desc));
        jsonStr(p, end, "archivo", c.file, sizeof(c.file));
        jsonStr(p, end, "icono", c.icon, sizeof(c.icon));
        if (validId(c.id) && c.file[0]) ++_catCount;
        p = end + 1;
    }
}

bool StoreApp::isInstalled(const char* id) const {
    for (int i = 0; i < apps::userCount(); ++i)
        if (strcmp(apps::userAt(i).id, id) == 0) return true;
    return false;
}

void StoreApp::loadCatalog() {
    if (_job != Job::None) return;
    if (!net::connected()) { setStatus("Conéctate a WiFi para ver el catálogo", true); return; }
    char url[160];
    snprintf(url, sizeof(url), "%sapps.json", CATALOG_BASE);
    wm::freeMemory(this);
    if (!http::startAsync(url, 12 * 1024)) { setStatus("Hay otra descarga en curso", true); return; }
    _job = Job::Catalog;
    setStatus("Cargando catálogo…", false);
}

void StoreApp::install(const char* url, const char* id) {
    if (_job != Job::None) return;
    if (!hal::sdMounted()) { setStatus("Inserta una microSD para instalar apps", true); return; }
    if (!net::connected()) { setStatus("Conéctate a WiFi para descargar", true); return; }
    wm::freeMemory(this);
    if (!http::startAsync(url, MAX_APP)) { setStatus("Hay otra descarga en curso", true); return; }
    _job = Job::Install;
    snprintf(_jobId, sizeof(_jobId), "%s", id);
    char m[72];
    snprintf(m, sizeof(m), "Descargando %s…", id);
    setStatus(m, false);
}

// Cierra las ventanas de apps de usuario: sus datos cambian al volver a leer /apps.
void closeUserWindows() {
    for (int i = wm::count() - 1; i >= 0; --i)
        if (apps::userPath(wm::at(i).info)) wm::close(i);
}

void StoreApp::finishJob() {
    size_t len = 0;
    char* buf = http::takeResult(&len);
    Job job = _job;
    _job = Job::None;
    if (!buf) {
        char m[72];
        snprintf(m, sizeof(m), "Error: %s", http::resultError());
        setStatus(m, true);
        return;
    }
    if (job == Job::Catalog) {
        parseCatalog(buf);
        free(buf);
        char m[48];
        if (_catCount) snprintf(m, sizeof(m), "%d apps disponibles", _catCount);
        else snprintf(m, sizeof(m), "El catálogo está vacío");
        setStatus(m, !_catCount);
        return;
    }
    // Instalar: revisar que sea Lua válido antes de guardarlo.
    if (len && buf[0] == '<') { free(buf); setStatus("El enlace no es un archivo .lua (parece una página web)", true); return; }
    lua_State* L = luaL_newstate();
    if (L) {
        int r = luaL_loadbuffer(L, buf, len, _jobId);
        if (r != LUA_OK) {
            char m[72];
            snprintf(m, sizeof(m), "No es Lua válido: %s", lua_tostring(L, -1));
            lua_close(L);
            free(buf);
            setStatus(m, true);
            return;
        }
        lua_close(L);
    }
    if (!SD.exists("/apps")) SD.mkdir("/apps");
    char path[48];
    snprintf(path, sizeof(path), "/apps/%s.lua", _jobId);
    closeUserWindows();
    File f = SD.open(path, FILE_WRITE);
    bool ok = f && f.write((const uint8_t*)buf, len) == len;
    if (f) f.close();
    free(buf);
    if (!ok) { setStatus("No se pudo guardar en la microSD", true); return; }
    apps::scanUserApps();
    char m[72];
    snprintf(m, sizeof(m), "Instalada: %s (Inicio › Mis apps)", _jobId);
    setStatus(m, false);
    kernel::notify(m);
    hal::beep(2600, 40);
}

void StoreApp::removeApp(int idx) {
    if (idx < 0 || idx >= apps::userCount()) return;
    char path[48], data[64], id[24];
    snprintf(id, sizeof(id), "%s", apps::userAt(idx).id);
    snprintf(path, sizeof(path), "%s", apps::userPath(&apps::userAt(idx)));
    snprintf(data, sizeof(data), "/apps/datos/%s.txt", id);
    closeUserWindows();
    SD.remove(path);
    if (SD.exists(data)) SD.remove(data);
    apps::scanUserApps();
    char m[48];
    snprintf(m, sizeof(m), "Se borró %s", id);
    setStatus(m, false);
    if (_sel >= apps::userCount()) _sel = apps::userCount() ? apps::userCount() - 1 : 0;
}

void StoreApp::onTick(uint32_t now) {
    if (_job != Job::None) {
        if (http::done()) finishJob();
        else if (now - _spin > 120) { _spin = now; requestRedraw(); }
    }
}

void StoreApp::onKey(const KeyEvent& e) {
    requestRedraw();
    if (e.key == Key::Tab) { _tab = (_tab + 1) % T_COUNT; _sel = _scroll = 0; _confirmDel = -1; return; }

    if (_tab == T_LINK) {
        LineEdit::Result r = _url.onKey(e);
        if (r == LineEdit::Result::Cancel) { requestClose(); return; }
        if (r != LineEdit::Result::Enter) return;
        // Nombre de la app = nombre del archivo del enlace.
        const char* u = _url.text();
        const char* q = strchr(u, '?');
        size_t ulen = q ? (size_t)(q - u) : strlen(u);
        const char* slash = u;
        for (size_t i = 0; i < ulen; ++i) if (u[i] == '/') slash = u + i + 1;
        size_t nlen = u + ulen - slash;
        if (nlen < 5 || strncasecmp(slash + nlen - 4, ".lua", 4) != 0) { setStatus("El enlace debe terminar en .lua", true); return; }
        char id[24];
        size_t k = 0;
        for (size_t i = 0; i < nlen - 4 && k < 19; ++i) {
            char c = (char)tolower((unsigned char)slash[i]);
            id[k++] = (isalnum((unsigned char)c) || c == '-' || c == '_') ? c : '_';
        }
        id[k] = 0;
        char full[LineEdit::CAP];
        snprintf(full, sizeof(full), "%.*s%s", (int)ulen, u, q ? q : "");
        install(full, id);
        return;
    }

    if (e.navBack()) { requestClose(); return; }
    if (e.navLeft())  { _tab = (_tab + T_COUNT - 1) % T_COUNT; _sel = _scroll = 0; _confirmDel = -1; return; }
    if (e.navRight()) { _tab = (_tab + 1) % T_COUNT; _sel = _scroll = 0; _confirmDel = -1; return; }

    int n = _tab == T_CATALOG ? _catCount : apps::userCount();
    if (e.navUp() && n)   { _sel = (_sel - 1 + n) % n; _confirmDel = -1; }
    if (e.navDown() && n) { _sel = (_sel + 1) % n; _confirmDel = -1; }
    if (e.key == Key::Char && (e.ch == 'r' || e.ch == 'R') && _tab == T_CATALOG) { loadCatalog(); return; }

    if (_tab == T_CATALOG && e.key == Key::Enter && n) {
        char url[160];
        snprintf(url, sizeof(url), "%s%s", CATALOG_BASE, _cat[_sel].file);
        install(url, _cat[_sel].id);
    } else if (_tab == T_INSTALLED && n) {
        if (e.key == Key::Enter) kernel::launch(apps::userAt(_sel));
        if (e.key == Key::Delete || (e.key == Key::Char && (e.ch == 'b' || e.ch == 'B'))) {
            if (_confirmDel == _sel) { removeApp(_sel); _confirmDel = -1; }
            else { _confirmDel = _sel; setStatus("Presiona B otra vez para borrar", true); }
        }
    }
    const int visible = 3;
    if (_sel < _scroll) _scroll = _sel;
    if (_sel >= _scroll + visible) _scroll = _sel - visible + 1;
}

void StoreApp::drawTabs(LovyanGFX& g, const Rect& a) {
    int x = a.x + 4;
    for (int t = 0; t < T_COUNT; ++t) {
        int w = ui::textWidth(kTabs[t]) + 12;
        bool on = t == _tab;
        if (on) g.fillRoundRect(x, a.y + 2, w, 12, 6, theme::ORANGE);
        else if (theme::modern()) g.fillRoundRect(x, a.y + 2, w, 12, 6, theme::MD_LAYER);
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(on ? theme::WHITE : theme::windowFgDim());
        ui::drawText(g, kTabs[t], x + w / 2, a.y + 8);
        x += w + 3;
    }
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::windowFgDim());
    ui::drawText(g, "Tab", a.x + a.w - 4, a.y + 8);
}

void StoreApp::drawList(LovyanGFX& g, const Rect& a) {
    const bool cat = _tab == T_CATALOG;
    const int n = cat ? _catCount : apps::userCount();
    int y = a.y + HEAD_H + 2;
    if (!n) {
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(theme::windowFgDim());
        if (cat) ui::drawText(g, _job == Job::Catalog ? "" : "R: cargar el catálogo", a.x + a.w / 2, y + 30);
        else {
            ui::drawText(g, "Aún no tienes apps instaladas", a.x + a.w / 2, y + 24);
            ui::drawText(g, "Instálalas desde Catálogo o Enlace", a.x + a.w / 2, y + 36);
        }
        return;
    }
    for (int r = 0; r < 3 && _scroll + r < n; ++r, y += ROW_H + 1) {
        int i = _scroll + r;
        bool sel = i == _sel;
        if (sel) {
            g.fillRoundRect(a.x + 3, y, a.w - 6, ROW_H, 5, theme::modern() ? theme::MD_LAYER_HI : theme::ORANGE_DARK);
            g.fillRoundRect(a.x + 4, y + 5, 2, ROW_H - 10, 1, theme::ORANGE);
        }
        const char* title; const char* sub; ui::Icon icon = ui::Icon::Script;
        char subBuf[56];
        if (cat) {
            title = _cat[i].title[0] ? _cat[i].title : _cat[i].id;
            sub = _cat[i].desc;
            if (!strcmp(_cat[i].icon, "juego")) icon = ui::Icon::Game;
            else if (!strcmp(_cat[i].icon, "reloj")) icon = ui::Icon::Clock;
            else if (!strcmp(_cat[i].icon, "clima")) icon = ui::Icon::Weather;
        } else {
            const AppInfo& in = apps::userAt(i);
            title = in.title;
            icon = in.icon;
            snprintf(subBuf, sizeof(subBuf), "%s", _confirmDel == i ? "B otra vez: borrar" : "Enter: abrir  ·  B: borrar");
            sub = subBuf;
        }
        ui::drawIcon(g, icon, a.x + 9, y + 1, 20);
        g.setTextDatum(lgfx::textdatum_t::top_left);
        g.setTextColor(theme::windowFg());
        if (sel) g.setTextColor(theme::WHITE);
        ui::drawTextFit(g, title, a.x + 34, y + 3, a.w - 90);
        g.setTextColor(sel ? theme::GRAY_LIGHT : theme::windowFgDim());
        if (_confirmDel == i && !cat) g.setTextColor(theme::ORANGE);
        ui::drawTextFit(g, sub, a.x + 34, y + 12, a.w - 40);
        if (cat) {
            bool inst = isInstalled(_cat[i].id);
            bool busy = _job == Job::Install && !strcmp(_jobId, _cat[i].id);
            const char* tag = busy ? "…" : inst ? "Instalada" : "Instalar";
            int tw = ui::textWidth(tag) + 10;
            int tx = a.x + a.w - tw - 6;
            g.fillRoundRect(tx, y + 2, tw, 10, 5, inst ? theme::GRAY_DARK : theme::ORANGE);
            g.setTextDatum(lgfx::textdatum_t::middle_center);
            g.setTextColor(theme::WHITE);
            ui::drawText(g, tag, tx + tw / 2, y + 7);
        }
    }
    if (n > 3) {
        int trackH = 3 * (ROW_H + 1), th = trackH * 3 / n;
        int ty = a.y + HEAD_H + 2 + (trackH - th) * _scroll / (n - 3);
        g.fillRect(a.x + a.w - 2, ty, 2, th, theme::ORANGE);
    }
}

void StoreApp::drawLink(LovyanGFX& g, const Rect& a) {
    int y = a.y + HEAD_H + 6;
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(theme::windowFg());
    ui::drawText(g, "Enlace de la app (.lua):", a.x + 8, y);
    y += 12;
    g.fillRoundRect(a.x + 6, y, a.w - 12, 16, 4, theme::modern() ? theme::MD_BAR : theme::CHARCOAL_DARK);
    g.drawRoundRect(a.x + 6, y, a.w - 12, 16, 4, theme::ORANGE);
    _url.draw(g, a.x + 10, y + 8, a.w - 20, theme::WHITE, theme::ORANGE, (millis() / 500) % 2 == 0);
    y += 22;
    g.setTextColor(theme::windowFgDim());
    ui::drawText(g, "Enter: descargar e instalar", a.x + 8, y);
    ui::drawText(g, "Ej.: https://…/mi-juego.lua", a.x + 8, y + 10);
}

void StoreApp::onDraw(LovyanGFX& g, const Rect& a) {
    drawTabs(g, a);
    if (_tab == T_LINK) drawLink(g, a);
    else drawList(g, a);

    // Barra de estado abajo
    int sy = a.y + a.h - 11;
    if (_job != Job::None || _status[0]) {
        g.fillRect(a.x, sy - 1, a.w, 12, theme::modern() ? theme::MD_BAR : theme::CHARCOAL_DARK);
        int tx = a.x + 4;
        if (_job != Job::None) {          // indicador giratorio
            int ph = (millis() / 120) % 8;
            for (int k = 0; k < 8; ++k) {
                float ang = k * 0.785f;
                g.fillCircle(a.x + 8 + (int)(4 * cosf(ang)), sy + 5 + (int)(4 * sinf(ang)), k == ph ? 1 : 0,
                             k == ph ? theme::ORANGE : theme::GRAY_DARK);
            }
            tx = a.x + 16;
        }
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(_statusErr ? theme::ORANGE_LIGHT : theme::GRAY_LIGHT);
        ui::drawTextFit(g, _status, tx, sy + 5, a.x + a.w - tx - 4);
    }
}

}  // namespace

App* createStoreApp() { return new StoreApp(); }
