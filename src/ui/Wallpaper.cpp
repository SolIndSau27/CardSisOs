/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Wallpaper.cpp
 *
 * Capas, de atrás hacia adelante:
 *   1. Degradado diagonal carbón (más claro arriba a la izquierda).
 *   2. Retícula de puntos tenue, como papel técnico.
 *   3. Logo grande como marca de agua, en tonos apagados.
 *   4. Haz de líneas diagonales naranja que cruza el logo.
 *   5. Nombre del sistema y "Opt: menú" en las esquinas.
 */
#include "Wallpaper.h"
#include "Logo.h"
#include "Text.h"
#include "core/Theme.h"
#include <math.h>

namespace ui {

// Estilo Moderno: fondo oscuro con un "florecimiento" naranja difuminado,
// al estilo de los fondos de Windows 11.
static void drawModernWallpaper(LovyanGFX& g, int w, int h) {
    using theme::mix;
    // 1. Fondo: degradado diagonal muy oscuro con un toque cálido.
    const uint16_t top = theme::rgb(0x24, 0x1C, 0x1E);
    const uint16_t bot = theme::rgb(0x0B, 0x0B, 0x10);
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; x += 16)
            g.drawFastHLine(x, y, 16, mix(top, bot, (uint8_t)((x / 2 + y * 2) * 255 / (w / 2 + h * 2))));

    // 2. Resplandor naranja suave abajo a la derecha (muchos anillos finos).
    const int cx = w * 70 / 100, cy = h + 30;
    for (int k = 0; k < 40; ++k) {
        int r = 150 - k * 3;
        g.fillCircle(cx, cy, r, mix(mix(bot, top, 150), theme::ORANGE_DARK, (uint8_t)(k * 4)));
    }

    // 3. Cintas: bandas onduladas con volumen (más claras en el borde de arriba).
    struct Ribbon { float amp, freq, phase, slope; int base, thick; uint16_t c; };
    const Ribbon rib[] = {
        {12.f, 0.020f, 0.4f, -0.16f, h * 62 / 100, 16, theme::ORANGE_DARK},
        {10.f, 0.024f, 1.6f, -0.13f, h * 70 / 100, 12, theme::ORANGE},
        { 8.f, 0.030f, 2.6f, -0.10f, h * 78 / 100,  8, theme::ORANGE_LIGHT},
    };
    for (const Ribbon& r : rib) {
        for (int x = 0; x < w; ++x) {
            float s1 = sinf(x * r.freq + r.phase);
            int y = r.base + (int)(r.amp * s1 + x * r.slope);
            int t = r.thick + (int)(r.thick * 0.5f * sinf(x * r.freq * 1.7f + r.phase));   // grosor que respira
            if (t < 2) t = 2;
            // borde superior brillante y luego 4 tramos que se desvanecen hacia abajo
            g.drawPixel(x, y, mix(r.c, theme::WHITE, 70));
            int y0 = y + 1, rest = t - 1;
            for (int k = 0; k < 4 && rest > 0; ++k) {
                int seg = (t - 1 + 3) / 4;
                if (seg > rest) seg = rest;
                g.drawFastVLine(x, y0, seg, mix(r.c, bot, (uint8_t)(k * 55)));
                y0 += seg; rest -= seg;
            }
        }
    }

    // 4. Texto de ayuda.
    g.setTextColor(theme::rgb(0x80, 0x76, 0x76));
    g.setTextDatum(lgfx::textdatum_t::bottom_right);
    drawText(g, "CardSisOs", w - 3, h - 2);
    g.setTextDatum(lgfx::textdatum_t::bottom_left);
    drawText(g, "Opt: menú", 3, h - 2);
}

void drawWallpaper(LovyanGFX& g, int w, int h) {
    if (theme::modern()) { drawModernWallpaper(g, w, h); return; }
    using theme::mix;
    const uint16_t top = theme::rgb(0x3A, 0x3A, 0x3A);
    const uint16_t bot = theme::rgb(0x17, 0x17, 0x17);

    // 1. Degradado diagonal: el tono depende de x + y.
    const int span = w + h;
    for (int y = 0; y < h; ++y) {
        // Tramos de 8 px con el mismo color: rápido y sin bandas visibles.
        for (int x = 0; x < w; x += 8) {
            uint8_t t = (uint8_t)((x + 4 + y * 2) * 255 / (span + h));
            g.drawFastHLine(x, y, 8, mix(top, bot, t));
        }
    }

    // 2. Retícula de puntos.
    for (int y = 6; y < h; y += 12)
        for (int x = 6; x < w; x += 12)
            g.drawPixel(x, y, mix(mix(top, bot, (uint8_t)((x + y * 2) * 255 / (span + h))), theme::GRAY, 60));

    // 3. Logo grande, tenue, a la derecha.
    drawLogoTinted(g, w / 2, h / 2, 80,
                   mix(theme::CHARCOAL, theme::WHITE, 30),
                   mix(theme::CHARCOAL, theme::ORANGE, 120));

    // 4. Haz de líneas naranja (pendiente 2:1), más intenso en la línea central.
    const int baseX = w / 2 - 18 - h / 4;     // el haz cruza el centro del logo
    for (int k = 0; k < 7; ++k) {
        int off = k * 6;
        int d = k > 3 ? k - 3 : 3 - k;
        uint16_t c = mix(theme::CHARCOAL_DARK, theme::ORANGE, (uint8_t)(d == 0 ? 210 : 120 - d * 28));
        g.drawLine(baseX + off, h, baseX + off + h / 2, 0, c);
        if (d == 0) g.drawLine(baseX + off + 1, h, baseX + off + 1 + h / 2, 0, c);
    }

    // 5. Nombre del sistema y recordatorio de cómo abrir el menú.
    g.setTextColor(theme::rgb(0x6A, 0x6A, 0x6A));
    g.setTextDatum(lgfx::textdatum_t::bottom_right);
    drawText(g, "CardSisOs", w - 3, h - 2);
    g.setTextDatum(lgfx::textdatum_t::bottom_left);
    drawText(g, "Opt: menú", 3, h - 2);
}

}  // namespace ui
