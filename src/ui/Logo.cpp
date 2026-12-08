/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Logo.cpp
 *
 * Geometría de la "s": dos arcos gruesos (grosor t, radio exterior R)
 * apilados que comparten el trazo central.
 *   altura total = 4R - t
 *   arco superior: de 90° a 330° (abierto hacia abajo-derecha)
 *   arco inferior: de 270° a 150° pasando por 0° (abierto arriba-izquierda)
 * Ángulos en grados, 0° = derecha, sentido horario (eje Y hacia abajo).
 */
#include "Logo.h"
#include "core/Theme.h"
#include <M5GFX.h>

namespace ui {

static inline float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

// fillArc con ángulos que pueden pasar de 360°.
static void arc(LovyanGFX& g, int x, int y, int r0, int r1, float a0, float a1, uint16_t c) {
    if (a1 <= a0) return;
    if (a1 <= 360.f) { g.fillArc(x, y, r0, r1, a0, a1, c); return; }
    if (a0 < 360.f) g.fillArc(x, y, r0, r1, a0, 360.f, c);
    g.fillArc(x, y, r0, r1, a0 < 360.f ? 0.f : a0 - 360.f, a1 - 360.f, c);
}

struct SGeom { float t, R; int w; };

static SGeom sGeom(int h) {
    SGeom s;
    s.t = h * 0.22f;
    s.R = (h + s.t) / 4.0f;
    s.w = (int)(2 * s.R + 0.5f);
    return s;
}

// Dibuja la "s" con su esquina superior izquierda en (x, y).
static void drawS(LovyanGFX& g, int x, int y, int h, float p, uint16_t color) {
    SGeom s = sGeom(h);
    int cx  = x + (int)s.R;
    int y1  = y + (int)s.R;
    int y2  = y + (int)(3 * s.R - s.t);
    int rO  = (int)s.R;
    int rI  = (int)(s.R - s.t);
    if (rI < 1) rI = 1;
    p = clamp01(p);

    // Mitad 1: arco superior, se traza desde la punta (330°) hacia 90°.
    float p1 = clamp01(p * 2.f);
    if (p1 > 0) arc(g, cx, y1, rO, rI, 330.f - 240.f * p1, 330.f, color);

    // Mitad 2: arco inferior, desde 270° hasta 510° (=150°).
    float p2 = clamp01(p * 2.f - 1.f);
    if (p2 > 0) arc(g, cx, y2, rO, rI, 270.f, 270.f + 240.f * p2, color);

    // Remates redondeados en las puntas para un trazo más limpio.
    if (p >= 1.f) {
        g.fillCircle(cx + (int)((rO + rI) * 0.5f * 0.866f), y1 - (int)((rO + rI) * 0.25f),
                     (int)(s.t * 0.5f), color);
        g.fillCircle(cx - (int)((rO + rI) * 0.5f * 0.866f), y2 + (int)((rO + rI) * 0.25f),
                     (int)(s.t * 0.5f), color);
    }
}

int logoWidth(int h) {
    SGeom s = sGeom(h);
    if (LOGO_STYLE == LogoStyle::Tile) return h;
    int q = (int)(s.t * 1.3f);
    return s.w + (int)(s.t * 0.4f) + q;
}

void drawLogoTinted(LovyanGFX& g, int cx, int cy, int h, uint16_t sColor, uint16_t squareColor) {
    SGeom s = sGeom(h);
    int q   = (int)(s.t * 1.3f);
    int gap = (int)(s.t * 0.4f);
    int w   = s.w + gap + q;
    int x0  = cx - w / 2;
    int y0  = cy - h / 2;
    drawS(g, x0, y0, h, 1.0f, sColor);
    g.fillRect(x0 + s.w + gap, y0 + h - q, q, q, squareColor);
}

void drawLogo(LovyanGFX& g, int cx, int cy, int h, float strokeP, float squareP, LogoStyle style) {
    squareP = clamp01(squareP);

    if (style == LogoStyle::Tile) {
        int side = (int)(h * squareP);
        if (side > 0) {
            g.fillRoundRect(cx - side / 2, cy - side / 2, side, side, side / 8, theme::ORANGE);
        }
        int sh = (int)(h * 0.62f);
        SGeom s = sGeom(sh);
        drawS(g, cx - s.w / 2, cy - sh / 2, sh, strokeP, theme::WHITE);
        return;
    }

    // Accent: "s" + cuadro naranja abajo a la derecha.
    SGeom s = sGeom(h);
    int q   = (int)(s.t * 1.3f);
    int gap = (int)(s.t * 0.4f);
    int w   = s.w + gap + q;
    int x0  = cx - w / 2;
    int y0  = cy - h / 2;

    drawS(g, x0, y0, h, strokeP, theme::WHITE);

    int qs = (int)(q * squareP);
    if (qs > 0) {
        int qx = x0 + s.w + gap + (q - qs) / 2;
        int qy = y0 + h - q + (q - qs) / 2;
        g.fillRect(qx, qy, qs, qs, theme::ORANGE);
    }
}

void drawLogoMini(LovyanGFX& g, int x, int y) {
    // 11 px de alto: "s" de Font0 + cuadrito naranja.
    g.setTextColor(theme::WHITE);
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.drawChar('s', x, y + 2);
    g.drawChar('s', x + 1, y + 2);           // negrita simulada
    g.fillRect(x + 8, y + 7, 3, 3, theme::ORANGE);
}

}  // namespace ui
