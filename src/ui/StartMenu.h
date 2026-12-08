/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/StartMenu.h — Menú Inicio.
 *
 * Carpetas por categoría (Sistema, Aplicaciones, Juegos y música,
 * Industrial) y acciones del sistema. Enter o → abre una carpeta; ←, Esc o
 * Backspace regresa. Escribir letras busca en todas las apps, como en Windows.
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
    enum class Kind : uint8_t { App, Folder, Back, Action };
    struct Entry {
        Kind    kind;
        int8_t  index;      // app del registro o categoría (carpeta)
        Action  action;     // si kind == Action
        bool    sepBefore;  // línea separadora encima
    };
    void rebuild();

    static constexpr int MAX_ENTRIES = 24;
    Entry  _e[MAX_ENTRIES];
    int    _n = 0;
    int    _sel = 0;
    int    _scroll = 0;
    bool   _open = false;
    int8_t _folder = -1;            // categoría abierta o -1 en la raíz
    char   _filter[16] = "";
    const AppInfo* _launch = nullptr;
};
