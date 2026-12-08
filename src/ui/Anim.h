/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Anim.h — Utilidades de animación.
 *
 * Mientras alguna animación está en curso el kernel dibuja cuadros seguidos
 * (en vez de sólo cuando algo cambia). Cada animación avisa hasta cuándo
 * necesita cuadros con anim::keepAlive().
 */
#pragma once
#include <stdint.h>

namespace anim {

bool enabled();                        // Configuración › Animaciones
void keepAlive(uint32_t untilMs);      // pedir cuadros hasta ese momento
bool active(uint32_t nowMs);           // ¿hay animaciones en curso?

// Progreso 0..1 de una animación que empezó en start y dura dur ms.
float progress(uint32_t start, uint32_t dur, uint32_t now);

inline float easeOut(float t) { float u = 1.f - t; return 1.f - u * u * u; }        // cúbica
inline float easeIn(float t)  { return t * t * t; }
inline float easeOutBack(float t) {                                                   // rebote leve
    const float c1 = 1.4f, c3 = c1 + 1.f;
    float u = t - 1.f;
    return 1.f + c3 * u * u * u + c1 * u * u;
}
inline int lerp(int a, int b, float t) { return a + (int)((b - a) * t + (b > a ? 0.5f : -0.5f)); }

// Valor que persigue a su destino con suavidad (resaltados que se deslizan).
struct Follow {
    float v = 0; bool init = false;
    int step(int target, uint32_t now);      // devuelve el valor actual
    void snap(int target) { v = (float)target; init = true; }
private:
    uint32_t last = 0;
};

}  // namespace anim
