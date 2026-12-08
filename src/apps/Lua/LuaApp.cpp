/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Lua/LuaApp.cpp — Ejecuta una app escrita en Lua 5.4 desde la microSD.
 *
 * La app define funciones que el sistema llama:
 *     function init() end            -- al abrir (opcional)
 *     function draw() end            -- dibujar (cuando hace falta)
 *     function key(k, ch) end        -- tecla: "up" "down" "left" "right"
 *                                    -- "enter" "esc" "bs" "del" "tab" o el carácter
 *     function tick(ms) return true end   -- ~20 veces/seg.; true = redibujar
 *
 * Funciones disponibles (ver docs/apps-lua.md):
 *     gfx.clear gfx.pixel gfx.line gfx.rect gfx.fill gfx.rrect gfx.frrect
 *     gfx.circle gfx.fcircle gfx.tri gfx.ftri gfx.text gfx.textw gfx.rgb
 *     gfx.w gfx.h y colores gfx.NEGRO gfx.BLANCO gfx.NARANJA …
 *     sys.millis sys.redraw sys.exit sys.beep sys.notify sys.battery
 *     sys.wifi sys.time   data.save data.load   http.get
 *
 * Seguridad: sin acceso a io, os, package ni debug; la memoria y el tiempo
 * de cada llamada tienen límite para que una app no congele el sistema.
 */
#include "apps/App.h"
#include "core/Clock.h"
#include "core/Kernel.h"
#include "core/Theme.h"
#include "core/WindowManager.h"
#include "core/hal/Hal.h"
#include "core/net/Http.h"
#include "core/net/Net.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <SD.h>
#include <stdlib.h>
#include <string.h>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

namespace {

constexpr size_t   MAX_SCRIPT   = 48 * 1024;
constexpr size_t   MEM_LIMIT    = 96 * 1024;    // memoria máxima de la app
constexpr uint32_t MIN_SYS_HEAP = 30 * 1024;    // lo que siempre queda para el sistema
constexpr uint32_t CALL_MS      = 400;          // tiempo máximo por llamada
constexpr uint32_t INIT_MS      = 3000;

class LuaApp;
LuaApp*     s_cur = nullptr;      // app que está ejecutando código
LovyanGFX*  s_g = nullptr;        // válido sólo dentro de draw()
Rect        s_area;
uint32_t    s_deadline = 0;

class LuaApp : public App {
public:
    LuaApp(const char* path, const char* id) {
        strncpy(_path, path, sizeof(_path) - 1);
        strncpy(_id, id, sizeof(_id) - 1);
    }

    void onOpen() override;
    void onClose() override { if (_lua) lua_close(_lua); _lua = nullptr; }
    void onKey(const KeyEvent& e) override;
    void onTick(uint32_t now) override;
    void onDraw(LovyanGFX& g, const Rect& a) override;

    size_t used = 0;              // bytes reservados por Lua
    bool   wantRedraw = false;
    bool   wantExit = false;
    const char* id() const { return _id; }

private:
    bool call(const char* fn, int nargs, int nres, uint32_t ms);
    void fail(const char* msg);
    void drawError(LovyanGFX& g, const Rect& a);

    lua_State* _lua = nullptr;
    char _path[48] = "";
    char _id[24] = "";
    char _err[200] = "";
    bool _failed = false;
    bool _hasTick = false;
};

// --- Memoria con límite -----------------------------------------------------------
void* luaAlloc(void* ud, void* ptr, size_t osize, size_t nsize) {
    LuaApp* app = (LuaApp*)ud;
    if (!ptr) osize = 0;
    if (nsize == 0) { free(ptr); app->used -= osize; return nullptr; }
    if (nsize > osize) {
        size_t grow = nsize - osize;
        if (app->used + grow > MEM_LIMIT || hal::freeHeap() < MIN_SYS_HEAP + grow) return nullptr;
    }
    void* p = realloc(ptr, nsize);
    if (p) app->used = app->used - osize + nsize;
    return p;
}

// Corta bucles infinitos: revisa el reloj cada 2000 instrucciones.
void luaHook(lua_State* L, lua_Debug*) {
    if ((int32_t)(millis() - s_deadline) > 0) luaL_error(L, "la app tardó demasiado (¿bucle sin fin?)");
}

// --- gfx ---------------------------------------------------------------------------
int col(lua_State* L, int i) { return (int)luaL_optinteger(L, i, theme::WHITE); }
int PX(lua_State* L, int i) { return s_area.x + (int)luaL_checknumber(L, i); }
int PY(lua_State* L, int i) { return s_area.y + (int)luaL_checknumber(L, i); }
int NUM(lua_State* L, int i) { return (int)luaL_checknumber(L, i); }

#define NEED_G if (!s_g) return 0

int g_clear(lua_State* L)  { NEED_G; s_g->fillRect(s_area.x, s_area.y, s_area.w, s_area.h, (uint16_t)luaL_optinteger(L, 1, theme::windowBg())); return 0; }
int g_pixel(lua_State* L)  { NEED_G; s_g->drawPixel(PX(L, 1), PY(L, 2), col(L, 3)); return 0; }
int g_line(lua_State* L)   { NEED_G; s_g->drawLine(PX(L, 1), PY(L, 2), PX(L, 3), PY(L, 4), col(L, 5)); return 0; }
int g_rect(lua_State* L)   { NEED_G; s_g->drawRect(PX(L, 1), PY(L, 2), NUM(L, 3), NUM(L, 4), col(L, 5)); return 0; }
int g_fill(lua_State* L)   { NEED_G; s_g->fillRect(PX(L, 1), PY(L, 2), NUM(L, 3), NUM(L, 4), col(L, 5)); return 0; }
int g_rrect(lua_State* L)  { NEED_G; s_g->drawRoundRect(PX(L, 1), PY(L, 2), NUM(L, 3), NUM(L, 4), NUM(L, 5), col(L, 6)); return 0; }
int g_frrect(lua_State* L) { NEED_G; s_g->fillRoundRect(PX(L, 1), PY(L, 2), NUM(L, 3), NUM(L, 4), NUM(L, 5), col(L, 6)); return 0; }
int g_circle(lua_State* L) { NEED_G; s_g->drawCircle(PX(L, 1), PY(L, 2), NUM(L, 3), col(L, 4)); return 0; }
int g_fcircle(lua_State* L){ NEED_G; s_g->fillCircle(PX(L, 1), PY(L, 2), NUM(L, 3), col(L, 4)); return 0; }
int g_tri(lua_State* L)    { NEED_G; s_g->drawTriangle(PX(L, 1), PY(L, 2), PX(L, 3), PY(L, 4), PX(L, 5), PY(L, 6), col(L, 7)); return 0; }
int g_ftri(lua_State* L)   { NEED_G; s_g->fillTriangle(PX(L, 1), PY(L, 2), PX(L, 3), PY(L, 4), PX(L, 5), PY(L, 6), col(L, 7)); return 0; }
int g_text(lua_State* L) {
    NEED_G;
    const char* s = luaL_checkstring(L, 1);
    const char* al = luaL_optstring(L, 5, "l");
    s_g->setTextDatum(al[0] == 'c' ? lgfx::textdatum_t::top_center : al[0] == 'r' ? lgfx::textdatum_t::top_right
                                                                               : lgfx::textdatum_t::top_left);
    s_g->setTextColor(col(L, 4));
    int sz = (int)luaL_optinteger(L, 6, 1);
    s_g->setTextSize(sz < 1 ? 1 : sz > 4 ? 4 : sz);
    ui::drawText(*s_g, s, PX(L, 2), PY(L, 3));
    s_g->setTextSize(1);
    return 0;
}
int g_textw(lua_State* L) {
    int sz = (int)luaL_optinteger(L, 2, 1);
    lua_pushinteger(L, ui::textWidth(luaL_checkstring(L, 1)) * (sz < 1 ? 1 : sz));
    return 1;
}
int g_rgb(lua_State* L) {
    lua_pushinteger(L, theme::rgb((uint8_t)NUM(L, 1), (uint8_t)NUM(L, 2), (uint8_t)NUM(L, 3)));
    return 1;
}

// --- sys -----------------------------------------------------------------------------
int s_millis(lua_State* L) { lua_pushinteger(L, millis()); return 1; }
int s_redraw(lua_State*)   { if (s_cur) s_cur->wantRedraw = true; return 0; }
int s_exit(lua_State*)     { if (s_cur) s_cur->wantExit = true; return 0; }
int s_beep(lua_State* L)   { hal::beep((uint16_t)luaL_optinteger(L, 1, 2000), (uint16_t)luaL_optinteger(L, 2, 40)); return 0; }
int s_notify(lua_State* L) { kernel::notify(luaL_checkstring(L, 1)); return 0; }
int s_battery(lua_State* L){ lua_pushinteger(L, hal::batteryLevel()); return 1; }
int s_wifi(lua_State* L)   { lua_pushboolean(L, net::connected()); return 1; }
int s_time(lua_State* L)   { char b[8]; sysclock::formatHHMM(b, sizeof(b)); lua_pushstring(L, b); return 1; }

// --- data (un archivo por app en /apps/datos) -----------------------------------------
void dataPath(char* out, size_t n) { snprintf(out, n, "/apps/datos/%s.txt", s_cur ? s_cur->id() : "x"); }
int d_save(lua_State* L) {
    size_t len;
    const char* s = luaL_checklstring(L, 1, &len);
    if (len > 16 * 1024) return luaL_error(L, "data.save: máximo 16 KB");
    if (!hal::sdMounted()) { lua_pushboolean(L, 0); return 1; }
    if (!SD.exists("/apps/datos")) SD.mkdir("/apps/datos");
    char p[64]; dataPath(p, sizeof(p));
    File f = SD.open(p, FILE_WRITE);
    bool ok = f && f.write((const uint8_t*)s, len) == len;
    if (f) f.close();
    lua_pushboolean(L, ok);
    return 1;
}
int d_load(lua_State* L) {
    char p[64]; dataPath(p, sizeof(p));
    if (!hal::sdMounted() || !SD.exists(p)) { lua_pushnil(L); return 1; }
    File f = SD.open(p);
    if (!f) { lua_pushnil(L); return 1; }
    size_t n = f.size();
    if (n > 16 * 1024) n = 16 * 1024;
    luaL_Buffer b;
    char* dst = luaL_buffinitsize(L, &b, n);
    n = f.read((uint8_t*)dst, n);
    f.close();
    luaL_pushresultsize(&b, n);
    return 1;
}

// --- http ------------------------------------------------------------------------------
int h_get(lua_State* L) {
    const char* url = luaL_checkstring(L, 1);
    constexpr size_t MAX = 12 * 1024;
    char* buf = (char*)malloc(MAX);
    if (!buf) { lua_pushnil(L); lua_pushstring(L, "sin memoria"); return 2; }
    char err[64];
    size_t len = 0;
    s_deadline = millis() + 20000;                // la red puede tardar
    int code = http::get(url, buf, MAX, &len, err, sizeof(err));
    s_deadline = millis() + CALL_MS;
    if (code != 200) { free(buf); lua_pushnil(L); lua_pushstring(L, err); return 2; }
    lua_pushlstring(L, buf, len);
    free(buf);
    return 1;
}

void reg(lua_State* L, const char* lib, const luaL_Reg* fns) {
    lua_newtable(L);
    luaL_setfuncs(L, fns, 0);
    lua_setglobal(L, lib);
}

void setColor(lua_State* L, const char* name, uint16_t c) {
    lua_pushinteger(L, c);
    lua_setfield(L, -2, name);
}

// --- LuaApp ----------------------------------------------------------------------------
void LuaApp::fail(const char* msg) {
    _failed = true;
    snprintf(_err, sizeof(_err), "%s", msg);
    requestRedraw();
}

bool LuaApp::call(const char* fn, int nargs, int nres, uint32_t ms) {
    if (!_lua) return false;
    if (_failed) { lua_pop(_lua, nargs); return false; }
    lua_getglobal(_lua, fn);
    if (!lua_isfunction(_lua, -1)) { lua_pop(_lua, 1 + nargs); return false; }
    if (nargs) lua_insert(_lua, -1 - nargs);
    LuaApp* prev = s_cur;
    s_cur = this;
    s_deadline = millis() + ms;
    int r = lua_pcall(_lua, nargs, nres, 0);
    s_cur = prev;
    if (r != LUA_OK) {
        const char* m = lua_tostring(_lua, -1);
        fail(r == LUA_ERRMEM ? "La app se quedó sin memoria" : m ? m : "error");
        lua_pop(_lua, 1);
        return false;
    }
    return true;
}

void LuaApp::onOpen() {
    if (!hal::sdMounted()) { fail("No hay microSD"); return; }
    File f = SD.open(_path);
    if (!f) { fail("No se encontró la app en la microSD"); return; }
    size_t n = f.size();
    if (n > MAX_SCRIPT) { f.close(); fail("La app es muy grande (máx. 48 KB)"); return; }
    char* src = (char*)malloc(n + 1);
    if (!src) { f.close(); fail("Sin memoria para cargar la app"); return; }
    n = f.read((uint8_t*)src, n);
    src[n] = 0;
    f.close();

    _lua = lua_newstate(luaAlloc, this);
    if (!_lua) { free(src); fail("Sin memoria para Lua"); return; }
    // Bibliotecas seguras (sin io, os, package ni debug)
    const luaL_Reg libs[] = {
        {LUA_GNAME, luaopen_base}, {LUA_TABLIBNAME, luaopen_table}, {LUA_STRLIBNAME, luaopen_string},
        {LUA_MATHLIBNAME, luaopen_math}, {LUA_UTF8LIBNAME, luaopen_utf8}, {LUA_COLIBNAME, luaopen_coroutine},
    };
    for (const auto& l : libs) { luaL_requiref(_lua, l.name, l.func, 1); lua_pop(_lua, 1); }
    lua_pushnil(_lua); lua_setglobal(_lua, "dofile");
    lua_pushnil(_lua); lua_setglobal(_lua, "loadfile");

    static const luaL_Reg gfx[] = {
        {"clear", g_clear}, {"pixel", g_pixel}, {"line", g_line}, {"rect", g_rect}, {"fill", g_fill},
        {"rrect", g_rrect}, {"frrect", g_frrect}, {"circle", g_circle}, {"fcircle", g_fcircle},
        {"tri", g_tri}, {"ftri", g_ftri}, {"text", g_text}, {"textw", g_textw}, {"rgb", g_rgb}, {nullptr, nullptr}};
    reg(_lua, "gfx", gfx);
    lua_getglobal(_lua, "gfx");
    setColor(_lua, "NEGRO", theme::BLACK);   setColor(_lua, "BLACK", theme::BLACK);
    setColor(_lua, "BLANCO", theme::WHITE);  setColor(_lua, "WHITE", theme::WHITE);
    setColor(_lua, "NARANJA", theme::ORANGE); setColor(_lua, "ORANGE", theme::ORANGE);
    setColor(_lua, "GRIS", theme::GRAY);     setColor(_lua, "GRAY", theme::GRAY);
    setColor(_lua, "GRIS_OSCURO", theme::GRAY_DARK);
    setColor(_lua, "ROJO", theme::ERR_RED);  setColor(_lua, "RED", theme::ERR_RED);
    setColor(_lua, "VERDE", theme::OK_GREEN); setColor(_lua, "GREEN", theme::OK_GREEN);
    setColor(_lua, "AMARILLO", theme::WARN_YELLOW); setColor(_lua, "YELLOW", theme::WARN_YELLOW);
    setColor(_lua, "AZUL", theme::rgb(0x3A, 0x8D, 0xDE)); setColor(_lua, "BLUE", theme::rgb(0x3A, 0x8D, 0xDE));
    setColor(_lua, "FONDO", theme::windowBg()); setColor(_lua, "BG", theme::windowBg());
    setColor(_lua, "TEXTO", theme::windowFg()); setColor(_lua, "FG", theme::windowFg());
    setColor(_lua, "PANEL", theme::modern() ? theme::MD_LAYER : theme::CHARCOAL);
    Rect ca = wm::clientArea();
    lua_pushinteger(_lua, ca.w); lua_setfield(_lua, -2, "w");
    lua_pushinteger(_lua, ca.h); lua_setfield(_lua, -2, "h");
    lua_pop(_lua, 1);

    static const luaL_Reg sys[] = {
        {"millis", s_millis}, {"redraw", s_redraw}, {"exit", s_exit}, {"beep", s_beep}, {"notify", s_notify},
        {"battery", s_battery}, {"wifi", s_wifi}, {"time", s_time}, {nullptr, nullptr}};
    reg(_lua, "sys", sys);
    static const luaL_Reg data[] = {{"save", d_save}, {"load", d_load}, {nullptr, nullptr}};
    reg(_lua, "data", data);
    static const luaL_Reg httpl[] = {{"get", h_get}, {nullptr, nullptr}};
    reg(_lua, "http", httpl);

    lua_sethook(_lua, luaHook, LUA_MASKCOUNT, 2000);

    char chunk[32];
    snprintf(chunk, sizeof(chunk), "@%s.lua", _id);
    int r = luaL_loadbuffer(_lua, src, n, chunk);
    free(src);
    if (r != LUA_OK) { fail(lua_tostring(_lua, -1)); lua_pop(_lua, 1); return; }
    s_cur = this;
    s_deadline = millis() + INIT_MS;
    r = lua_pcall(_lua, 0, 0, 0);
    s_cur = nullptr;
    if (r != LUA_OK) { fail(r == LUA_ERRMEM ? "La app se quedó sin memoria" : lua_tostring(_lua, -1)); lua_pop(_lua, 1); return; }
    lua_getglobal(_lua, "tick");
    _hasTick = lua_isfunction(_lua, -1);
    lua_pop(_lua, 1);
    call("init", 0, 0, INIT_MS);
    requestRedraw();
}

void LuaApp::onKey(const KeyEvent& e) {
    if (_failed) { if (e.navBack() || e.key == Key::Enter) requestClose(); return; }
    const char* k = nullptr;
    char ch[2] = {0, 0};
    switch (e.key) {
        case Key::Enter: k = "enter"; break;
        case Key::Esc: k = "esc"; break;
        case Key::Backspace: k = "bs"; break;
        case Key::Delete: k = "del"; break;
        case Key::Tab: k = "tab"; break;
        case Key::Up: k = "up"; break;
        case Key::Down: k = "down"; break;
        case Key::Left: k = "left"; break;
        case Key::Right: k = "right"; break;
        case Key::Char:
            ch[0] = e.ch;
            k = e.navUp() ? "up" : e.navDown() ? "down" : e.navLeft() ? "left" : e.navRight() ? "right" : ch;
            break;
        default: return;
    }
    lua_pushstring(_lua, k);
    lua_pushstring(_lua, ch);
    if (!call("key", 2, 0, CALL_MS) && !_failed && e.key == Key::Esc) requestClose();   // sin key(): Esc sale
    requestRedraw();
    if (wantExit) requestClose();
}

void LuaApp::onTick(uint32_t now) {
    if (!_failed && _hasTick) {
        lua_pushinteger(_lua, now);
        if (call("tick", 1, 1, CALL_MS)) {
            if (lua_toboolean(_lua, -1)) wantRedraw = true;
            lua_pop(_lua, 1);
        }
    }
    if (wantRedraw) { wantRedraw = false; requestRedraw(); }
    if (wantExit) requestClose();
}

void LuaApp::onDraw(LovyanGFX& g, const Rect& a) {
    if (_failed) { drawError(g, a); return; }
    s_g = &g;
    s_area = a;
    g.setTextSize(1);
    call("draw", 0, 0, CALL_MS);
    s_g = nullptr;
    if (_failed) drawError(g, a);
}

void LuaApp::drawError(LovyanGFX& g, const Rect& a) {
    g.fillRect(a.x, a.y, a.w, a.h, theme::windowBg());
    g.fillRoundRect(a.x + 6, a.y + 6, a.w - 12, a.h - 12, 6, theme::modern() ? theme::MD_LAYER : theme::CHARCOAL);
    g.fillCircle(a.x + 20, a.y + 20, 7, theme::ERR_RED);
    g.setTextDatum(lgfx::textdatum_t::middle_center);
    g.setTextColor(theme::WHITE);
    ui::drawText(g, "!", a.x + 20, a.y + 21);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    ui::drawText(g, "La app tuvo un error", a.x + 32, a.y + 21);
    g.setTextColor(theme::GRAY_LIGHT);
    g.setTextDatum(lgfx::textdatum_t::top_left);
    // Mensaje en varias líneas de ~36 caracteres
    const int cols = (a.w - 24) / 6;
    int len = (int)strlen(_err), y = a.y + 34;
    for (int i = 0; i < len && y < a.y + a.h - 22; i += cols, y += 10) {
        char line[48];
        snprintf(line, sizeof(line), "%.*s", cols, _err + i);
        ui::drawText(g, line, a.x + 12, y);
    }
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, "Esc: cerrar", a.x + 12, a.y + a.h - 20);
}

}  // namespace

App* createLuaApp(const char* path, const char* id) { return new LuaApp(path, id); }
