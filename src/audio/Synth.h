/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * audio/Synth.h — Sintetizador por tablas de onda sobre los 8 canales del
 * altavoz.
 *
 * Truco para sonar "lleno" gastando un solo canal por nota: la tabla de la
 * melodía guarda CYCLES ciclos de la voz principal y, en la misma tabla,
 * voces con CYCLES±1 ciclos (desafinadas ±13 cents, el "musette" de un
 * acordeón) o CYCLES/2 (una octava abajo). El altavoz repite la tabla
 * completa a freq/CYCLES veces por segundo, así que todas las voces quedan
 * afinadas y batiendo juntas sin ocupar más canales.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace synth {

constexpr int CYCLES      = 128;                 // ciclos de la voz principal
constexpr int SAMPLES     = 24;                  // muestras por ciclo (hasta el armónico 11)
constexpr int MEL_LEN     = CYCLES * SAMPLES;    // 3072 bytes
constexpr int BASS_LEN    = 64;                  // un ciclo, para bajos y acordes

int           presetCount();
const char*   presetName(int i);

// Genera las tablas del sonido i (tarda unos milisegundos).
void build(int preset, uint8_t* melody /*MEL_LEN*/, uint8_t* bass /*BASS_LEN*/);

float midiToHz(float midi);

// Asignador de voces: cada nota sonando pertenece a un "dueño" (el botón
// que la tocó). Si no hay canal libre se roba la nota más vieja.
class Voices {
public:
    // Toca una nota en un canal libre (o robado). Devuelve el canal.
    int  play(int owner, float hz, const uint8_t* wave, size_t len, uint8_t vol);
    void retune(int owner, float hz, const uint8_t* wave, size_t len, uint8_t vol);
    void release(int owner);
    void releaseAll();
    bool any() const;
private:
    struct V { int owner = -1; uint32_t seq = 0; };
    V        _v[8];
    uint32_t _seq = 0;
};

}  // namespace synth
