/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Toast.h — Notificación breve sobre la barra de tareas.
 */
#pragma once
#include <stdint.h>

#include <M5GFX.h>

class Toast {
public:
    void show(const char* utf8, uint32_t durationMs = 1800);
    bool visible(uint32_t nowMs) const { return _until && (int32_t)(_until - nowMs) > 0; }
    // true si el toast acaba de expirar (para redibujar sin él)
    bool expired(uint32_t nowMs);
    void draw(LovyanGFX& g, uint32_t nowMs);

private:
    char     _text[64] = "";
    uint32_t _until = 0;
    uint32_t _shown = 0;
};
