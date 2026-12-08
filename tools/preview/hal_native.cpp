/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * tools/preview/hal_native.cpp — HAL falsa para renderizar la UI en una PC.
 * Demuestra que la UI depende sólo de la HAL, no del hardware.
 */
#include "core/hal/Hal.h"
#include "core/Clock.h"
#include <Arduino.h>
#include <stdio.h>

static uint32_t g_now = 0;
uint32_t millis() { return g_now; }
void delay(uint32_t ms) { g_now += ms; }
void preview_setTime(uint32_t t) { g_now = t; }

namespace hal {
static BoardConfig b{Model::CardputerADV, "Cardputer ADV (PC)", 0,0,0,0, 0,0, 0, true, true};
void begin() {}
void update() {}
Model model() { return b.model; }
const BoardConfig& board() { return b; }
int batteryLevel() { return 87; }
bool isCharging() { return false; }
float batteryVoltage() { return 4.0f; }
bool pollKey(KeyEvent&) { return false; }
bool anyKeyHeld() { return false; }
void beep(uint16_t, uint16_t) {}
void clickSound() {}
}

namespace sysclock {
bool isValid() { return true; }
void formatHHMM(char* o, size_t n) { snprintf(o, n, "14:05"); }
void formatDate(char* o, size_t n) { snprintf(o, n, "08/12/2026"); }
}
