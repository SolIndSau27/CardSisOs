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

// --- Audio -------------------------------------------------------------------
void     setVolume(uint8_t level);       // 0..255
uint8_t  volume();
void     beep(uint16_t freqHz = 2000, uint16_t ms = 30);
void     clickSound();                   // retroalimentación al teclear

// Síntesis: 8 canales que se mezclan. Cada canal repite una forma de onda
// (8 bits sin signo, un ciclo) a la frecuencia pedida hasta toneStop().
constexpr int AUDIO_CHANNELS = 8;
void     toneWave(int channel, float freqHz, const uint8_t* wave, size_t len, uint8_t channelVolume);
void     toneStop(int channel);
void     toneStopAll();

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

// --- Puerto Grove (G2 / G1) -------------------------------------------------------
// Una sola app a la vez puede usarlo (UART o I2C). acquire() devuelve false si
// otra app lo tiene; name es el título que se muestra en el aviso.
bool        groveAcquire(const void* owner, const char* name);
void        groveRelease(const void* owner);
const char* groveOwnerName();       // "" si está libre

// --- Sistema -----------------------------------------------------------------
uint32_t freeHeap();
uint32_t totalHeap();
uint32_t minFreeHeap();
void     reboot();

}  // namespace hal
