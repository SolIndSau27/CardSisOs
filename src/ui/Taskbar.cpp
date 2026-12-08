/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Taskbar.cpp
 *
 *  [s■ Inicio][ App 1 ][ App 2 ]          [▮▮▮ 87%] 14:05
 */
#include "Taskbar.h"
#include "Logo.h"
#include "Text.h"
#include "core/Clock.h"
#include "core/Theme.h"
#include "core/hal/Hal.h"
#include "core/net/Net.h"
#include <Arduino.h>
#include <M5GFX.h>
#include <stdio.h>
#include <string.h>


static constexpr int Y0       = theme::SCREEN_H - theme::TASKBAR_H;
static constexpr int START_W  = 56;
static constexpr int CLOCK_W  = 32;
static constexpr int BATT_W   = 42;
static constexpr int WIFI_W   = 11;

bool Taskbar::needsRefresh() const {
    char clk[8];
    sysclock::formatHHMM(clk, sizeof(clk));
    return strcmp(clk, _lastClock) != 0 || hal::batteryLevel() != _lastBattery;
}

void Taskbar::drawBattery(LovyanGFX& g, int rightX, int y) {
    int lvl = hal::batteryLevel();
    _lastBattery = lvl;

    // Texto de porcentaje
    char pct[12];
    if (lvl < 0) snprintf(pct, sizeof(pct), "--");
    else         snprintf(pct, sizeof(pct), "%d%%", lvl);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::style() == theme::Style::Clasico ? theme::BLACK : theme::TASKBAR_TEXT);
    ui::drawText(g, pct, rightX, y + theme::TASKBAR_H / 2);

    // Ícono de pila 14x7
    int bx = rightX - ui::textWidth(pct) - 18;
    int by = y + 4;
    const uint16_t outline = theme::style() == theme::Style::Clasico ? theme::GRAY_DARK : theme::GRAY_LIGHT;
    g.drawRect(bx, by, 14, 7, outline);
    g.fillRect(bx + 14, by + 2, 2, 3, outline);
    if (lvl > 0) {
        uint16_t c = lvl > 40 ? theme::OK_GREEN : (lvl > 15 ? theme::WARN_YELLOW : theme::ERR_RED);
        int w = 12 * lvl / 100;
        if (w < 1) w = 1;
        g.fillRect(bx + 1, by + 1, w, 5, c);
    }
    if (hal::isCharging()) {        // rayo
        g.fillTriangle(bx + 8, by - 1, bx + 4, by + 4, bx + 7, by + 4, theme::WHITE);
        g.fillTriangle(bx + 6, by + 3, bx + 9, by + 3, bx + 5, by + 8, theme::WHITE);
    }
}

// Bisel estilo clásico: realzado (raised) o hundido (pressed).
static void bevel(LovyanGFX& g, int x, int y, int w, int h, bool pressed) {
    uint16_t hi = pressed ? theme::GRAY_DARK : theme::WHITE;
    uint16_t lo = pressed ? theme::WHITE : theme::BLACK;
    g.drawFastHLine(x, y, w, hi);          g.drawFastVLine(x, y, h, hi);
    g.drawFastHLine(x, y + h - 1, w, lo);  g.drawFastVLine(x + w - 1, y, h, lo);
}

void Taskbar::drawWifi(LovyanGFX& g, int wx, int wy) {
    if (net::state() == net::State::Off) return;
    const bool classic = theme::style() == theme::Style::Clasico;
    bool ok = net::connected();
    int bars = ok ? (net::rssi() > -60 ? 3 : net::rssi() > -75 ? 2 : 1) : 0;
    uint16_t on = classic ? theme::BLACK : theme::WHITE, off = classic ? theme::GRAY : theme::GRAY_DARK;
    g.fillCircle(wx + 5, wy - 1, 1, ok ? on : off);
    for (int r = 1; r <= 3; ++r) g.drawArc(wx + 5, wy, r * 3 + 1, r * 3, 225, 315, r <= bars ? on : off);
    if (net::state() == net::State::Failed) g.drawLine(wx + 1, wy - 9, wx + 9, wy - 1, theme::ERR_RED);
}

// Estilo Moderno (tipo Windows 11): Inicio y apps abiertas como íconos
// centrados, con un indicador debajo; reloj, batería y WiFi a la derecha.
void Taskbar::drawModern(LovyanGFX& g, bool startOpen, const TaskbarItem* items, int count) {
    const uint32_t now = millis();
    g.fillRect(0, Y0, theme::SCREEN_W, theme::TASKBAR_H, theme::MD_BAR);
    g.drawFastHLine(0, Y0, theme::SCREEN_W, theme::MD_STROKE);

    // Bandeja (derecha): WiFi · batería · hora
    sysclock::formatHHMM(_lastClock, sizeof(_lastClock));
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::WHITE);
    ui::drawText(g, _lastClock, theme::SCREEN_W - 4, Y0 + theme::TASKBAR_H / 2 + 1);
    const int battRight = theme::SCREEN_W - 4 - ui::textWidth(_lastClock) - 6;
    drawBattery(g, battRight, Y0 + 1);
    const int trayLeft = battRight - 40 - WIFI_W;
    drawWifi(g, trayLeft + 2, Y0 + 12);

    // Grupo centrado
    if (count > MAX_ITEMS - 1) count = MAX_ITEMS - 1;
    const int CELL = 17;
    const int total = (count + 1) * CELL;
    int gx = (theme::SCREEN_W - total) / 2;
    if (gx + total > trayLeft - 2) gx = trayLeft - 2 - total;
    if (gx < 2) gx = 2;
    gx = _groupX.step(gx, now);

    for (int i = 0; i <= count; ++i) {
        const int cx = gx + i * CELL;
        const bool isStart = i == 0;
        const bool act = isStart ? startOpen : items[i - 1].active;
        if (act) g.fillRoundRect(cx, Y0 + 1, CELL - 1, theme::TASKBAR_H - 1, 3, theme::MD_LAYER_HI);
        if (isStart) ui::drawLogoMini(g, cx + 2, Y0 + 1);
        else         ui::drawIcon(g, items[i - 1].icon, cx + 2, Y0 + 1, 12);
        if (!isStart) {
            // Indicador: barra naranja ancha en la app activa, punto gris en las demás.
            int w = _pill[i].step(act ? 7 : 2, now);
            g.fillRoundRect(cx + (CELL - 1 - w) / 2, Y0 + theme::TASKBAR_H - 2, w, 2, 1,
                            act ? theme::ORANGE : theme::GRAY);
        }
    }
}

void Taskbar::draw(LovyanGFX& g, bool startOpen, const TaskbarItem* items, int count) {
    if (theme::modern()) { drawModern(g, startOpen, items, count); return; }
    const bool classic = theme::style() == theme::Style::Clasico;
    const bool orange  = theme::style() == theme::Style::Naranja;
    const uint16_t barBg = classic ? theme::rgb(0xD4, 0xD0, 0xC8) : theme::TASKBAR_BG;
    const uint16_t ink   = classic ? theme::BLACK : theme::WHITE;

    g.fillRect(0, Y0, theme::SCREEN_W, theme::TASKBAR_H, barBg);
    g.drawFastHLine(0, Y0, theme::SCREEN_W, classic ? theme::WHITE : (orange ? theme::ORANGE : theme::GRAY_DARK));

    // Botón Inicio
    if (classic) {
        g.fillRect(1, Y0 + 2, START_W - 2, theme::TASKBAR_H - 3, startOpen ? theme::rgb(0xC0, 0xBC, 0xB4) : barBg);
        bevel(g, 1, Y0 + 2, START_W - 2, theme::TASKBAR_H - 3, startOpen);
    } else {
        uint16_t sb = startOpen ? theme::ORANGE : (orange ? theme::ORANGE_DARK : theme::CHARCOAL_LIGHT);
        g.fillRoundRect(1, Y0 + 2, START_W - 2, theme::TASKBAR_H - 3, orange ? 5 : 2, sb);
    }
    ui::drawLogoMini(g, 4, Y0 + 1);
    if (startOpen || orange) g.fillRect(12, Y0 + 8, 3, 3, theme::CHARCOAL_DARK);   // cuadrito visible sobre naranja
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(classic ? theme::BLACK : theme::WHITE);
    ui::drawText(g, "Inicio", 18, Y0 + theme::TASKBAR_H / 2 + 1);

    // Reloj
    sysclock::formatHHMM(_lastClock, sizeof(_lastClock));
    if (classic) bevel(g, theme::SCREEN_W - CLOCK_W - BATT_W - 4, Y0 + 2, CLOCK_W + BATT_W + 3, theme::TASKBAR_H - 3, true);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(ink);
    ui::drawText(g, _lastClock, theme::SCREEN_W - 3, Y0 + theme::TASKBAR_H / 2 + 1);

    // Batería
    drawBattery(g, theme::SCREEN_W - CLOCK_W - 4, Y0 + 1);

    // Apps abiertas
    int x0 = START_W + 2;
    // WiFi: tres arcos; gris mientras conecta, nada si está apagado.
    drawWifi(g, theme::SCREEN_W - CLOCK_W - BATT_W - WIFI_W - 2, Y0 + 12);

    int x1 = theme::SCREEN_W - CLOCK_W - BATT_W - WIFI_W - 6;
    if (count > 0 && x1 > x0) {
        int w = (x1 - x0) / count;
        if (w > 58) w = 58;
        for (int i = 0; i < count; ++i) {
            int x = x0 + i * w;
            bool act = items[i].active;
            if (classic) {
                g.fillRect(x + 1, Y0 + 2, w - 2, theme::TASKBAR_H - 3, act ? theme::rgb(0xE8, 0xE6, 0xE2) : barBg);
                bevel(g, x + 1, Y0 + 2, w - 2, theme::TASKBAR_H - 3, act);
            } else {
                uint16_t bg = act ? (orange ? theme::ORANGE_DARK : theme::CHARCOAL_LIGHT) : theme::TASKBAR_BG;
                g.fillRoundRect(x + 1, Y0 + 2, w - 2, theme::TASKBAR_H - 3, orange ? 4 : 2, bg);
                if (act && !orange) g.drawFastHLine(x + 3, Y0 + theme::TASKBAR_H - 2, w - 6, theme::ORANGE);
            }
            g.setTextDatum(lgfx::textdatum_t::middle_left);
            g.setTextColor(classic ? theme::BLACK : (act ? theme::WHITE : theme::GRAY_LIGHT));
            ui::drawTextFit(g, items[i].label, x + 4, Y0 + theme::TASKBAR_H / 2 + 1, w - 7);
        }
    }
}
