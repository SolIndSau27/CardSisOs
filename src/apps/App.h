/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/App.h — Interfaz común de todas las aplicaciones.
 *
 * Para crear una app nueva:
 *   1. Crea la carpeta src/apps/<MiApp>/ con una clase que herede de App.
 *   2. Implementa onKey() y onDraw() (onOpen/onClose/onTick son opcionales).
 *   3. Regístrala con una línea en src/apps/AppRegistry.cpp.
 */
#pragma once
#include <stdint.h>
#include "core/hal/KeyEvent.h"

#include <M5GFX.h>

struct Rect {
    int16_t x = 0, y = 0, w = 0, h = 0;
};

class App {
public:
    virtual ~App() = default;

    // Ciclo de vida -----------------------------------------------------------
    virtual void onOpen() {}                          // al abrir la ventana
    virtual void onKey(const KeyEvent& e) = 0;        // tecla con la ventana enfocada
    virtual void onDraw(LovyanGFX& g, const Rect& area) = 0;  // dibujar en el área cliente
    virtual void onTick(uint32_t nowMs) { (void)nowMs; }     // ~20 veces/seg.
    virtual void onClose() {}                         // antes de destruir la app

    // Instrumentos y juegos: recibir también las teclas SOLTADAS (KeyEvent::up)
    // y desactivar el clic de teclado del sistema mientras la app está enfocada.
    virtual bool wantsKeyUp() const    { return false; }
    virtual bool wantsKeyClick() const { return true; }

    // true si cerrar la app perdería trabajo (p. ej. texto sin guardar): el
    // sistema no la cierra sola cuando necesita memoria.
    virtual bool hasUnsavedWork() const { return false; }

    // Utilidades para la app --------------------------------------------------
    void requestRedraw()       { _dirty = true; }
    void requestClose()        { _closeRequested = true; }

    // Uso del gestor de ventanas ---------------------------------------------
    bool consumeDirty()        { bool d = _dirty; _dirty = false; return d; }
    bool closeRequested() const{ return _closeRequested; }

private:
    bool _dirty = true;
    bool _closeRequested = false;
};
