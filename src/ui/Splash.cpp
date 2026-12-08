/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Splash.cpp
 *
 * Línea de tiempo de la animación:
 *   0    – 350 ms  el cuadro naranja aparece creciendo
 *   150  – 850 ms  se traza la "s" blanca
 *   750  – 1250 ms "CardSisOs" aparece (fundido + desplazamiento)
 *   1050 – 1550 ms "by Soluciones Saucedo" aparece en naranja
 */
#include "Splash.h"
#include "Logo.h"
#include "Text.h"
#include "core/Theme.h"
#include "core/Version.h"
#include "core/hal/Hal.h"
#include <Arduino.h>
#include <M5GFX.h>

namespace splash {


static constexpr int LOGO_CY  = 38;
static constexpr int LOGO_H   = 44;
static constexpr int TITLE_Y  = 80;
static constexpr int BYLINE_Y = 97;
static constexpr int BAR_Y    = 115;
static constexpr int BAR_X    = 50;
static constexpr int BAR_W    = 140;
static constexpr uint32_t DURATION_MS = 1600;

static float seg(uint32_t t, uint32_t a, uint32_t b) {
    if (t <= a) return 0.f;
    if (t >= b) return 1.f;
    return (float)(t - a) / (float)(b - a);
}

static float easeOut(float x) { return 1.f - (1.f - x) * (1.f - x) * (1.f - x); }

void drawFrame(LovyanGFX& c, uint32_t t) {
    c.fillScreen(theme::CHARCOAL);

    float sq = easeOut(seg(t, 0, 350));
    float st = easeOut(seg(t, 150, 850));
    ui::drawLogo(c, theme::SCREEN_W / 2, LOGO_CY, LOGO_H, st, sq);

    float tt = easeOut(seg(t, 750, 1250));
    if (tt > 0) {
        c.setFont(&fonts::FreeSansBold12pt7b);
        c.setTextDatum(lgfx::textdatum_t::middle_center);
        c.setTextColor(theme::mix(theme::CHARCOAL, theme::WHITE, (uint8_t)(tt * 255)));
        c.drawString(CARDSISOS_NAME, theme::SCREEN_W / 2, TITLE_Y + (int)((1.f - tt) * 8));
    }

    float bt = easeOut(seg(t, 1050, 1550));
    if (bt > 0) {
        ui::setupText(c);
        c.setTextDatum(lgfx::textdatum_t::middle_center);
        c.setTextColor(theme::mix(theme::CHARCOAL, theme::ORANGE, (uint8_t)(bt * 255)));
        ui::drawText(c, BRAND_BYLINE, theme::SCREEN_W / 2, BYLINE_Y);
    }
    ui::setupText(c);
}

void play(M5Canvas& c) {
    uint32_t start = millis();
    for (;;) {
        uint32_t t = millis() - start;
        if (t > DURATION_MS) t = DURATION_MS;
        drawFrame(c, t);
        c.pushSprite(0, 0);
        if (t >= DURATION_MS) break;

        hal::update();
        KeyEvent e;
        if (hal::pollKey(e)) {             // tecla: saltar al final
            drawFrame(c, DURATION_MS);
            c.pushSprite(0, 0);
            break;
        }
        delay(16);
    }
}

void progress(M5Canvas& c, int pct, const char* message) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    drawFrame(c, DURATION_MS);

    c.drawRoundRect(BAR_X, BAR_Y, BAR_W, 5, 2, theme::GRAY_DARK);
    int w = (BAR_W - 2) * pct / 100;
    if (w > 0) c.fillRect(BAR_X + 1, BAR_Y + 1, w, 3, theme::ORANGE);

    ui::setupText(c);
    c.setTextDatum(lgfx::textdatum_t::top_center);
    c.setTextColor(theme::GRAY);
    ui::drawTextFit(c, message, theme::SCREEN_W / 2, BAR_Y + 9, theme::SCREEN_W - 8);
    c.pushSprite(0, 0);
}

}  // namespace splash
