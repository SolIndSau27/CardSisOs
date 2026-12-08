/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * main.cpp — Punto de entrada de Arduino. Toda la lógica vive en el kernel.
 */
#include <Arduino.h>
#include "core/Kernel.h"

void setup() {
    kernel::begin();
}

void loop() {
    kernel::loop();
}
