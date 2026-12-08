/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/hal/Input.h — Traductor teclado físico -> KeyEvent (uso interno HAL).
 */
#pragma once
#include <stdint.h>
#include "KeyEvent.h"

namespace hal {
namespace input {

void begin();
void update(uint32_t nowMs);
bool poll(KeyEvent& out);
bool anyHeld();

}  // namespace input
}  // namespace hal
