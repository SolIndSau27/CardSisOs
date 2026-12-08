/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Settings/SettingsApp.cpp
 *
 * Página principal: ↑ ↓ elige, ← → cambia valores, Enter entra.
 * Esc (o Backspace) regresa a la página anterior o cierra la app.
 */
#include "SettingsApp.h"
#include "core/WindowManager.h"
#include "core/Kernel.h"
#include "core/Settings.h"
#include "core/Theme.h"
#include "core/Version.h"
#include "core/hal/Hal.h"
#include "core/net/Net.h"
#include "core/net/Updater.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <stdio.h>
#include <string.h>

static constexpr int ROW_H  = 12;
static constexpr int HEAD_H = 12;
static bool s_openUpdates = false;

void SettingsApp::openUpdatesNext() { s_openUpdates = true; }

enum MainItem { M_WIFI, M_UPDATE, M_STYLE, M_ANIM, M_BRIGHT, M_VOLUME, M_CLICK, M_DIAG, M_COUNT };
static constexpr int MAIN_VISIBLE = 7;
static int s_mainScroll = 0;

static const char* styleName(uint8_t s) {
    switch (s) { case 0: return "Carbón"; case 1: return "Naranja"; case 2: return "Clásico"; default: return "Moderno"; }
}

void SettingsApp::onOpen() {
    if (s_openUpdates) {
        s_openUpdates = false;
        _page = Page::Update;
        _sel = 0;
    }
}

// --- Teclado ------------------------------------------------------------------------

void SettingsApp::onKey(const KeyEvent& e) {
    switch (_page) {
        case Page::Main:     keyMain(e); break;
        case Page::Wifi:     keyWifi(e); break;
        case Page::Password: keyPassword(e); break;
        case Page::Update:   keyUpdate(e); break;
        case Page::Diag:     if (e.navBack() || e.key == Key::Enter) { _page = Page::Main; _sel = M_DIAG; } break;
    }
    requestRedraw();
}

void SettingsApp::keyMain(const KeyEvent& e) {
    auto& cfg = settings::get();
    if (e.navBack()) { requestClose(); return; }
    if (e.navUp())   { _sel = (_sel - 1 + M_COUNT) % M_COUNT; return; }
    if (e.navDown()) { _sel = (_sel + 1) % M_COUNT; return; }

    int dir = e.navRight() ? 1 : e.navLeft() ? -1 : (e.key == Key::Enter ? 1 : 0);
    if (!dir) return;

    switch (_sel) {
        case M_WIFI:
            if (e.key == Key::Enter) { _page = Page::Wifi; _sel = 0; _scroll = 0; _netCount = 0; net::startScan(); _scanWas = true; }
            return;
        case M_UPDATE:
            if (e.key == Key::Enter) {
                _page = Page::Update;
                auto st = updater::state();
                if (st == updater::State::Idle || st == updater::State::Error || st == updater::State::UpToDate)
                    { freeForUpdate(); updater::checkAsync(); }
            }
            return;
        case M_STYLE:
            cfg.uiStyle = (uint8_t)((cfg.uiStyle + theme::STYLE_COUNT + dir) % theme::STYLE_COUNT);
            theme::style() = (theme::Style)cfg.uiStyle;
            break;
        case M_BRIGHT: {
            int v = cfg.brightness + dir * 32;
            v = v < 16 ? 16 : v > 255 ? 255 : v;
            cfg.brightness = (uint8_t)v;
            hal::setBrightness(cfg.brightness);
            break;
        }
        case M_VOLUME: {
            int v = cfg.volume + dir * 32;
            v = v < 0 ? 0 : v > 255 ? 255 : v;
            cfg.volume = (uint8_t)v;
            hal::setVolume(cfg.volume);
            hal::beep(2000, 30);
            break;
        }
        case M_CLICK:
            cfg.keyClick = !cfg.keyClick;
            break;
        case M_ANIM:
            cfg.animations = !cfg.animations;
            break;
        case M_DIAG:
            if (e.key == Key::Enter) _page = Page::Diag;
            return;
    }
    settings::save();
}

void SettingsApp::keyWifi(const KeyEvent& e) {
    if (e.navBack()) { _page = Page::Main; _sel = M_WIFI; return; }
    if (e.key == Key::Char && (e.ch == 'r' || e.ch == 'R')) { _netCount = 0; net::startScan(); _scanWas = true; return; }
    // filas: redes, "Otra red (oculta)…" y, si hay red guardada, "Olvidar"
    const bool hasSaved = net::ssid()[0] != 0;
    const int rows = _netCount + 1 + (hasSaved ? 1 : 0);
    if (e.navUp())   _sel = (_sel - 1 + rows) % rows;
    if (e.navDown()) _sel = (_sel + 1) % rows;
    if (e.key == Key::Enter) {
        if (hasSaved && _sel == rows - 1) {
            net::disconnect();
            settings::get().wifiSsid[0] = 0;
            settings::get().wifiPass[0] = 0;
            settings::save();
            _sel = 0;
            return;
        }
        if (_sel == _netCount) {               // escribir el nombre a mano
            _ssid[0] = 0; _pass[0] = 0;
            _editSsid = true; _showPass = true;
            _page = Page::Password;
            return;
        }
        strncpy(_ssid, _nets[_sel], sizeof(_ssid));
        _pass[0] = 0;
        if (_netOpen[_sel]) {
            net::connect(_ssid, "");
            _page = Page::Main; _sel = M_WIFI;
        } else {
            // Si es la red guardada, se propone la contraseña ya conocida.
            if (strcmp(_ssid, net::ssid()) == 0) strncpy(_pass, settings::get().wifiPass, sizeof(_pass));
            _showPass = true;                  // visible por omisión; Tab la oculta
            _editSsid = false;
            _page = Page::Password;
        }
    }
    const int visible = _netCount ? 7 : 6;
    if (_sel < _scroll) _scroll = _sel;
    if (_sel >= _scroll + visible) _scroll = _sel - visible + 1;
}

void SettingsApp::keyPassword(const KeyEvent& e) {
    if (e.key == Key::Esc) { _editSsid = false; _page = Page::Wifi; return; }
    if (_editSsid) {
        size_t n = strlen(_ssid);
        if (e.key == Key::Enter && n) {
            _editSsid = false;
            if (strcmp(_ssid, net::ssid()) == 0) strncpy(_pass, settings::get().wifiPass, sizeof(_pass));
            return;
        }
        if (e.key == Key::Backspace) { if (n) _ssid[n - 1] = 0; return; }
        if (e.key == Key::Char && n + 1 < sizeof(_ssid)) { _ssid[n] = e.ch; _ssid[n + 1] = 0; }
        return;
    }
    size_t l = strlen(_pass);
    if (e.key == Key::Enter) {
        net::connect(_ssid, _pass);
        _page = Page::Main;
        _sel = M_WIFI;
        return;
    }
    if (e.key == Key::Tab) { _showPass = !_showPass; return; }
    if (e.key == Key::Backspace) { if (l) _pass[l - 1] = 0; return; }
    if (e.key == Key::Char && l + 1 < sizeof(_pass)) { _pass[l] = e.ch; _pass[l + 1] = 0; }
}

// La conexión segura necesita ~45 KB libres: se cierran las demás apps
// (salvo las que tienen trabajo sin guardar) antes de buscar o instalar.
void SettingsApp::freeForUpdate() {
    int n = wm::freeMemory(this);
    if (n) {
        char m[56];
        snprintf(m, sizeof(m), "Se cerraron %d apps para liberar memoria", n);
        kernel::notify(m);
    }
}

void SettingsApp::keyUpdate(const KeyEvent& e) {
    if (e.navBack()) { _page = Page::Main; _sel = M_UPDATE; return; }
    if (e.key != Key::Enter) return;
    switch (updater::state()) {
        case updater::State::Available:     freeForUpdate(); updater::installAsync(); break;
        case updater::State::ReadyToReboot: hal::reboot(); break;
        case updater::State::Checking:
        case updater::State::Downloading:   break;
        default:                            freeForUpdate(); updater::checkAsync(); break;
    }
}

// --- Tick: redibujar cuando cambian la red o la descarga ------------------------

void SettingsApp::onTick(uint32_t now) {
    uint8_t ns = (uint8_t)net::state(), us = (uint8_t)updater::state();
    int pr = updater::progress();
    if (ns != _lastNet || us != _lastUpd || pr != _lastProg) {
        _lastNet = ns; _lastUpd = us; _lastProg = pr;
        requestRedraw();
    }
    if (_scanWas && !net::scanning()) {
        _scanWas = false;
        int n = net::scanCount();
        _netCount = 0;
        // Ordenar por señal (la más fuerte primero) para que una red cercana,
        // como el hotspot del teléfono, no quede fuera del límite ni enterrada.
        bool used[64] = {};
        const int total = n < 64 ? n : 64;
        while (_netCount < MAX_NETS) {
            int best = -1;
            for (int i = 0; i < total; ++i) {
                if (used[i]) continue;
                if (best < 0 || net::scanRssi(i) > net::scanRssi(best)) best = i;
            }
            if (best < 0) break;
            used[best] = true;
            const char* s = net::scanSsid(best);
            if (!s[0]) continue;                       // redes ocultas
            bool dup = false;                          // el mismo nombre en varios AP
            for (int k = 0; k < _netCount; ++k) if (strcmp(_nets[k], s) == 0) dup = true;
            if (dup) continue;
            strncpy(_nets[_netCount], s, 32); _nets[_netCount][32] = 0;
            _netRssi[_netCount] = (int8_t)net::scanRssi(best);
            _netOpen[_netCount] = net::scanOpen(best);
            ++_netCount;
        }
        requestRedraw();
    }
    if (_page == Page::Password && now - _lastBlink > 500) { _lastBlink = now; requestRedraw(); }
    if (_page == Page::Diag && net::logCount() != _lastLogCount) { _lastLogCount = net::logCount(); requestRedraw(); }
    if (_page == Page::Diag && now - _lastBlink > 1000) { _lastBlink = now; requestRedraw(); }
}

// --- Dibujo ----------------------------------------------------------------------------

void SettingsApp::onDraw(LovyanGFX& g, const Rect& a) {
    switch (_page) {
        case Page::Main:     drawMain(g, a); break;
        case Page::Wifi:     drawWifi(g, a); break;
        case Page::Password: drawPassword(g, a); break;
        case Page::Update:   drawUpdate(g, a); break;
        case Page::Diag:     drawDiag(g, a); break;
    }
}

void SettingsApp::drawHeader(LovyanGFX& g, const Rect& a, const char* title, const char* hint) {
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, title, a.x + 4, a.y + HEAD_H / 2 + 1);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::windowFgDim());
    ui::drawText(g, hint, a.x + a.w - 4, a.y + HEAD_H / 2 + 1);
    g.drawFastHLine(a.x + 4, a.y + HEAD_H, a.w - 8, theme::windowFgDim());
}

static void drawRow(LovyanGFX& g, const Rect& a, int y, bool sel, const char* label, const char* value) {
    if (sel && theme::modern()) {
        g.fillRoundRect(a.x + 3, y, a.w - 8, ROW_H, 4, theme::MD_LAYER_HI);
        g.fillRoundRect(a.x + 4, y + 3, 2, ROW_H - 6, 1, theme::ORANGE);
    } else if (sel) {
        g.fillRect(a.x + 2, y, a.w - 4, ROW_H, theme::ORANGE_DARK);
        g.fillRect(a.x + 2, y, 2, ROW_H, theme::ORANGE);
    }
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(sel ? theme::WHITE : theme::windowFg());
    ui::drawTextFit(g, label, a.x + 8, y + ROW_H / 2 + 1, a.w / 2);
    if (value) {
        // El valor usa todo el espacio que deja la etiqueta.
        int labelW = ui::textWidth(label);
        if (labelW > a.w / 2) labelW = a.w / 2;
        g.setTextDatum(lgfx::textdatum_t::middle_right);
        g.setTextColor(sel ? theme::WHITE : theme::windowFgDim());
        ui::drawTextFit(g, value, a.x + a.w - 6, y + ROW_H / 2 + 1, a.w - 8 - labelW - 12);
    }
}

// Barra de nivel de 8 segmentos alineada a la derecha de la fila.
static void drawLevel(LovyanGFX& g, const Rect& a, int y, bool sel, uint8_t v) {
    int filled = (v + 16) / 32;   // 0..8
    int x = a.x + a.w - 8 - 8 * 6;
    for (int i = 0; i < 8; ++i) {
        uint16_t c = i < filled ? (sel ? theme::WHITE : theme::ORANGE) : theme::windowFgDim();
        if (i < filled) g.fillRect(x + i * 6, y + 3, 5, ROW_H - 6, c);
        else            g.drawRect(x + i * 6, y + 3, 5, ROW_H - 6, c);
    }
}

void SettingsApp::drawMain(LovyanGFX& g, const Rect& a) {
    const auto& cfg = settings::get();
    drawHeader(g, a, "Configuración", "Enter / \x1b \x1a");   // ← → en CP437
    char v[40];
    int y = a.y + HEAD_H + 3;
    if (_sel < s_mainScroll) s_mainScroll = _sel;
    if (_sel >= s_mainScroll + MAIN_VISIBLE) s_mainScroll = _sel - MAIN_VISIBLE + 1;
    if (M_COUNT > MAIN_VISIBLE) {                 // barra de desplazamiento
        int trackH = MAIN_VISIBLE * (ROW_H + 1);
        int th = trackH * MAIN_VISIBLE / M_COUNT;
        int ty = y + (trackH - th) * s_mainScroll / (M_COUNT - MAIN_VISIBLE);
        g.fillRect(a.x + a.w - 2, ty, 2, th, theme::ORANGE);
    }
    for (int i = s_mainScroll; i < M_COUNT && i < s_mainScroll + MAIN_VISIBLE; ++i, y += ROW_H + 1) {
        bool sel = i == _sel;
        switch (i) {
            case M_WIFI:
                switch (net::state()) {
                    case net::State::Connected:  snprintf(v, sizeof(v), "%s", net::ssid()); break;
                    case net::State::Connecting: snprintf(v, sizeof(v), "Conectando…"); break;
                    case net::State::Failed:     snprintf(v, sizeof(v), "%s", net::failReason()); break;
                    default:                     snprintf(v, sizeof(v), "Apagado"); break;
                }
                drawRow(g, a, y, sel, "WiFi", v);
                break;
            case M_UPDATE: {
                auto st = updater::state();
                if (st == updater::State::Available) snprintf(v, sizeof(v), "¡%s disponible!", updater::latestVersion());
                else snprintf(v, sizeof(v), "v%s", CARDSISOS_VERSION);
                drawRow(g, a, y, sel, "Actualizaciones", v);
                break;
            }
            case M_STYLE:  drawRow(g, a, y, sel, "Estilo", styleName(cfg.uiStyle)); break;
            case M_BRIGHT:
                drawRow(g, a, y, sel, "Brillo", nullptr);
                drawLevel(g, a, y, sel, cfg.brightness);
                break;
            case M_VOLUME:
                drawRow(g, a, y, sel, "Volumen", cfg.volume ? nullptr : "Silencio");
                if (cfg.volume) drawLevel(g, a, y, sel, cfg.volume);
                break;
            case M_CLICK:  drawRow(g, a, y, sel, "Sonido de teclas", cfg.keyClick ? "Sí" : "No"); break;
            case M_ANIM:   drawRow(g, a, y, sel, "Animaciones", cfg.animations ? "Sí" : "No"); break;
            case M_DIAG:   drawRow(g, a, y, sel, "Diagnóstico WiFi", nullptr); break;
        }
    }
}

void SettingsApp::drawWifi(LovyanGFX& g, const Rect& a) {
    drawHeader(g, a, "Redes WiFi", "R: buscar  Esc");
    int y = a.y + HEAD_H + 3;
    if (net::scanning() || _scanWas) {
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(theme::windowFgDim());
        ui::drawText(g, "Buscando redes…", a.x + a.w / 2, a.y + a.h / 2);
        return;
    }
    const bool hasSaved = net::ssid()[0] != 0;
    const int rows = _netCount + 1 + (hasSaved ? 1 : 0);
    int visible = 7;
    if (_netCount == 0) {                    // aviso arriba; "Otra red" sigue disponible
        g.setTextDatum(lgfx::textdatum_t::top_left);
        g.setTextColor(net::scanError() ? theme::ORANGE : theme::windowFgDim());
        char msg[48];
        if (net::scanError()) snprintf(msg, sizeof(msg), "Error al buscar (%d)  R: reintentar", net::scanError());
        else snprintf(msg, sizeof(msg), "No se encontraron redes  R: buscar");
        ui::drawTextFit(g, msg, a.x + 6, y, a.w - 12);
        y += ROW_H + 1;
        visible = 6;
    }
    for (int r = 0; r < visible && _scroll + r < rows; ++r, y += ROW_H + 1) {
        int i = _scroll + r;
        bool sel = i == _sel;
        if (i < _netCount) {
            char v[24];
            int q = _netRssi[i] > -55 ? 4 : _netRssi[i] > -67 ? 3 : _netRssi[i] > -78 ? 2 : 1;
            bool cur = net::connected() && strcmp(_nets[i], net::ssid()) == 0;
            snprintf(v, sizeof(v), "%s%s %d/4", cur ? "conectada " : "", _netOpen[i] ? "abierta" : "", q);
            drawRow(g, a, y, sel, _nets[i], v);
        } else if (i == _netCount) {
            drawRow(g, a, y, sel, "Otra red (escribir nombre)…", nullptr);
        } else {
            char label[48];
            snprintf(label, sizeof(label), "Olvidar \"%s\"", net::ssid());
            drawRow(g, a, y, sel, label, nullptr);
        }
    }
}

void SettingsApp::drawPassword(LovyanGFX& g, const Rect& a) {
    if (_editSsid) {
        drawHeader(g, a, "Otra red", "Esc");
        g.setTextDatum(lgfx::textdatum_t::top_left);
        g.setTextColor(theme::windowFg());
        ui::drawText(g, "Nombre exacto de la red:", a.x + 8, a.y + HEAD_H + 8);
        int fy = a.y + HEAD_H + 24;
        g.fillRect(a.x + 8, fy, a.w - 16, 16, theme::style() == theme::Style::Clasico ? theme::WHITE : theme::CHARCOAL_DARK);
        g.drawRect(a.x + 8, fy, a.w - 16, 16, theme::ORANGE);
        char withCursor[40];
        snprintf(withCursor, sizeof(withCursor), "%s%s", _ssid, (millis() / 500) % 2 == 0 ? "_" : "");
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(theme::style() == theme::Style::Clasico ? theme::BLACK : theme::WHITE);
        ui::drawTextFit(g, withCursor, a.x + 12, fy + 9, a.w - 24);
        g.setTextDatum(lgfx::textdatum_t::top_left);
        g.setTextColor(theme::windowFgDim());
        ui::drawText(g, "Enter: siguiente (contraseña)", a.x + 8, fy + 24);
        ui::drawText(g, "Para redes ocultas o que no salen", a.x + 8, fy + 36);
        return;
    }
    drawHeader(g, a, "Contraseña", _showPass ? "Tab: ocultar  Esc" : "Tab: ver  Esc");
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(theme::windowFg());
    char line[48];
    snprintf(line, sizeof(line), "Red: %s", _ssid);
    ui::drawTextFit(g, line, a.x + 8, a.y + HEAD_H + 8, a.w - 16);

    int fy = a.y + HEAD_H + 24;
    g.fillRect(a.x + 8, fy, a.w - 16, 16, theme::style() == theme::Style::Clasico ? theme::WHITE : theme::CHARCOAL_DARK);
    g.drawRect(a.x + 8, fy, a.w - 16, 16, theme::ORANGE);
    char shown[70];
    size_t l = strlen(_pass);
    if (_showPass) snprintf(shown, sizeof(shown), "%s", _pass);
    else { size_t i = 0; for (; i < l && i < sizeof(shown) - 1; ++i) shown[i] = '*'; shown[i] = 0; }
    // mostrar el final si es más largo que el campo
    int maxCols = (a.w - 24) / 6 - 1;
    const char* tail = (int)strlen(shown) > maxCols ? shown + strlen(shown) - maxCols : shown;
    bool cursor = (millis() / 500) % 2 == 0;
    char withCursor[72];
    snprintf(withCursor, sizeof(withCursor), "%s%s", tail, cursor ? "_" : "");
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::style() == theme::Style::Clasico ? theme::BLACK : theme::WHITE);
    g.drawString(withCursor, a.x + 12, fy + 9);

    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(theme::windowFgDim());
    ui::drawText(g, "Enter: conectar", a.x + 8, fy + 24);
}

void SettingsApp::drawUpdate(LovyanGFX& g, const Rect& a) {
    drawHeader(g, a, "Actualizaciones", "Esc");
    char line[64];
    int x = a.x + 8, y = a.y + HEAD_H + 8;
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(theme::windowFg());
    snprintf(line, sizeof(line), "Versión instalada: %s", CARDSISOS_VERSION);
    ui::drawText(g, line, x, y);
    y += 14;

    const char* action = nullptr;
    uint16_t col = theme::windowFg();
    switch (updater::state()) {
        case updater::State::Idle:
            snprintf(line, sizeof(line), "%s", net::connected() ? "Sin revisar" : "Conecta el WiFi primero");
            action = "Enter: buscar";
            break;
        case updater::State::Checking:
            snprintf(line, sizeof(line), "Buscando…");
            break;
        case updater::State::UpToDate:
            snprintf(line, sizeof(line), "Tienes la versión más reciente");
            col = theme::OK_GREEN;
            action = "Enter: buscar de nuevo";
            break;
        case updater::State::Available:
            snprintf(line, sizeof(line), "Nueva versión: %s", updater::latestVersion());
            col = theme::ORANGE;
            action = "Enter: descargar e instalar";
            break;
        case updater::State::Downloading:
            snprintf(line, sizeof(line), "Descargando… %d%%", updater::progress());
            break;
        case updater::State::ReadyToReboot:
            snprintf(line, sizeof(line), "Instalada la versión %s", updater::latestVersion());
            col = theme::OK_GREEN;
            action = "Enter: reiniciar ahora";
            break;
        case updater::State::Error:
            snprintf(line, sizeof(line), "Error: %s", updater::error());
            col = theme::ERR_RED;
            action = "Enter: reintentar";
            break;
    }
    g.setTextColor(col);
    ui::drawTextFit(g, line, x, y, a.w - 16);
    y += 14;

    if (updater::state() == updater::State::Available && updater::notes()[0]) {
        g.setTextColor(theme::windowFgDim());
        ui::drawTextFit(g, updater::notes(), x, y, a.w - 16);
        y += 12;
    }
    if (updater::state() == updater::State::Downloading) {
        int bw = a.w - 16, p = updater::progress();
        g.drawRect(x, y, bw, 10, theme::windowFgDim());
        g.fillRect(x + 1, y + 1, (bw - 2) * p / 100, 8, theme::ORANGE);
        y += 14;
        g.setTextColor(theme::windowFgDim());
        ui::drawText(g, "No apagues el equipo", x, y);
    }
    if (action) {
        g.setTextDatum(lgfx::textdatum_t::bottom_left);
        g.setTextColor(theme::ORANGE);
        ui::drawText(g, action, x, a.y + a.h - 4);
    }
}

void SettingsApp::drawDiag(LovyanGFX& g, const Rect& a) {
    char hdr[40];
    snprintf(hdr, sizeof(hdr), "%s", net::state() == net::State::Connected ? "Conectado" :
             net::state() == net::State::Connecting ? "Conectando…" :
             net::state() == net::State::Failed ? net::failReason() : "Apagado");
    drawHeader(g, a, "Diagnóstico", hdr);
    g.setTextDatum(lgfx::textdatum_t::top_left);
    int n = net::logCount();
    int y = a.y + HEAD_H + 3;
    if (n == 0) {
        g.setTextColor(theme::windowFgDim());
        ui::drawText(g, "Sin eventos todavía", a.x + 4, y);
        return;
    }
    char line[44];
    for (int i = 0; i < n; ++i, y += 9) {
        net::logGet(i, line, sizeof(line));
        g.setTextColor(i == n - 1 ? theme::windowFg() : theme::windowFgDim());
        ui::drawTextFit(g, line, a.x + 2, y, a.w - 4);
    }
}
