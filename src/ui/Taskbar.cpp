/*
 * SaucedoOS — Shell estilo Windows para M5Stack Cardputer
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
#include <M5GFX.h>
#include <stdio.h>
#include <string.h>


static constexpr int Y0       = theme::SCREEN_H - theme::TASKBAR_H;
static constexpr int START_W  = 56;
static constexpr int CLOCK_W  = 32;
static constexpr int BATT_W   = 42;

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
    g.setTextColor(theme::TASKBAR_TEXT);
    ui::drawText(g, pct, rightX, y + theme::TASKBAR_H / 2);

    // Ícono de pila 14x7
    int bx = rightX - ui::textWidth(pct) - 18;
    int by = y + 4;
    g.drawRect(bx, by, 14, 7, theme::GRAY_LIGHT);
    g.fillRect(bx + 14, by + 2, 2, 3, theme::GRAY_LIGHT);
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

void Taskbar::draw(LovyanGFX& g, bool startOpen, const TaskbarItem* items, int count) {
    g.fillRect(0, Y0, theme::SCREEN_W, theme::TASKBAR_H, theme::TASKBAR_BG);
    g.drawFastHLine(0, Y0, theme::SCREEN_W, theme::GRAY_DARK);

    // Botón Inicio
    uint16_t sb = startOpen ? theme::ORANGE : theme::CHARCOAL_LIGHT;
    g.fillRoundRect(1, Y0 + 2, START_W - 2, theme::TASKBAR_H - 3, 2, sb);
    ui::drawLogoMini(g, 4, Y0 + 1);
    if (startOpen) g.fillRect(12, Y0 + 8, 3, 3, theme::CHARCOAL_DARK);   // cuadrito visible sobre naranja
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::WHITE);
    ui::drawText(g, "Inicio", 18, Y0 + theme::TASKBAR_H / 2 + 1);

    // Reloj
    sysclock::formatHHMM(_lastClock, sizeof(_lastClock));
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::WHITE);
    ui::drawText(g, _lastClock, theme::SCREEN_W - 3, Y0 + theme::TASKBAR_H / 2 + 1);

    // Batería
    drawBattery(g, theme::SCREEN_W - CLOCK_W - 4, Y0 + 1);

    // Apps abiertas
    int x0 = START_W + 2;
    int x1 = theme::SCREEN_W - CLOCK_W - BATT_W - 6;
    if (count > 0 && x1 > x0) {
        int w = (x1 - x0) / count;
        if (w > 58) w = 58;
        for (int i = 0; i < count; ++i) {
            int x = x0 + i * w;
            uint16_t bg = items[i].active ? theme::CHARCOAL_LIGHT : theme::TASKBAR_BG;
            g.fillRoundRect(x + 1, Y0 + 2, w - 2, theme::TASKBAR_H - 3, 2, bg);
            if (items[i].active) g.drawFastHLine(x + 3, Y0 + theme::TASKBAR_H - 2, w - 6, theme::ORANGE);
            g.setTextDatum(lgfx::textdatum_t::middle_left);
            g.setTextColor(items[i].active ? theme::WHITE : theme::GRAY_LIGHT);
            ui::drawTextFit(g, items[i].label, x + 4, Y0 + theme::TASKBAR_H / 2 + 1, w - 7);
        }
    }
}
