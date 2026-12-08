/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/hal/Hal.h — Capa de abstracción de hardware (HAL).
 *
 * Único lugar del sistema que conoce el modelo de Cardputer.
 * El resto del código (kernel, UI, apps) sólo usa estas funciones.
 *
 *   Cardputer original : teclado matriz GPIO (74HC138), bocina NS4168.
 *   Cardputer ADV v1.1 : teclado TCA8418 (I2C), códec ES8311, IMU.
 *
 * La detección es automática (M5Unified lee el hardware al arrancar),
 * así que un mismo firmware sirve para ambos modelos.
 */
#pragma once
#include <stdint.h>
#include "KeyEvent.h"

#include <M5GFX.h>

namespace hal {

enum class Model : uint8_t { Unknown, Cardputer, CardputerADV };

// Pines y capacidades que dependen del modelo.
struct BoardConfig {
    Model       model;
    const char* name;
    int8_t      sdSck, sdMiso, sdMosi, sdCs;
    int8_t      groveSda, groveScl;     // Puerto Grove (Port.A)
    int8_t      irTx;
    bool        hasImu;
    bool        hasAudioCodec;          // ES8311 en ADV
};

// --- Ciclo de vida -----------------------------------------------------------
void begin();                 // inicializa M5, pantalla, teclado, audio
void update();                // llamar una vez por ciclo del kernel
Model model();
const BoardConfig& board();

// --- Pantalla ----------------------------------------------------------------
LovyanGFX& display();
void     setBrightness(uint8_t level);   // 0..255
uint8_t  brightness();
void     setRotation(uint8_t r);         // 0..3 (1 y 3 = horizontal)
uint8_t  rotation();

// --- Audio -------------------------------------------------------------------
void     setVolume(uint8_t level);       // 0..255
uint8_t  volume();
void     beep(uint16_t freqHz = 2000, uint16_t ms = 30);
void     clickSound();                   // retroalimentación al teclear

// --- Energía -----------------------------------------------------------------
int      batteryLevel();                 // 0..100, -1 si no disponible
bool     isCharging();
float    batteryVoltage();               // V

// --- Teclado -----------------------------------------------------------------
bool     pollKey(KeyEvent& out);         // true si había un evento pendiente
bool     anyKeyHeld();

// --- Almacenamiento ----------------------------------------------------------
bool     sdMount();                      // monta la microSD (idempotente)
bool     sdMounted();
void     sdUnmount();

// --- Sistema -----------------------------------------------------------------
uint32_t freeHeap();
uint32_t totalHeap();
uint32_t minFreeHeap();
void     reboot();

}  // namespace hal
