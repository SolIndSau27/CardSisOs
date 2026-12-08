/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/WindowManager.h — Gestor de ventanas.
 *
 * En una pantalla de 240x135 las ventanas se muestran maximizadas sobre el
 * escritorio (como las apps de una tablet con Windows): barra de título de
 * 13 px y área cliente de 240x107. Varias apps pueden estar abiertas a la
 * vez; la barra de tareas y Alt + Tab cambian entre ellas.
 *
 * El orden de foco es "el más reciente primero" (MRU), igual que Windows.
 */
#pragma once
#include <stdint.h>
#include "apps/App.h"
#include "core/hal/KeyEvent.h"

#include <M5GFX.h>
struct AppInfo;

struct Window {
    const AppInfo* info      = nullptr;
    App*           app       = nullptr;
    bool           minimized = false;
    uint32_t       focusSeq  = 0;      // mayor = enfocada más recientemente
};

namespace wm {

constexpr int MAX_WINDOWS = 6;
constexpr int TITLE_H     = 13;

// Memoria interna mínima que debe quedar libre para abrir otra app.
constexpr uint32_t MIN_FREE_HEAP = 40 * 1024;

enum class OpenResult : uint8_t { Opened, Focused, TooMany, NoMemory, NotAvailable };

OpenResult open(const AppInfo& info);      // abre o, si ya está abierta, enfoca
void close(int index);
// Cierra las demás ventanas (salvo keep y las que tienen trabajo sin guardar)
// para liberar memoria. Devuelve cuántas cerró.
int  freeMemory(const App* keep);
void closeFocused();
void minimizeFocused();
void showDesktop();                         // minimiza todas
void focus(int index);                      // restaura y enfoca

int           count();
const Window& at(int index);                // orden de apertura (barra de tareas)
int           focused();                    // índice enfocado o -1 si escritorio
Rect          clientArea();

// Bucle del kernel ----------------------------------------------------------
bool onKey(const KeyEvent& e);              // envía la tecla a la ventana enfocada
void onKeyUp(const KeyEvent& e);            // tecla soltada: a toda app que lo pida
App* focusedApp();                          // nullptr si se ve el escritorio
bool tick(uint32_t nowMs);                  // true si hay que redibujar
bool draw(LovyanGFX& g);                    // true si dibujó una ventana (tapa el escritorio)
bool needsBackdrop();                       // animando: dibujar el escritorio debajo
void drawEffects(LovyanGFX& g);             // ventana que se cierra/minimiza (animación)

// Alt + Tab -------------------------------------------------------------------
bool switching();
void switchNext();                          // primer Alt+Tab o cada Tab extra
void switchCommit();                        // al soltar Alt
void switchCancel();                        // Esc durante Alt + Tab
void drawSwitcher(LovyanGFX& g);

}  // namespace wm
