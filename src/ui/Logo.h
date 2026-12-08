/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Logo.h — Logo de Soluciones Saucedo dibujado con primitivas.
 *
 * "s" blanca + cuadro naranja sobre fondo carbón. Se dibuja con arcos y
 * rectángulos para que escale a cualquier tamaño sin imágenes externas.
 */
#pragma once
#include <stdint.h>

#include <M5GFX.h>

namespace ui {

enum class LogoStyle : uint8_t {
    Accent,   // "s" blanca con un cuadro naranja a la derecha (por omisión)
    Tile,     // "s" blanca dentro de un cuadro naranja
};

// Estilo activo del logo (cambiar aquí si la marca usa la otra variante).
constexpr LogoStyle LOGO_STYLE = LogoStyle::Accent;

// Ancho total que ocupa el logo para una altura dada.
int logoWidth(int height);

// Dibuja el logo centrado en (cx, cy) con la altura indicada.
//   strokeProgress: 0..1, cuánto del trazo de la "s" se ha dibujado (animación)
//   squareProgress: 0..1, escala del cuadro naranja (animación)
void drawLogo(LovyanGFX& g, int cx, int cy, int height,
              float strokeProgress = 1.0f, float squareProgress = 1.0f,
              LogoStyle style = LOGO_STYLE);

// Logo en colores propios (p. ej. marca de agua tenue en el fondo).
void drawLogoTinted(LovyanGFX& g, int cx, int cy, int height, uint16_t sColor, uint16_t squareColor);

// Versión miniatura (~11 px) para la barra de tareas y menús.
void drawLogoMini(LovyanGFX& g, int x, int y);

}  // namespace ui
