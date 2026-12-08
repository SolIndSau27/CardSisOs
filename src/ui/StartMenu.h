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
#include "Anim.h"
struct AppInfo;

class StartMenu {
public:
    enum class Action : uint8_t { None, Close, Launch, ShowDesktop, Settings, Reboot };

    void open();
    void close();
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
    void rebuildModern();
    Action onKeyModern(const KeyEvent& e);
    void drawModern(LovyanGFX& g);
    void navTo(int dir);                 // transición al entrar/salir de carpeta

    static constexpr int MAX_ENTRIES = 40;
    Entry  _e[MAX_ENTRIES];
    int    _n = 0;
    int    _sel = 0;
    int    _scroll = 0;
    bool   _open = false;
    int8_t _folder = -1;            // categoría abierta o -1 en la raíz
    char   _filter[16] = "";
    const AppInfo* _launch = nullptr;
    // Animación
    bool     _closing = false;
    uint32_t _openStart = 0, _closeStart = 0, _navStart = 0;
    int8_t   _navDir = 0;
    int      _rowScroll = 0;            // estilo Moderno: primera fila visible
    anim::Follow _hlX, _hlY;            // resaltado que se desliza
};
