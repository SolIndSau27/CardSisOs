/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Icons.h — Íconos vectoriales de 24x24 (y miniatura 12x12).
 * Dibujados con primitivas: no ocupan flash como bitmaps y escalan.
 */
#pragma once
#include <stdint.h>

#include <M5GFX.h>

namespace ui {

enum class Icon : uint8_t {
    Files, Notepad, Settings, Terminal, Calculator, TaskManager, About,
    SerialMonitor, Modbus, Sensor, Folder, File, Generic, Accordion, Network,
    Store, Game, Script, Clock, Weather,
};

// Dibuja el ícono con su esquina superior izquierda en (x, y). size: 24 o 12.
void drawIcon(LovyanGFX& g, Icon icon, int x, int y, int size = 24);

}  // namespace ui
