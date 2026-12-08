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

namespace ui {

void drawWallpaper(LovyanGFX& g, int w, int h) {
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
