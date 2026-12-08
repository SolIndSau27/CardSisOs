/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/hal/Hal.cpp — Implementación de la HAL sobre M5Unified/M5Cardputer.
 */
#include "Hal.h"
#include "Input.h"

#include <M5Cardputer.h>
#include <SD.h>
#include <SPI.h>
#include <esp_heap_caps.h>

namespace hal {

// Tabla de modelos. Los pines de microSD, Grove e IR son iguales en ambas
// versiones; lo que cambia es el teclado (lo resuelve M5Cardputer) y el audio
// (lo resuelve M5Unified con el ES8311 en el ADV).
static const BoardConfig kBoards[] = {
    { Model::Unknown,      "Desconocido",     40, 39, 14, 12,  2, 1, 44, false, false },
    { Model::Cardputer,    "Cardputer",       40, 39, 14, 12,  2, 1, 44, false, false },
    { Model::CardputerADV, "Cardputer ADV",   40, 39, 14, 12,  2, 1, 44, true,  true  },
};

static const BoardConfig* s_board = &kBoards[0];
static uint8_t  s_brightness = 128;
static uint8_t  s_volume     = 96;
static bool     s_sdMounted  = false;
static SPIClass s_sdSpi(HSPI);

// Caché de batería: leer el ADC en cada cuadro es innecesario.
static int      s_batLevel   = -1;
static float    s_batVolt    = 0;
static bool     s_charging   = false;
static uint32_t s_batLastMs  = 0;

static void refreshBattery(bool force) {
    uint32_t now = millis();
    if (!force && now - s_batLastMs < 5000) return;
    s_batLastMs = now;
    s_batLevel  = M5.Power.getBatteryLevel();
    s_batVolt   = M5.Power.getBatteryVoltage() / 1000.0f;
    s_charging  = M5.Power.isCharging() == m5::Power_Class::is_charging;
}

void begin() {
    auto cfg = M5.config();
    cfg.serial_baudrate = 115200;
    cfg.internal_spk    = true;
    cfg.internal_mic    = false;   // el micrófono comparte I2S; se activa bajo demanda
    M5Cardputer.begin(cfg, true);

    switch (M5.getBoard()) {
        case m5::board_t::board_M5Cardputer:    s_board = &kBoards[1]; break;
        case m5::board_t::board_M5CardputerADV: s_board = &kBoards[2]; break;
        default:                                s_board = &kBoards[0]; break;
    }

    // En el Cardputer ADV la imagen sale girada con la rotación 1 de los
    // ejemplos de M5Stack; la rotación 0 (90° a la izquierda) la deja derecha.
    M5.Display.setRotation(0);
    M5.Display.setBrightness(s_brightness);
    M5.Speaker.setVolume(s_volume);

    input::begin();
    refreshBattery(true);
}

void update() {
    M5Cardputer.update();
    input::update(millis());
    refreshBattery(false);
}

Model model() { return s_board->model; }
const BoardConfig& board() { return *s_board; }

LovyanGFX& display() { return M5.Display; }

void setBrightness(uint8_t level) {
    s_brightness = level;
    M5.Display.setBrightness(level);
}
uint8_t brightness() { return s_brightness; }

void setVolume(uint8_t level) {
    s_volume = level;
    M5.Speaker.setVolume(level);
}
uint8_t volume() { return s_volume; }

void beep(uint16_t freqHz, uint16_t ms) {
    if (s_volume == 0) return;
    M5.Speaker.tone(freqHz, ms);
}

void clickSound() { beep(4000, 8); }

void toneWave(int ch, float freq, const uint8_t* wave, size_t len, uint8_t chVol) {
    if (ch < 0 || ch >= AUDIO_CHANNELS) return;
    M5.Speaker.setChannelVolume(ch, chVol);
    M5.Speaker.tone(freq, UINT32_MAX, ch, true, wave, len, false);
}
void toneStop(int ch)  { if (ch >= 0 && ch < AUDIO_CHANNELS) M5.Speaker.stop(ch); }
void toneStopAll()     { for (int c = 0; c < AUDIO_CHANNELS; ++c) M5.Speaker.stop(c); }

int   batteryLevel()   { return s_batLevel; }
bool  isCharging()     { return s_charging; }
float batteryVoltage() { return s_batVolt; }

bool pollKey(KeyEvent& out) { return input::poll(out); }
bool anyKeyHeld()           { return input::anyHeld(); }

bool sdMount() {
    if (s_sdMounted) return true;
    const BoardConfig& b = *s_board;
    s_sdSpi.begin(b.sdSck, b.sdMiso, b.sdMosi, b.sdCs);
    // Algunas tarjetas no responden a la primera o no aguantan 25 MHz:
    // se reintenta más despacio.
    const uint32_t freqs[] = {25000000, 10000000, 4000000};
    for (uint32_t f : freqs) {
        s_sdMounted = SD.begin(b.sdCs, s_sdSpi, f);
        if (s_sdMounted) break;
        SD.end();
        delay(50);
    }
    return s_sdMounted;
}
bool sdMounted() { return s_sdMounted; }

static const void* s_groveOwner = nullptr;
static const char* s_groveName  = "";
bool groveAcquire(const void* owner, const char* name) {
    if (s_groveOwner && s_groveOwner != owner) return false;
    s_groveOwner = owner;
    s_groveName = name;
    return true;
}
void groveRelease(const void* owner) {
    if (s_groveOwner == owner) { s_groveOwner = nullptr; s_groveName = ""; }
}
const char* groveOwnerName() { return s_groveName; }
void sdUnmount() {
    if (!s_sdMounted) return;
    SD.end();
    s_sdMounted = false;
}

uint32_t freeHeap()    { return heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
uint32_t totalHeap()   { return heap_caps_get_total_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }
uint32_t minFreeHeap() { return heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); }

void reboot() {
    M5.Display.fillScreen(0);
    delay(50);
    ESP.restart();
}

}  // namespace hal
