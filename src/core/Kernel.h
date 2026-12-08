/*
 * SaucedoOS — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Kernel.h — Núcleo del shell: arranque, bucle principal,
 * despacho de eventos y composición de la pantalla (doble buffer).
 */
#pragma once
#include <stdint.h>
#include "core/hal/KeyEvent.h"

#include <M5GFX.h>
struct AppInfo;

namespace kernel {

void begin();                 // arranque completo (splash incluido)
void loop();                  // una iteración del bucle principal

void requestRedraw();
void notify(const char* utf8);          // toast en pantalla
void launch(const AppInfo& app);        // abre la app en una ventana (o la enfoca)

M5Canvas& canvas();
uint32_t  fps();                         // cuadros dibujados en el último segundo

}  // namespace kernel
