/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Text.h — Texto en español con la fuente Font0 (6x8 px).
 *
 * Font0 trae el juego de caracteres CP437, que incluye á é í ó ú ñ ü ¿ ¡.
 * Todo el código fuente usa UTF-8; estas funciones convierten a CP437 antes
 * de dibujar, sin gastar flash en fuentes Unicode grandes.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

#include <M5GFX.h>

namespace ui {

// Configura un lienzo para usar Font0 en CP437 (llamar una vez por lienzo).
void setupText(LovyanGFX& g);

// Convierte UTF-8 a CP437. Devuelve la longitud resultante.
size_t toCp437(const char* utf8, char* out, size_t outSize);

// Número de columnas (caracteres) que ocupará el texto.
int textCols(const char* utf8);
inline int textWidth(const char* utf8) { return textCols(utf8) * 6; }

// Dibuja texto UTF-8 respetando el textdatum actual del lienzo.
void drawText(LovyanGFX& g, const char* utf8, int x, int y);

// Igual, pero recorta con "…" si no cabe en maxWidth píxeles.
void drawTextFit(LovyanGFX& g, const char* utf8, int x, int y, int maxWidth);

}  // namespace ui
