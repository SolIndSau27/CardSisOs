/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/StartMenu.h — Menú Inicio.
 *
 * Lista de apps agrupadas por categoría y acciones del sistema. Escribir
 * letras filtra la lista (búsqueda), como en Windows.
 */
#pragma once
#include <stdint.h>
#include "core/hal/KeyEvent.h"

#include <M5GFX.h>
struct AppInfo;

class StartMenu {
public:
    enum class Action : uint8_t { None, Close, Launch, ShowDesktop, Settings, Reboot };

    void open();
    void close()            { _open = false; }
    bool isOpen() const     { return _open; }

    // Procesa una tecla. Si devuelve Action::Launch, app() indica cuál.
    Action onKey(const KeyEvent& e);
    const AppInfo* app() const { return _launch; }

    void draw(LovyanGFX& g);

    static constexpr int W = 172;

private:
    struct Entry {
        int8_t  appIndex;   // >= 0: app del registro
        Action  action;     // si appIndex < 0
        bool    sepBefore;  // línea separadora encima
    };
    void rebuild();

    static constexpr int MAX_ENTRIES = 24;
    Entry  _e[MAX_ENTRIES];
    int    _n = 0;
    int    _sel = 0;
    int    _scroll = 0;
    bool   _open = false;
    char   _filter[16] = "";
    const AppInfo* _launch = nullptr;
};
