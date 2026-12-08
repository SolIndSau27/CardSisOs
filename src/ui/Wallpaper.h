/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Wallpaper.h — Fondo de escritorio de marca, dibujado con primitivas
 * (no ocupa memoria: se vuelve a trazar en cada cuadro en ~1 ms).
 */
#pragma once
#include <M5GFX.h>

namespace ui {

// Dibuja el fondo en el rectángulo (0, 0, w, h).
void drawWallpaper(LovyanGFX& g, int w, int h);

}  // namespace ui
