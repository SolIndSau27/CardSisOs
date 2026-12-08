/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Toast.cpp
 */
#include "Toast.h"
#include "Text.h"
#include "Anim.h"
#include "core/Theme.h"
#include <Arduino.h>
#include <M5GFX.h>
#include <string.h>


void Toast::show(const char* s, uint32_t durationMs) {
    strncpy(_text, s, sizeof(_text) - 1);
    _text[sizeof(_text) - 1] = 0;
    _until = millis() + durationMs;
    if (_until == 0) _until = 1;
    _shown = millis();
    anim::keepAlive(_shown + 260);
}

bool Toast::expired(uint32_t now) {
    if (_until && (int32_t)(_until - now) <= 0) { _until = 0; return true; }
    return false;
}

void Toast::draw(LovyanGFX& g, uint32_t now) {
    if (!visible(now)) return;
    int w = ui::textWidth(_text) + 14;
    if (w > theme::SCREEN_W - 8) w = theme::SCREEN_W - 8;
    int h = 15;
    int x = (theme::SCREEN_W - w) / 2;
    int y = theme::DESKTOP_H - h - 4;
    // Entra desde abajo con un leve rebote.
    y += anim::lerp(h + 6, 0, anim::easeOutBack(anim::progress(_shown, 240, now)));
    g.setClipRect(0, 0, theme::SCREEN_W, theme::DESKTOP_H);
    if (theme::modern()) {
        g.fillRoundRect(x + 1, y + 2, w, h, 7, theme::rgb(0x0C, 0x0C, 0x0C));
        g.fillRoundRect(x, y, w, h, 7, theme::MD_LAYER);
        g.drawRoundRect(x, y, w, h, 7, theme::MD_STROKE);
        g.fillRoundRect(x + 4, y + 4, 2, h - 8, 1, theme::ORANGE);
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(theme::WHITE);
        ui::drawTextFit(g, _text, theme::SCREEN_W / 2 + 2, y + h / 2 + 1, w - 14);
        g.clearClipRect();
        return;
    }
    g.fillRoundRect(x + 2, y + 2, w, h, 4, theme::BLACK);            // sombra
    g.fillRoundRect(x, y, w, h, 4, theme::CHARCOAL_DARK);
    g.drawRoundRect(x, y, w, h, 4, theme::ORANGE);
    g.setTextDatum(lgfx::textdatum_t::middle_center);
    g.setTextColor(theme::WHITE);
    ui::drawTextFit(g, _text, theme::SCREEN_W / 2, y + h / 2 + 1, w - 8);
    g.clearClipRect();
}
