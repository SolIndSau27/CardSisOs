/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/TaskManager/TaskManagerApp.cpp
 *
 * Tab cambia entre "Apps" y "Rendimiento". En Apps: Enter cambia a la app,
 * Fn+Backspace (o X) la cierra ("Finalizar tarea").
 */
#include "TaskManagerApp.h"
#include "apps/AppRegistry.h"
#include "core/Theme.h"
#include "core/WindowManager.h"
#include "core/hal/Hal.h"
#include "core/net/Net.h"
#include "ui/Icons.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>

static constexpr int TAB_H = 12;
static constexpr int ROW_H = 13;

void TaskManagerApp::onOpen() { sample(); }

void TaskManagerApp::sample() {
    uint32_t total = hal::totalHeap();
    uint8_t pct = total ? (uint8_t)(100 - (uint64_t)hal::freeHeap() * 100 / total) : 0;
    if (_n == HIST) { memmove(_heapPct, _heapPct + 1, HIST - 1); memmove(_rssi, _rssi + 1, HIST - 1); --_n; }
    _heapPct[_n] = pct;
    _rssi[_n] = (int8_t)(net::connected() ? net::rssi() : -100);
    ++_n;
}

void TaskManagerApp::onTick(uint32_t now) {
    if (now - _last >= 1000) { _last = now; sample(); requestRedraw(); }
}

void TaskManagerApp::onKey(const KeyEvent& e) {
    requestRedraw();
    if (e.key == Key::Tab || (_tab == 0 && e.navRight()) || (_tab == 1 && e.navLeft())) { _tab ^= 1; return; }
    if (e.key == Key::Esc) { requestClose(); return; }
    if (_tab != 0) return;
    int n = wm::count();
    if (!n) return;
    if (_sel >= n) _sel = n - 1;
    if (e.navUp())        _sel = (_sel - 1 + n) % n;
    else if (e.navDown()) _sel = (_sel + 1) % n;
    else if (e.key == Key::Enter) wm::focus(_sel);
    else if (e.key == Key::Delete || (e.key == Key::Char && tolower((unsigned char)e.ch) == 'x')) {
        if (wm::at(_sel).app == this) requestClose();   // no borrarse a sí misma aquí
        else wm::close(_sel);
    }
}

void TaskManagerApp::onDraw(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    // Pestañas
    const char* tabs[] = {"Apps", "Rendimiento"};
    int x = a.x + 2;
    for (int t = 0; t < 2; ++t) {
        int w = ui::textWidth(tabs[t]) + 12;
        bool on = t == _tab;
        g.fillRoundRect(x, a.y + 1, w, TAB_H + 2, 3, on ? theme::ORANGE : (classic ? theme::GRAY_LIGHT : theme::CHARCOAL_LIGHT));
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(on ? theme::WHITE : theme::windowFgDim());
        ui::drawText(g, tabs[t], x + w / 2, a.y + 1 + TAB_H / 2 + 1);
        x += w + 3;
    }
    g.drawFastHLine(a.x, a.y + TAB_H + 2, a.w, theme::ORANGE);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::windowFgDim());
    ui::drawText(g, "Tab", a.x + a.w - 4, a.y + 7);

    Rect body = a;
    body.y += TAB_H + 4; body.h -= TAB_H + 4;
    if (_tab == 0) drawApps(g, body); else drawPerf(g, body);
}

void TaskManagerApp::drawApps(LovyanGFX& g, const Rect& a) {
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    int n = wm::count();
    if (_sel >= n) _sel = n ? n - 1 : 0;
    int f = wm::focused();
    for (int i = 0; i < n; ++i) {
        const Window& w = wm::at(i);
        int y = a.y + i * ROW_H;
        bool sel = i == _sel;
        if (sel) g.fillRect(a.x, y, a.w, ROW_H, theme::mix(theme::CHARCOAL, theme::ORANGE, 90));
        ui::drawIcon(g, w.info->icon, a.x + 3, y, 12);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(sel ? theme::WHITE : fg);
        ui::drawTextFit(g, w.info->title, a.x + 19, y + ROW_H / 2 + 1, a.w - 100);
        g.setTextDatum(lgfx::textdatum_t::middle_right);
        g.setTextColor(sel ? theme::WHITE : dim);
        ui::drawText(g, i == f ? "Activa" : (w.minimized ? "Minimizada" : "En espera"), a.x + a.w - 4, y + ROW_H / 2 + 1);
    }
    g.setTextDatum(lgfx::textdatum_t::bottom_left);
    g.setTextColor(dim);
    char buf[64];
    snprintf(buf, sizeof(buf), "%d de %d apps  ·  Enter: ir  X: finalizar", n, wm::MAX_WINDOWS);
    ui::drawTextFit(g, buf, a.x + 3, a.y + a.h - 1, a.w - 6);
}

// Gráfica de línea simple con valores 0..100.
static void graph(LovyanGFX& g, int x, int y, int w, int h, const uint8_t* v, int n, uint16_t color, bool classic) {
    g.fillRect(x, y, w, h, classic ? theme::WHITE : theme::BLACK);
    for (int k = 1; k < 4; ++k) g.drawFastHLine(x, y + h * k / 4, w, classic ? theme::GRAY_LIGHT : theme::CHARCOAL_LIGHT);
    g.drawRect(x, y, w, h, theme::GRAY_DARK);
    if (n < 2) return;
    int pts = n < w - 2 ? n : w - 2;
    for (int i = 1; i < pts; ++i) {
        int v0 = v[n - pts + i - 1], v1 = v[n - pts + i];
        int x0 = x + w - 2 - (pts - i), x1 = x0 + 1;
        int y0 = y + h - 2 - v0 * (h - 3) / 100, y1 = y + h - 2 - v1 * (h - 3) / 100;
        g.drawLine(x0, y0, x1, y1, color);
        g.drawFastVLine(x1, y1 + 1, y + h - 2 - y1, theme::mix(classic ? theme::WHITE : theme::BLACK, color, 60));
    }
}

void TaskManagerApp::drawPerf(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    char buf[48];

    // Memoria
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(fg);
    snprintf(buf, sizeof(buf), "Memoria %u%%", _n ? _heapPct[_n - 1] : 0);
    ui::drawText(g, buf, a.x + 3, a.y + 1);
    graph(g, a.x + 3, a.y + 11, 112, 46, _heapPct, _n, theme::ORANGE, classic);

    // Señal WiFi (0..100 a partir de -100..-40 dBm)
    uint8_t sig[HIST];
    for (int i = 0; i < _n; ++i) { int s = (_rssi[i] + 100) * 100 / 60; sig[i] = (uint8_t)(s < 0 ? 0 : s > 100 ? 100 : s); }
    g.setTextColor(fg);
    if (net::connected()) snprintf(buf, sizeof(buf), "WiFi %d dBm", net::rssi());
    else snprintf(buf, sizeof(buf), "WiFi sin conexión");
    ui::drawText(g, buf, a.x + 122, a.y + 1);
    graph(g, a.x + 122, a.y + 11, 114, 46, sig, _n, theme::rgb(0x3A, 0x8D, 0xDE), classic);

    // Datos
    int y = a.y + 61;
    g.setTextColor(dim);
    uint32_t s = millis() / 1000;
    snprintf(buf, sizeof(buf), "Libre %u KB  Mín. %u KB", (unsigned)(hal::freeHeap() / 1024), (unsigned)(hal::minFreeHeap() / 1024));
    ui::drawText(g, buf, a.x + 3, y);
    snprintf(buf, sizeof(buf), "CPU %u MHz  Tareas %u  Activo %uh%02um", (unsigned)getCpuFrequencyMhz(),
             (unsigned)uxTaskGetNumberOfTasks(), (unsigned)(s / 3600), (unsigned)(s / 60 % 60));
    ui::drawTextFit(g, buf, a.x + 3, y + 10, a.w - 6);
    int b = hal::batteryLevel();
    if (b >= 0) snprintf(buf, sizeof(buf), "Batería %d%%  %.2f V%s", b, hal::batteryVoltage(), hal::isCharging() ? "  cargando" : "");
    else snprintf(buf, sizeof(buf), "Batería no disponible");
    ui::drawText(g, buf, a.x + 3, y + 20);
}

App* createTaskManagerApp() { return new TaskManagerApp(); }
