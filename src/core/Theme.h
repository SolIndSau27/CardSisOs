/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Theme.h — Paleta de colores y medidas de la interfaz.
 * Todos los colores están en RGB565 (formato nativo del ST7789).
 */
#pragma once
#include <stdint.h>

namespace theme {

constexpr uint16_t rgb(uint8_t r, uint8_t g, uint8_t b) {
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

// Mezcla lineal entre dos colores RGB565. t: 0..255
inline uint16_t mix(uint16_t a, uint16_t b, uint8_t t) {
    int ar = (a >> 11) & 0x1F, ag = (a >> 5) & 0x3F, ab = a & 0x1F;
    int br = (b >> 11) & 0x1F, bg = (b >> 5) & 0x3F, bb = b & 0x1F;
    int r = ar + ((br - ar) * t) / 255;
    int g = ag + ((bg - ag) * t) / 255;
    int bl = ab + ((bb - ab) * t) / 255;
    return (uint16_t)((r << 11) | (g << 5) | bl);
}

// --- Marca Soluciones Saucedo ---------------------------------------------
// Naranja provisional (#F26B1D). Cambiar SOLO aquí cuando se confirme el tono.
constexpr uint16_t ORANGE        = rgb(0xF2, 0x6B, 0x1D);
constexpr uint16_t ORANGE_DARK   = rgb(0xC0, 0x50, 0x12);
constexpr uint16_t ORANGE_LIGHT  = rgb(0xFF, 0x9A, 0x5C);
constexpr uint16_t CHARCOAL      = rgb(0x2B, 0x2B, 0x2B);
constexpr uint16_t CHARCOAL_DARK = rgb(0x1C, 0x1C, 0x1C);
constexpr uint16_t CHARCOAL_LIGHT= rgb(0x3C, 0x3C, 0x3C);
constexpr uint16_t WHITE         = rgb(0xFF, 0xFF, 0xFF);
constexpr uint16_t GRAY_LIGHT    = rgb(0xC8, 0xC8, 0xC8);
constexpr uint16_t GRAY          = rgb(0x8A, 0x8A, 0x8A);
constexpr uint16_t GRAY_DARK     = rgb(0x55, 0x55, 0x55);
constexpr uint16_t BLACK         = rgb(0x00, 0x00, 0x00);

// --- Colores funcionales -----------------------------------------------------
constexpr uint16_t DESKTOP_TOP    = CHARCOAL_LIGHT;
constexpr uint16_t DESKTOP_BOTTOM = CHARCOAL_DARK;
constexpr uint16_t TASKBAR_BG     = rgb(0x14, 0x14, 0x14);
constexpr uint16_t TASKBAR_TEXT   = GRAY_LIGHT;
constexpr uint16_t SELECTION      = ORANGE;
constexpr uint16_t OK_GREEN       = rgb(0x4C, 0xC0, 0x5A);
constexpr uint16_t WARN_YELLOW    = rgb(0xF2, 0xC2, 0x1D);
constexpr uint16_t ERR_RED        = rgb(0xE0, 0x3A, 0x3A);

// --- Estilos de ventana -------------------------------------------------------
// Tres variantes de la interfaz; se elige en Configuración (o aquí por omisión).
enum class Style : uint8_t {
    Carbon,    // barras carbón con acento naranja (sobrio, por omisión)
    Naranja,   // barras de título naranja de marca, esquinas redondeadas
    Clasico,   // inspirado en el Windows clásico: biseles y ventanas claras
    Moderno,   // tipo Windows 11: plano, esquinas redondeadas, barra centrada
};
constexpr int STYLE_COUNT = 4;
// Función con estático local (compatible con C++11 del toolchain ESP32).
inline Style& style() { static Style s = Style::Moderno; return s; }
inline bool modern() { return style() == Style::Moderno; }

// --- Paleta del estilo Moderno (modo oscuro con acento naranja) ---------------
constexpr uint16_t MD_BASE     = rgb(0x20, 0x20, 0x22);   // fondo de ventana ("Mica")
constexpr uint16_t MD_LAYER    = rgb(0x2B, 0x2B, 0x2E);   // tarjetas / paneles
constexpr uint16_t MD_LAYER_HI = rgb(0x37, 0x37, 0x3B);   // elemento resaltado
constexpr uint16_t MD_STROKE   = rgb(0x3E, 0x3E, 0x42);   // bordes finos
constexpr uint16_t MD_BAR      = rgb(0x1A, 0x1A, 0x1C);   // barra de tareas
constexpr uint16_t MD_TEXT_DIM = rgb(0xA0, 0xA0, 0xA6);

inline uint16_t windowBg() {
    return style() == Style::Clasico ? rgb(0xD4, 0xD0, 0xC8) : style() == Style::Moderno ? MD_BASE : rgb(0x22, 0x22, 0x22);
}
inline uint16_t windowFg() { return style() == Style::Clasico ? BLACK : WHITE; }
inline uint16_t windowFgDim() { return style() == Style::Clasico ? GRAY_DARK : GRAY; }
constexpr uint16_t WINDOW_BG = rgb(0x22, 0x22, 0x22);   // compatibilidad

// --- Medidas -----------------------------------------------------------------
constexpr int SCREEN_W   = 240;
constexpr int SCREEN_H   = 135;
constexpr int TASKBAR_H  = 15;
constexpr int DESKTOP_H  = SCREEN_H - TASKBAR_H;   // área útil sobre la barra
constexpr int ICON_SIZE  = 24;
constexpr int FONT_W     = 6;    // Font0 (5x7 + espaciado)
constexpr int FONT_H     = 8;

}  // namespace theme
