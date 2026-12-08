/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * audio/Synth.cpp
 */
#include "Synth.h"
#include "core/hal/Hal.h"
#include <math.h>
#include <string.h>

namespace synth {

namespace {

// Timbres: amplitud de los armónicos 1..11.
const float kReed[11]   = {1.0f, .80f, .62f, .52f, .42f, .35f, .28f, .22f, .17f, .13f, .10f};
const float kBando[11]  = {1.0f, .55f, .45f, .25f, .22f, .12f, .10f, .06f, .05f, .03f, .02f};
const float kOrgan[11]  = {1.0f, .70f, .45f, .50f, 0.0f, .35f, 0.0f, .30f, 0.0f, 0.0f, 0.0f};
const float kSaw[11]    = {1.0f, .50f, .33f, .25f, .20f, .17f, .14f, .12f, .11f, .10f, .09f};
const float kSquare[11] = {1.0f, 0.0f, .33f, 0.0f, .20f, 0.0f, .14f, 0.0f, .11f, 0.0f, .09f};

struct Voice { int cycles; const float* spec; float amp; };

struct Def {
    const char* name;
    Voice       mel[3];      // cycles = 0: sin voz
    const float* bassSpec;
};

const Def kDefs[] = {
    // nombre               voces de la melodía (ciclos en la tabla)                          bajos
    {"Acordeón norteño", {{CYCLES, kReed, 1.f}, {CYCLES + 1, kReed, .8f}, {CYCLES - 1, kReed, .8f}}, kReed},
    {"Acordeón seco",    {{CYCLES, kReed, 1.f}, {0, nullptr, 0}, {0, nullptr, 0}},                    kReed},
    {"Bandoneón",        {{CYCLES, kBando, 1.f}, {CYCLES / 2, kBando, .8f}, {CYCLES + 1, kBando, .35f}}, kBando},
    {"Órgano",           {{CYCLES, kOrgan, 1.f}, {CYCLES / 2, kOrgan, .6f}, {0, nullptr, 0}},         kOrgan},
    {"Sintetizador",     {{CYCLES, kSaw, 1.f}, {CYCLES + 1, kSaw, .9f}, {CYCLES - 1, kSaw, .9f}},     kSaw},
    {"Chiptune",         {{CYCLES, kSquare, 1.f}, {0, nullptr, 0}, {0, nullptr, 0}},                  kSquare},
};
constexpr int N_DEFS = sizeof(kDefs) / sizeof(kDefs[0]);

// Llena out[len] con la suma de voces y normaliza a 8 bits sin signo.
void render(const Voice* voices, int nv, uint8_t* out, int len, float* tmp) {
    for (int i = 0; i < len; ++i) tmp[i] = 0;
    for (int v = 0; v < nv; ++v) {
        const Voice& vc = voices[v];
        if (!vc.cycles) continue;
        for (int h = 1; h <= 11; ++h) {
            float a = vc.spec[h - 1] * vc.amp;
            if (a == 0 || (long)h * vc.cycles * 2 >= len) continue;   // sobre Nyquist
            const float w = 2.f * (float)M_PI * h * vc.cycles / len;
            for (int i = 0; i < len; ++i) tmp[i] += a * sinf(w * i);
        }
    }
    float peak = 1e-6f;
    for (int i = 0; i < len; ++i) { float m = fabsf(tmp[i]); if (m > peak) peak = m; }
    for (int i = 0; i < len; ++i) {
        int s = 128 + (int)lroundf(tmp[i] * 120.f / peak);
        out[i] = (uint8_t)(s < 0 ? 0 : s > 255 ? 255 : s);
    }
}

}  // namespace

int         presetCount()       { return N_DEFS; }
const char* presetName(int i)   { return kDefs[(i % N_DEFS + N_DEFS) % N_DEFS].name; }

void build(int preset, uint8_t* melody, uint8_t* bass) {
    const Def& d = kDefs[(preset % N_DEFS + N_DEFS) % N_DEFS];
    float* tmp = new float[MEL_LEN];
    render(d.mel, 3, melody, MEL_LEN, tmp);
    Voice b{1, d.bassSpec, 1.f};
    render(&b, 1, bass, BASS_LEN, tmp);
    delete[] tmp;
}

float midiToHz(float midi) { return 440.f * powf(2.f, (midi - 69.f) / 12.f); }

int Voices::play(int owner, float hz, const uint8_t* wave, size_t len, uint8_t vol) {
    int ch = -1;
    for (int c = 0; c < hal::AUDIO_CHANNELS; ++c) if (_v[c].owner < 0) { ch = c; break; }
    if (ch < 0) {                                // robar la más vieja
        ch = 0;
        for (int c = 1; c < hal::AUDIO_CHANNELS; ++c) if (_v[c].seq < _v[ch].seq) ch = c;
    }
    _v[ch].owner = owner;
    _v[ch].seq = ++_seq;
    hal::toneWave(ch, hz, wave, len, vol);
    return ch;
}

void Voices::retune(int owner, float hz, const uint8_t* wave, size_t len, uint8_t vol) {
    for (int c = 0; c < hal::AUDIO_CHANNELS; ++c)
        if (_v[c].owner == owner) { hal::toneWave(c, hz, wave, len, vol); return; }
}

void Voices::release(int owner) {
    for (int c = 0; c < hal::AUDIO_CHANNELS; ++c)
        if (_v[c].owner == owner) { hal::toneStop(c); _v[c].owner = -1; }
}

void Voices::releaseAll() {
    hal::toneStopAll();
    for (auto& v : _v) v.owner = -1;
}

bool Voices::any() const {
    for (const auto& v : _v) if (v.owner >= 0) return true;
    return false;
}

}  // namespace synth
