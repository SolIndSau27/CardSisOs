/*
 * SaucedoOS — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Splash.h — Pantalla de arranque con el logo animado.
 */
#pragma once

#include <M5GFX.h>

namespace splash {

// Dibuja un cuadro de la animación en el instante t (ms). Sin enviar a pantalla.
void drawFrame(LovyanGFX& g, uint32_t t);

// Reproduce la animación (~1.6 s). Cualquier tecla la adelanta.
void play(M5Canvas& canvas);

// Muestra el progreso del arranque bajo el logo (pct 0..100).
void progress(M5Canvas& canvas, int pct, const char* message);

}  // namespace splash
