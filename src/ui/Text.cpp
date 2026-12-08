/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Text.cpp
 */
#include "Text.h"
#include <M5GFX.h>
#include <string.h>

namespace ui {

// Tabla Unicode (Latin-1) -> CP437 para los caracteres que usamos en español.
struct Map { uint16_t uni; uint8_t cp; };
static const Map kMap[] = {
    {0xE1, 0xA0}, {0xE9, 0x82}, {0xED, 0xA1}, {0xF3, 0xA2}, {0xFA, 0xA3},  // á é í ó ú
    {0xC1, 'A'},  {0xC9, 0x90}, {0xCD, 'I'},  {0xD3, 'O'},  {0xDA, 'U'},   // Á É Í Ó Ú
    {0xF1, 0xA4}, {0xD1, 0xA5}, {0xFC, 0x81}, {0xDC, 0x9A},                // ñ Ñ ü Ü
    {0xBF, 0xA8}, {0xA1, 0xAD}, {0xB0, 0xF8}, {0xB7, 0xFA},                // ¿ ¡ ° ·
    {0xB5, 0xE6}, {0xB1, 0xF1}, {0xAB, 0xAE}, {0xBB, 0xAF},                // µ ± « »
};

static uint8_t mapChar(uint32_t uni) {
    if (uni < 0x80) return (uint8_t)uni;
    for (const auto& m : kMap) if (m.uni == uni) return m.cp;
    return '?';
}

void setupText(LovyanGFX& g) {
    g.setFont(&fonts::Font0);
    g.setTextSize(1);
    g.setAttribute(lgfx::attribute_t::utf8_switch, false);
    g.setAttribute(lgfx::attribute_t::cp437_switch, true);
    g.setTextWrap(false);
}

size_t toCp437(const char* s, char* out, size_t outSize) {
    size_t o = 0;
    const uint8_t* p = (const uint8_t*)s;
    while (*p && o + 1 < outSize) {
        uint32_t cp;
        if (*p < 0x80) { cp = *p++; }
        else if ((*p & 0xE0) == 0xC0 && p[1]) { cp = ((p[0] & 0x1F) << 6) | (p[1] & 0x3F); p += 2; }
        else if ((*p & 0xF0) == 0xE0 && p[1] && p[2]) {
            cp = ((p[0] & 0x0F) << 12) | ((p[1] & 0x3F) << 6) | (p[2] & 0x3F); p += 3;
        } else { ++p; continue; }

        if (cp == 0xA9) {                         // © -> (c)
            const char* r = "(c)";
            while (*r && o + 1 < outSize) out[o++] = *r++;
            continue;
        }
        if (cp == 0x2026) {                       // … -> ...
            for (int i = 0; i < 3 && o + 1 < outSize; ++i) out[o++] = '.';
            continue;
        }
        out[o++] = (char)mapChar(cp);
    }
    out[o] = 0;
    return o;
}

// Dibuja bytes CP437 carácter por carácter. No se usa drawString porque éste
// lee la cadena como "char" con signo y los bytes >= 0x80 (acentos) se pierden.
static void drawRaw(LovyanGFX& g, const char* buf, size_t n, int x, int y) {
    const int sx = (int)g.getTextSizeX(), sy = (int)g.getTextSizeY();
    const int w = (int)n * 6 * sx, h = 8 * sy;
    const uint8_t d = (uint8_t)g.getTextDatum();
    switch (d & 3)  { case 1: x -= w / 2; break; case 2: x -= w; break; default: break; }
    switch (d & 12) { case 4: y -= h / 2; break; case 8: y -= h; break; case 12: y -= 7 * sy; break; default: break; }
    for (size_t i = 0; i < n; ++i) {
        g.drawChar((uint16_t)(uint8_t)buf[i], x, y);
        x += 6 * sx;
    }
}

int textCols(const char* s) {
    char buf[160];
    return (int)toCp437(s, buf, sizeof(buf));
}

void drawText(LovyanGFX& g, const char* s, int x, int y) {
    char buf[160];
    size_t n = toCp437(s, buf, sizeof(buf));
    drawRaw(g, buf, n, x, y);
}

void drawTextFit(LovyanGFX& g, const char* s, int x, int y, int maxWidth) {
    char buf[160];
    size_t n = toCp437(s, buf, sizeof(buf));
    int maxCols = maxWidth / 6;
    if (maxCols < 1) return;
    if ((int)n > maxCols) {
        if (maxCols >= 3) buf[maxCols - 1] = (char)0xAF;   // » como indicador de recorte
        n = maxCols;
        buf[n] = 0;
    }
    drawRaw(g, buf, n, x, y);
}

}  // namespace ui
