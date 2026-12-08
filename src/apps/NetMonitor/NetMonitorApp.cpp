/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/NetMonitor/NetMonitorApp.cpp
 *
 * Tab / Shift+Tab cambian de pestaña. Esc cierra.
 *  Redes:     lista por intensidad; Enter = detalles; R = buscar de nuevo
 *  Canales:   ocupación de los canales 1-13 (como un analizador WiFi)
 *  Señal:     intensidad de la red conectada en el tiempo y datos de la conexión
 *  Ping:      escribe un equipo o dominio y Enter (de nuevo Enter = detener)
 *  Equipos:   Enter busca los equipos conectados a tu red; P revisa qué
 *             puertos (servicios) tiene abiertos el equipo elegido
 *  Velocidad: Enter mide la velocidad de descarga
 *  Audit:     resumen de seguridad: WiFi débil cerca y puertos del módem
 */
#include "NetMonitorApp.h"
#include "core/Theme.h"
#include "core/net/Net.h"
#include "core/net/NetTools.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

App* createNetMonitorApp() { return new NetMonitorApp(); }

static constexpr int TAB_H = 12;
static const char* const kTabs[] = {"Redes", "Canal", "Señal", "Ping", "Equip", "Vel", "Audit"};
static constexpr uint16_t C_BLUE  = theme::rgb(0x3A, 0x8D, 0xDE);
static constexpr uint16_t C_GREEN = theme::rgb(0x4C, 0xC0, 0x5A);
static const uint16_t kHue[] = {
    theme::rgb(0xF2, 0x6B, 0x1D), theme::rgb(0x3A, 0x8D, 0xDE), theme::rgb(0x4C, 0xC0, 0x5A),
    theme::rgb(0xE0, 0x3A, 0x3A), theme::rgb(0xB0, 0x6A, 0xF0), theme::rgb(0xF2, 0xC2, 0x1D),
    theme::rgb(0x2A, 0xC8, 0xC0), theme::rgb(0xF0, 0x80, 0xB0),
};

static int quality(int rssi) { int q = 2 * (rssi + 100); return q < 0 ? 0 : q > 100 ? 100 : q; }

static void bars(LovyanGFX& g, int x, int y, int rssi, uint16_t on, uint16_t off) {
    int lv = rssi > -55 ? 4 : rssi > -67 ? 3 : rssi > -75 ? 2 : rssi > -85 ? 1 : 0;
    for (int b = 0; b < 4; ++b) g.fillRect(x + b * 3, y + 6 - b * 2, 2, 2 + b * 2, b < lv ? on : off);
}

void NetMonitorApp::onOpen() {
    char gw[20]; net::gatewayString(gw, sizeof(gw));
    _host.set(net::connected() ? gw : "google.com");
    net::startScan();
    _scanPending = true;
    _lastScan = millis();
}

void NetMonitorApp::onClose() { nettools::stopAll(); }

void NetMonitorApp::collectScan() {
    int n = net::scanCount();
    _apN = 0;
    for (int i = 0; i < n && _apN < MAX_AP; ++i) {
        Ap& a = _ap[_apN++];
        snprintf(a.ssid, sizeof(a.ssid), "%s", net::scanSsid(i));
        if (!a.ssid[0]) snprintf(a.ssid, sizeof(a.ssid), "(oculta)");
        net::scanBssid(i, a.bssid, sizeof(a.bssid));
        a.rssi = (int8_t)net::scanRssi(i);
        a.ch = (uint8_t)net::scanChannel(i);
        a.auth = net::scanAuth(i);
    }
    // Orden por intensidad.
    for (int i = 1; i < _apN; ++i) {
        Ap v = _ap[i]; int j = i - 1;
        while (j >= 0 && _ap[j].rssi < v.rssi) { _ap[j + 1] = _ap[j]; --j; }
        _ap[j + 1] = v;
    }
    if (_sel >= _apN) _sel = _apN ? _apN - 1 : 0;
}

void NetMonitorApp::onTick(uint32_t now) {
    if (_scanPending && !net::scanning()) { _scanPending = false; collectScan(); requestRedraw(); }
    // Volver a buscar redes cada 15 s en las pestañas que las usan.
    if (!_scanPending && (_tab == T_NETS || _tab == T_CHAN) && !_detail && now - _lastScan > 15000) {
        _lastScan = now; net::startScan(); _scanPending = true; requestRedraw();
    }
    if (now - _lastSig >= 500) {
        _lastSig = now;
        if (_sigN == SIG_N) { memmove(_sig, _sig + 1, SIG_N - 1); --_sigN; }
        _sig[_sigN++] = (int8_t)(net::connected() ? net::rssi() : -100);
        if (_tab == T_SIGNAL || _tab == T_PING) requestRedraw();
    }
    if (_tab == T_DEVICES && (nettools::sweeping() || nettools::portScanning())) requestRedraw();
    bool sp = nettools::speedState() == nettools::SpeedState::Running;
    if (sp || _speedWasRunning) requestRedraw();
    if (_speedWasRunning && !sp && nettools::speedState() == nettools::SpeedState::Done) {
        if (_speedN == 5) { memmove(_speedHist, _speedHist + 1, sizeof(float) * 4); --_speedN; }
        _speedHist[_speedN++] = nettools::speedMbps();
    }
    _speedWasRunning = sp;
    if (_tab == T_PING && now - _blink > 500) { _blink = now; requestRedraw(); }
}

void NetMonitorApp::onKey(const KeyEvent& e) {
    requestRedraw();
    if (e.key == Key::Tab) {
        _tab = (_tab + (e.has(mods::Shift) ? T_COUNT - 1 : 1)) % T_COUNT;
        _detail = false;
        return;
    }
    if (e.key == Key::Esc) {
        if (_detail) { _detail = false; return; }
        if (_portView) { _portView = false; return; }
        requestClose();
        return;
    }
    switch (_tab) {
    case T_NETS:
        if (_detail) { if (e.navBack() || e.key == Key::Enter) _detail = false; return; }
        if (e.navUp() && _apN)   _sel = (_sel - 1 + _apN) % _apN;
        else if (e.navDown() && _apN) _sel = (_sel + 1) % _apN;
        else if (e.key == Key::Enter && _apN) _detail = true;
        else if (e.key == Key::Char && tolower((unsigned char)e.ch) == 'r' && !_scanPending) { net::startScan(); _scanPending = true; _lastScan = millis(); }
        break;
    case T_CHAN:
        if (e.key == Key::Char && tolower((unsigned char)e.ch) == 'r' && !_scanPending) { net::startScan(); _scanPending = true; _lastScan = millis(); }
        break;
    case T_PING: {
        if (nettools::ping().running) {
            if (e.key == Key::Enter || e.navBack()) nettools::pingStop();
            return;
        }
        LineEdit::Result r = _host.onKey(e);
        if (r == LineEdit::Result::Enter && _host.length()) nettools::pingStart(_host.text());
        break;
    }
    case T_DEVICES: {
        int n = nettools::deviceCount();
        if (_portView) { if (e.navBack() || e.key == Key::Enter) _portView = false; return; }
        if (e.key == Key::Char && tolower((unsigned char)e.ch) == 'p' && n && !nettools::sweeping()) {
            if (nettools::portScanStart(nettools::device(_devSel).ip) || nettools::portScanIp() == nettools::device(_devSel).ip) _portView = true;
            return;
        }
        if (e.key == Key::Enter) { if (nettools::sweeping()) nettools::sweepStop(); else { nettools::sweepStart(); _devSel = _devScroll = 0; } }
        else if (e.navUp() && n)   _devSel = (_devSel - 1 + n) % n;
        else if (e.navDown() && n) _devSel = (_devSel + 1) % n;
        break;
    }
    case T_SPEED:
        if (e.key == Key::Enter) nettools::speedStart();
        break;
    default: break;
    }
}

// --- Dibujo ------------------------------------------------------------------

void NetMonitorApp::onDraw(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    int x = a.x + 1;
    for (int t = 0; t < T_COUNT; ++t) {
        int w = ui::textWidth(kTabs[t]) + 4;
        bool on = t == _tab;
        g.fillRoundRect(x, a.y + 1, w, TAB_H + 2, 3, on ? theme::ORANGE : (classic ? theme::GRAY_LIGHT : theme::CHARCOAL_LIGHT));
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(on ? theme::WHITE : theme::windowFgDim());
        ui::drawText(g, kTabs[t], x + w / 2, a.y + 1 + TAB_H / 2 + 1);
        x += w + 1;
    }
    g.drawFastHLine(a.x, a.y + TAB_H + 2, a.w, theme::ORANGE);
    Rect b = a;
    b.y += TAB_H + 4; b.h -= TAB_H + 4;
    switch (_tab) {
        case T_NETS:    drawNets(g, b); break;
        case T_CHAN:    drawChannels(g, b); break;
        case T_SIGNAL:  drawSignal(g, b); break;
        case T_PING:    drawPing(g, b); break;
        case T_DEVICES: if (_portView) drawPorts(g, b); else drawDevices(g, b); break;
        case T_SPEED:   drawSpeed(g, b); break;
        case T_AUDIT:   drawAudit(g, b); break;
    }
}

void NetMonitorApp::notConnected(LovyanGFX& g, const Rect& a) {
    g.setTextDatum(lgfx::textdatum_t::middle_center);
    g.setTextColor(theme::windowFg());
    ui::drawText(g, "Sin conexión WiFi", a.x + a.w / 2, a.y + a.h / 2 - 6);
    g.setTextColor(theme::windowFgDim());
    ui::drawText(g, "Conéctate en Configuración › WiFi", a.x + a.w / 2, a.y + a.h / 2 + 6);
}

void NetMonitorApp::drawNets(LovyanGFX& g, const Rect& a) {
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    if (_detail && _sel < _apN) {
        const Ap& p = _ap[_sel];
        char buf[48];
        g.setTextColor(theme::ORANGE);
        ui::drawTextFit(g, p.ssid, a.x + 4, a.y + 6, a.w - 8);
        g.setTextColor(fg);
        const char* lbl[] = {"Señal", "Calidad", "Canal", "Banda", "Seguridad", "BSSID (MAC)"};
        for (int i = 0; i < 6; ++i) {
            int y = a.y + 19 + i * 11;
            g.setTextColor(dim); ui::drawText(g, lbl[i], a.x + 4, y);
            g.setTextColor(fg);
            switch (i) {
                case 0: snprintf(buf, sizeof(buf), "%d dBm", p.rssi); break;
                case 1: snprintf(buf, sizeof(buf), "%d%%", quality(p.rssi)); break;
                case 2: snprintf(buf, sizeof(buf), "%u", p.ch); break;
                case 3: snprintf(buf, sizeof(buf), "%s", p.ch <= 14 ? "2.4 GHz" : "5 GHz"); break;
                case 4: snprintf(buf, sizeof(buf), "%s", p.auth); break;
                default: snprintf(buf, sizeof(buf), "%s", p.bssid); break;
            }
            ui::drawText(g, buf, a.x + 80, y);
        }
        return;
    }
    if (_apN == 0) {
        g.setTextColor(dim);
        ui::drawText(g, _scanPending ? "Buscando redes..." : "No se encontraron redes (R)", a.x + 6, a.y + 10);
        return;
    }
    const int rowH = 11, visible = (a.h - 10) / rowH;
    if (_sel < _scroll) _scroll = _sel;
    if (_sel >= _scroll + visible) _scroll = _sel - visible + 1;
    const char* cur = net::connected() ? net::ssid() : "";
    for (int r = 0; r < visible && _scroll + r < _apN; ++r) {
        int i = _scroll + r;
        const Ap& p = _ap[i];
        int y = a.y + r * rowH;
        bool sel = i == _sel;
        if (sel) g.fillRect(a.x, y, a.w, rowH, theme::mix(theme::CHARCOAL, theme::ORANGE, 90));
        bars(g, a.x + 3, y + 2, p.rssi, sel ? theme::WHITE : theme::ORANGE, theme::GRAY_DARK);
        bool mine = !strcmp(p.ssid, cur);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(sel ? theme::WHITE : (mine ? C_GREEN : fg));
        ui::drawTextFit(g, p.ssid, a.x + 17, y + rowH / 2 + 1, a.w - 17 - 92);
        char buf[24];
        snprintf(buf, sizeof(buf), "%2u %-5.5s %4d", p.ch, p.auth, p.rssi);
        g.setTextDatum(lgfx::textdatum_t::middle_right);
        g.setTextColor(sel ? theme::WHITE : dim);
        ui::drawText(g, buf, a.x + a.w - 3, y + rowH / 2 + 1);
    }
    g.setTextDatum(lgfx::textdatum_t::bottom_left);
    g.setTextColor(dim);
    char foot[48];
    snprintf(foot, sizeof(foot), "%d redes%s · Enter detalles · R buscar", _apN, _scanPending ? " (buscando)" : "");
    ui::drawTextFit(g, foot, a.x + 3, a.y + a.h, a.w - 6);
}

void NetMonitorApp::drawChannels(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    const int gx = a.x + 18, gy = a.y + 2, gw = a.w - 24, gh = a.h - 14;
    g.fillRect(gx, gy, gw, gh, classic ? theme::WHITE : theme::BLACK);
    // Eje de dBm: -30 arriba, -100 abajo.
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::windowFgDim());
    for (int d = -40; d >= -90; d -= 25) {
        int y = gy + (-30 - d) * gh / 70;
        g.drawFastHLine(gx, y, gw, classic ? theme::GRAY_LIGHT : theme::CHARCOAL_LIGHT);
        char s[6]; snprintf(s, sizeof(s), "%d", d); ui::drawText(g, s, gx - 1, y);
    }
    // 13 canales + medio canal de margen a cada lado.
    auto chX = [&](float ch) { return gx + (int)((ch + 1.0f) * gw / 16.0f); };
    g.setTextDatum(lgfx::textdatum_t::top_center);
    for (int c = 1; c <= 13; ++c) {
        char s[4]; snprintf(s, sizeof(s), "%d", c);
        g.setTextColor(c == 1 || c == 6 || c == 11 ? theme::ORANGE : theme::windowFgDim());
        ui::drawText(g, s, chX((float)c), gy + gh + 2);
    }
    // Cada red es un "monte" de ±2 canales de ancho con la altura de su señal.
    const char* cur = net::connected() ? net::ssid() : "";
    for (int i = _apN - 1; i >= 0; --i) {
        const Ap& p = _ap[i];
        if (p.ch < 1 || p.ch > 14) continue;
        uint16_t col = !strcmp(p.ssid, cur) ? C_GREEN : kHue[i % 8];
        int top = gy + (-30 - p.rssi) * gh / 70;
        if (top < gy) top = gy;
        int x0 = chX(p.ch - 2.0f), x1 = chX(p.ch + 2.0f), xm = chX((float)p.ch);
        int prevX = x0, prevY = gy + gh - 1;
        for (int xx = x0; xx <= x1; ++xx) {
            float t = (float)(xx - xm) / (float)(x1 - xm);
            int y = gy + gh - 1 - (int)((gy + gh - 1 - top) * (1.0f - t * t));
            g.drawLine(prevX, prevY, xx, y, col);
            prevX = xx; prevY = y;
        }
        if (i < 6) {
            g.setTextDatum(lgfx::textdatum_t::bottom_center);
            g.setTextColor(col);
            char s[10]; snprintf(s, sizeof(s), "%.8s", p.ssid);
            ui::drawText(g, s, xm, top - 1 < gy + 8 ? gy + 8 : top - 1);
        }
    }
    g.drawRect(gx, gy, gw, gh, theme::GRAY_DARK);
}

void NetMonitorApp::drawSignal(LovyanGFX& g, const Rect& a) {
    if (!net::connected()) { notConnected(g, a); return; }
    const bool classic = theme::style() == theme::Style::Clasico;
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    const int gx = a.x + 3, gy = a.y + 2, gw = 112, gh = a.h - 4;
    g.fillRect(gx, gy, gw, gh, classic ? theme::WHITE : theme::BLACK);
    g.drawRect(gx, gy, gw, gh, theme::GRAY_DARK);
    int mn = 0, mx = -127; long sum = 0;
    for (int i = 0; i < _sigN; ++i) { mn = _sig[i] < mn ? _sig[i] : mn; mx = _sig[i] > mx ? _sig[i] : mx; sum += _sig[i]; }
    for (int i = 1; i < _sigN && i < gw - 2; ++i) {
        int k = _sigN - i;
        int y0 = gy + gh - 2 - quality(_sig[k - 1]) * (gh - 3) / 100;
        int y1 = gy + gh - 2 - quality(_sig[k]) * (gh - 3) / 100;
        int x1 = gx + gw - 2 - i;
        g.drawLine(x1, y0, x1 + 1, y1, C_BLUE);
        g.drawFastVLine(x1 + 1, y1 + 1, gy + gh - 2 - y1, theme::mix(classic ? theme::WHITE : theme::BLACK, C_BLUE, 60));
    }
    int r = net::rssi();
    char buf[40];
    int x = a.x + 120, y = a.y + 2;
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(theme::ORANGE);
    g.setTextSize(2);
    snprintf(buf, sizeof(buf), "%d", r); ui::drawText(g, buf, x, y);
    g.setTextSize(1);
    g.setTextColor(dim);
    ui::drawText(g, "dBm", x + ui::textWidth(buf) * 2 + 3, y + 7);
    g.setTextColor(fg);
    snprintf(buf, sizeof(buf), "Calidad %d%%", quality(r)); ui::drawText(g, buf, x, y + 19);
    g.setTextColor(dim);
    if (_sigN) { snprintf(buf, sizeof(buf), "mín %d máx %d", mn, mx); ui::drawText(g, buf, x, y + 29); }
    g.setTextColor(fg);
    ui::drawTextFit(g, net::ssid(), x, y + 42, a.x + a.w - x - 2);
    char ip[20], gw2[20]; net::ipString(ip, sizeof(ip)); net::gatewayString(gw2, sizeof(gw2));
    g.setTextColor(dim);
    snprintf(buf, sizeof(buf), "Canal %d", net::channel()); ui::drawText(g, buf, x, y + 52);
    snprintf(buf, sizeof(buf), "IP %s", ip); ui::drawTextFit(g, buf, x, y + 62, a.x + a.w - x - 2);
    snprintf(buf, sizeof(buf), "Módem %s", gw2); ui::drawTextFit(g, buf, x, y + 72, a.x + a.w - x - 2);
}

void NetMonitorApp::drawPing(LovyanGFX& g, const Rect& a) {
    if (!net::connected()) { notConnected(g, a); return; }
    const bool classic = theme::style() == theme::Style::Clasico;
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    const nettools::PingStats& p = nettools::ping();
    // Campo del equipo a probar
    g.fillRoundRect(a.x + 3, a.y + 1, a.w - 6, 14, 3, classic ? theme::WHITE : theme::CHARCOAL_DARK);
    g.drawRoundRect(a.x + 3, a.y + 1, a.w - 6, 14, 3, p.running ? theme::GRAY_DARK : theme::ORANGE);
    _host.draw(g, a.x + 7, a.y + 8, a.w - 70, classic ? theme::BLACK : theme::WHITE, theme::ORANGE, !p.running && (millis() / 500) % 2);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, p.running ? "Enter: parar" : "Enter: ping", a.x + a.w - 7, a.y + 8);

    // Gráfica de tiempos
    int16_t h[110];
    int n = nettools::pingHistory(h, 110);
    const int gx = a.x + 3, gy = a.y + 19, gw = 112, gh = a.h - 21;
    g.fillRect(gx, gy, gw, gh, classic ? theme::WHITE : theme::BLACK);
    g.drawRect(gx, gy, gw, gh, theme::GRAY_DARK);
    int top = 50;
    for (int i = 0; i < n; ++i) while (h[i] > top) top *= 2;
    for (int i = 0; i < n && i < gw - 2; ++i) {
        int v = h[n - 1 - i];
        int x = gx + gw - 2 - i;
        if (v < 0) g.drawFastVLine(x, gy + 1, gh - 2, theme::ERR_RED);
        else { int bh = v * (gh - 3) / top + 1; g.drawFastVLine(x, gy + gh - 1 - bh, bh, C_GREEN); }
    }
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(dim);
    char buf[40];
    snprintf(buf, sizeof(buf), "%d ms", top); ui::drawText(g, buf, gx + 2, gy + 2);

    int x = a.x + 121, y = a.y + 19;
    if (p.resolveFailed) { g.setTextColor(theme::ERR_RED); ui::drawText(g, "No se encontró", x, y); ui::drawText(g, "ese nombre", x, y + 10); return; }
    if (!p.sent && !p.running) { g.setTextColor(dim); ui::drawText(g, "Equipo, IP o", x, y); ui::drawText(g, "dominio, y Enter", x, y + 10); return; }
    char ip[20]; nettools::ipToStr(p.ip, ip, sizeof(ip));
    g.setTextColor(fg);
    ui::drawTextFit(g, p.ip ? ip : "resolviendo...", x, y, a.x + a.w - x - 2);
    g.setTextColor(p.lastMs < 0 ? theme::ERR_RED : theme::ORANGE);
    g.setTextSize(2);
    if (p.lastMs < 0) snprintf(buf, sizeof(buf), p.sent ? "---" : "...");
    else snprintf(buf, sizeof(buf), "%d", p.lastMs);
    ui::drawText(g, buf, x, y + 11);
    g.setTextSize(1);
    g.setTextColor(dim);
    if (p.lastMs >= 0) ui::drawText(g, "ms", x + ui::textWidth(buf) * 2 + 3, y + 18);
    int lost = p.sent - p.recv;
    snprintf(buf, sizeof(buf), "Enviados %d", p.sent); ui::drawText(g, buf, x, y + 30);
    g.setTextColor(lost ? theme::ERR_RED : dim);
    snprintf(buf, sizeof(buf), "Perdidos %d (%d%%)", lost, p.sent ? lost * 100 / p.sent : 0); ui::drawText(g, buf, x, y + 40);
    g.setTextColor(dim);
    if (p.recv) {
        snprintf(buf, sizeof(buf), "Prom %.0f ms", p.avgMs); ui::drawText(g, buf, x, y + 50);
        snprintf(buf, sizeof(buf), "%d / %d ms", p.minMs, p.maxMs); ui::drawText(g, buf, x, y + 60);
    }
}

void NetMonitorApp::drawDevices(LovyanGFX& g, const Rect& a) {
    if (!net::connected()) { notConnected(g, a); return; }
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    const bool sweeping = nettools::sweeping();
    const int n = nettools::deviceCount();
    // Barra de progreso / instrucciones
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    if (sweeping) {
        int pw = a.w - 6;
        g.drawRect(a.x + 3, a.y + 1, pw, 10, theme::GRAY_DARK);
        g.fillRect(a.x + 4, a.y + 2, (pw - 2) * nettools::sweepProgress() / 254, 8, theme::ORANGE);
        g.setTextColor(theme::WHITE);
        char s[40]; snprintf(s, sizeof(s), "Buscando... %d equipos", n);
        ui::drawText(g, s, a.x + 7, a.y + 7);
    } else {
        g.setTextColor(dim);
        char s[48];
        if (n) snprintf(s, sizeof(s), "%d equipos · Enter buscar · P puertos", n);
        else snprintf(s, sizeof(s), "Enter: buscar equipos en tu red");
        ui::drawText(g, s, a.x + 4, a.y + 7);
    }
    char gwS[20]; net::gatewayString(gwS, sizeof(gwS));
    const int rowH = 11, top = a.y + 14, visible = (a.h - 14) / rowH;
    if (_devSel >= n) _devSel = n ? n - 1 : 0;
    if (_devSel < _devScroll) _devScroll = _devSel;
    if (_devSel >= _devScroll + visible) _devScroll = _devSel - visible + 1;
    for (int r = 0; r < visible && _devScroll + r < n; ++r) {
        int i = _devScroll + r;
        const nettools::Device& d = nettools::device(i);
        int y = top + r * rowH;
        bool sel = i == _devSel;
        if (sel) g.fillRect(a.x, y, a.w, rowH, theme::mix(theme::CHARCOAL, theme::ORANGE, 90));
        char ip[20]; nettools::ipToStr(d.ip, ip, sizeof(ip));
        const char* tag = i == 0 ? "este" : (!strcmp(ip, gwS) ? "módem" : "");
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(sel ? theme::WHITE : (tag[0] ? theme::ORANGE : fg));
        ui::drawText(g, ip, a.x + 3, y + rowH / 2 + 1);
        char mac[24];
        if (d.hasMac) snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X", d.mac[0], d.mac[1], d.mac[2], d.mac[3], d.mac[4], d.mac[5]);
        else snprintf(mac, sizeof(mac), "-");
        g.setTextColor(sel ? theme::WHITE : dim);
        ui::drawText(g, tag[0] ? tag : mac, a.x + 93, y + rowH / 2 + 1);
        char rt[10];
        if (i == 0) rt[0] = 0; else if (d.rttMs < 0) snprintf(rt, sizeof(rt), "ARP"); else snprintf(rt, sizeof(rt), "%dms", d.rttMs);
        g.setTextDatum(lgfx::textdatum_t::middle_right);
        ui::drawText(g, rt, a.x + a.w - 3, y + rowH / 2 + 1);
    }
}

void NetMonitorApp::drawSpeed(LovyanGFX& g, const Rect& a) {
    if (!net::connected()) { notConnected(g, a); return; }
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    auto st = nettools::speedState();
    float mbps = nettools::speedMbps();
    // Medidor de arco 0..20 Mbit/s
    const int cx = a.x + 62, cy = a.y + 62, r = 46;
    g.fillArc(cx, cy, r, r - 7, 180, 360, theme::CHARCOAL_LIGHT);
    float frac = mbps / 20.0f; if (frac > 1) frac = 1;
    if (frac > 0) g.fillArc(cx, cy, r, r - 7, 180, 180 + 180 * frac, theme::ORANGE);
    char buf[40];
    g.setTextDatum(lgfx::textdatum_t::bottom_center);
    g.setTextColor(fg);
    g.setTextSize(2);
    snprintf(buf, sizeof(buf), "%.1f", mbps);
    ui::drawText(g, buf, cx, cy - 4);
    g.setTextSize(1);
    g.setTextColor(dim);
    ui::drawText(g, "Mbit/s", cx, cy + 8);

    int x = a.x + 124, y = a.y + 4;
    g.setTextDatum(lgfx::textdatum_t::top_left);
    switch (st) {
        case nettools::SpeedState::Idle:    g.setTextColor(fg); ui::drawText(g, "Enter: medir", x, y); break;
        case nettools::SpeedState::Running: g.setTextColor(theme::ORANGE); ui::drawText(g, "Midiendo...", x, y); break;
        case nettools::SpeedState::Done:    g.setTextColor(C_GREEN); ui::drawText(g, "Listo (Enter: otra)", x, y); break;
        case nettools::SpeedState::Failed:  g.setTextColor(theme::ERR_RED); ui::drawTextFit(g, nettools::speedError(), x, y, a.x + a.w - x - 2); break;
    }
    g.setTextColor(dim);
    snprintf(buf, sizeof(buf), "%.2f MB bajados", nettools::speedBytes() / 1048576.0f);
    ui::drawText(g, buf, x, y + 12);
    ui::drawText(g, "Anteriores:", x, y + 30);
    for (int i = 0; i < _speedN; ++i) {
        snprintf(buf, sizeof(buf), "%.1f Mbit/s", _speedHist[_speedN - 1 - i]);
        g.setTextColor(i == 0 ? fg : dim);
        ui::drawText(g, buf, x + 6, y + 41 + i * 10);
    }
    g.setTextColor(dim);
    ui::drawTextFit(g, "Mide la red y el WiFi del Cardputer", a.x + 3, a.y + a.h - 9, a.w - 6);
}

void NetMonitorApp::drawPorts(LovyanGFX& g, const Rect& a) {
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    char ip[20], buf[48];
    nettools::ipToStr(nettools::portScanIp(), ip, sizeof(ip));
    const bool busy = nettools::portScanning();
    const int done = nettools::portScanProgress(), total = nettools::portScanTotal();
    const int n = nettools::openPortCount();
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::ORANGE);
    snprintf(buf, sizeof(buf), "Puertos de %s", ip);
    ui::drawText(g, buf, a.x + 3, a.y + 5);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(dim);
    if (busy) snprintf(buf, sizeof(buf), "%d/%d", done, total); else snprintf(buf, sizeof(buf), "%d abiertos", n);
    ui::drawText(g, buf, a.x + a.w - 3, a.y + 5);
    if (busy) {
        g.drawRect(a.x + 3, a.y + 11, a.w - 6, 4, theme::GRAY_DARK);
        g.fillRect(a.x + 4, a.y + 12, (a.w - 8) * done / total, 2, theme::ORANGE);
    }
    int risky = 0;
    for (int i = 0; i < n; ++i) if (nettools::openPort(i).risky) ++risky;
    const int rowH = 10, top = a.y + 17, rows = (a.h - 28) / rowH;
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    if (!busy && n == 0) { g.setTextColor(theme::OK_GREEN); ui::drawText(g, "Ningún puerto común abierto.", a.x + 3, top + 5); }
    for (int i = 0; i < n && i < rows * 2; ++i) {
        const nettools::OpenPort& p = nettools::openPort(i);
        int col = i / rows, r = i % rows;
        int colW = n <= rows ? a.w - 6 : 118;
        int x = a.x + 3 + col * 118, y = top + r * rowH + 5;
        g.setTextColor(p.risky ? theme::ERR_RED : C_GREEN);
        snprintf(buf, sizeof(buf), "%5u", p.port);
        ui::drawText(g, buf, x, y);
        g.setTextColor(p.risky ? theme::ERR_RED : fg);
        if (p.banner[0] && n <= rows) {
            ui::drawTextFit(g, p.name, x + 34, y, 70);
            g.setTextColor(dim);
            char bn[44]; snprintf(bn, sizeof(bn), "· %s", p.banner);
            ui::drawTextFit(g, bn, x + 106, y, colW - 108);
        } else ui::drawTextFit(g, p.name, x + 34, y, colW - 36);
    }
    g.setTextColor(risky ? theme::ERR_RED : dim);
    if (risky) snprintf(buf, sizeof(buf), "%d en rojo: ¿deben estar abiertos?", risky);
    else snprintf(buf, sizeof(buf), "Esc: volver a la lista");
    ui::drawTextFit(g, buf, a.x + 3, a.y + a.h - 5, a.w - 6);
}

int NetMonitorApp::weakWifiCount(bool list[8], int ssidIdx[8]) const {
    int n = 0;
    for (int i = 0; i < _apN && n < 8; ++i) {
        bool weak = !strcmp(_ap[i].auth, "Abierta") || !strcmp(_ap[i].auth, "WEP") || !strcmp(_ap[i].auth, "WPA");
        if (weak) { ssidIdx[n] = i; list[n] = !strcmp(_ap[i].auth, "Abierta") || !strcmp(_ap[i].auth, "WEP"); ++n; }
    }
    return n;
}

void NetMonitorApp::drawAudit(LovyanGFX& g, const Rect& a) {
    if (!net::connected()) { notConnected(g, a); return; }
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    char buf[56];
    int y = a.y + 3;
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    auto line = [&](uint8_t lv, const char* t) {
        uint16_t c = lv == 2 ? theme::ERR_RED : lv == 1 ? theme::WARN_YELLOW : theme::OK_GREEN;
        g.fillCircle(a.x + 6, y + 4, 3, c);
        g.setTextColor(lv == 2 ? theme::ERR_RED : fg);
        ui::drawTextFit(g, t, a.x + 14, y + 4, a.w - 18);
        y += 12;
    };
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, "Auditoría de tu red", a.x + 3, y); y += 13;

    // Tu conexión
    const char* myAuth = "?";
    for (int i = 0; i < _apN; ++i) if (!strcmp(_ap[i].ssid, net::ssid())) { myAuth = _ap[i].auth; break; }
    bool meWeak = !strcmp(myAuth, "Abierta") || !strcmp(myAuth, "WEP") || !strcmp(myAuth, "WPA");
    snprintf(buf, sizeof(buf), "Tu WiFi (%s): %s", net::ssid(), myAuth);
    line(meWeak ? 2 : 0, buf);

    // Redes débiles cercanas
    bool open8[8]; int idx8[8];
    int weak = weakWifiCount(open8, idx8);
    if (weak) { snprintf(buf, sizeof(buf), "%d red(es) abierta/WEP/WPA cerca", weak); line(1, buf); }
    else line(0, "No hay redes abiertas o WEP cerca");

    // Módem: puertos
    char gw[20]; net::gatewayString(gw, sizeof(gw));
    bool scanned = nettools::portScanIp() != 0;
    bool isRouter = false; { char ip[20]; nettools::ipToStr(nettools::portScanIp(), ip, sizeof(ip)); isRouter = !strcmp(ip, gw); }
    if (!scanned || !isRouter) {
        line(0, "Módem: ve a Equipos, elige el módem y pulsa P");
    } else {
        int risky = 0, n = nettools::openPortCount();
        for (int i = 0; i < n; ++i) if (nettools::openPort(i).risky) ++risky;
        if (risky) { snprintf(buf, sizeof(buf), "Módem: %d puerto(s) de riesgo abiertos", risky); line(2, buf); }
        else if (n) { snprintf(buf, sizeof(buf), "Módem: %d puertos abiertos (sin riesgo alto)", n); line(1, buf); }
        else line(0, "Módem: sin puertos comunes abiertos");
        // Puerto 7547 (TR-069) suele ser control remoto del proveedor.
        for (int i = 0; i < n; ++i) if (nettools::openPort(i).port == 7547) { line(1, "Módem: TR-069 abierto (control del proveedor)"); break; }
    }

    // Consejos
    g.setTextColor(dim);
    y += 2;
    ui::drawTextFit(g, "Sólo audita redes tuyas o con permiso.", a.x + 3, y + 4, a.w - 6);
}
