/*
 * SaucedoOS — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/About/AboutApp.cpp
 */
#include "AboutApp.h"
#include "core/Theme.h"
#include "core/Version.h"
#include "core/hal/Hal.h"
#include "ui/Logo.h"
#include "ui/Text.h"
#include <stdio.h>

void AboutApp::onKey(const KeyEvent& e) {
    if (e.key == Key::Enter || e.navBack()) requestClose();
}

void AboutApp::onTick(uint32_t now) {
    // La memoria libre cambia: refrescar cada 2 s.
    if (now - _lastRefresh >= 2000) { _lastRefresh = now; requestRedraw(); }
}

void AboutApp::onDraw(LovyanGFX& g, const Rect& a) {
    using namespace theme;
    const uint16_t fg = windowFg(), dim = windowFgDim();

    // Columna izquierda: logo
    ui::drawLogo(g, a.x + 34, a.y + 30, 40);

    // Columna derecha: nombre y versión
    int x = a.x + 70, y = a.y + 6;
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(fg);
    g.setTextSize(2);
    ui::drawText(g, SAUCEDOOS_NAME, x, y);
    g.setTextSize(1);
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, "Versión " SAUCEDOOS_VERSION " · " SAUCEDOOS_PHASE, x, y + 19);
    g.setTextColor(dim);
    ui::drawText(g, BRAND_BYLINE, x, y + 30);

    char buf[48];
    g.setTextColor(fg);
    snprintf(buf, sizeof(buf), "Equipo:  %s", hal::board().name);
    ui::drawText(g, buf, x, y + 44);
    snprintf(buf, sizeof(buf), "Memoria: %u / %u KB libres",
             (unsigned)(hal::freeHeap() / 1024), (unsigned)(hal::totalHeap() / 1024));
    ui::drawText(g, buf, x, y + 54);

    // Pie: contacto
    int fy = a.y + a.h - 22;
    g.drawFastHLine(a.x + 6, fy - 4, a.w - 12, style() == Style::Clasico ? GRAY : GRAY_DARK);
    g.setTextColor(dim);
    ui::drawText(g, BRAND_WEB "  ·  " BRAND_PHONE, a.x + 6, fy);
    ui::drawText(g, BRAND_EMAIL, a.x + 6, fy + 10);
    g.setTextDatum(lgfx::textdatum_t::top_right);
    ui::drawText(g, "Enter: cerrar", a.x + a.w - 4, fy + 10);
}
