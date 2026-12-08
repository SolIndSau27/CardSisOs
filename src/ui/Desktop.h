/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Desktop.h — Escritorio: fondo de marca + cuadrícula de íconos.
 */
#pragma once
#include "core/hal/KeyEvent.h"

#include <M5GFX.h>
struct AppInfo;

class Desktop {
public:
    void begin();
    void draw(LovyanGFX& g);

    // Devuelve la app a abrir si se pulsó Enter, o nullptr.
    const AppInfo* onKey(const KeyEvent& e, bool& handled);

    const AppInfo* selected() const;

private:
    static constexpr int COLS = 4;
    static constexpr int ROWS = 2;
    static constexpr int MAX_ICONS = 16;

    void drawWallpaper(LovyanGFX& g);

    int _items[MAX_ICONS];     // índices en el registro de apps
    int _count = 0;
    int _sel = 0;
    int _page = 0;             // páginas si hay más íconos que celdas
};
