/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Accordion/AccordionApp.cpp
 *
 * Teclado del Cardputer como acordeón de 3 hileras (31 botones) y 12 bajos:
 *
 *   1 2 3 4 5 6 7 8 9 0 - =    bajos: pares bajo/acorde de I IV V bVII vi II
 *    q w e r t y u i o p       hilera 1  (primer tono, p. ej. Sol)
 *    a s d f g h j k l ; '     hilera 2  (cuarta arriba, p. ej. Do)
 *     z x c v b n m , . /      hilera 3  (séptima menor, p. ej. Fa)
 *   Espacio sostenido = ABRIR el fuelle; suelto = CERRAR.
 *   Como en uno real, el botón 1 (el más grave) es el de la derecha: P, ' y /.
 *
 * Es bisonoro como uno de verdad: cada botón da una nota al cerrar y otra al
 * abrir. Tab cambia de tono (12 tonos), Fn+, / Fn+/ cambian el sonido y
 * Fn+; / Fn+. suben o bajan una octava.
 */
#include "AccordionApp.h"
#include "core/Theme.h"
#include "core/hal/Hal.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

namespace {

// Tonos: nota (0 = Do) de la hilera 1; las otras dos van una cuarta y una
// séptima menor arriba (G-C-F, F-Bb-Eb, ...).
struct Tuning { int pc; const char* name; };
const Tuning kTunings[] = {
    {7, "Sol GCF"},    {5, "Fa FBbEb"},   {4, "Mi EAD"},     {9, "La ADG"},
    {10, "Sib BbEbAb"}, {0, "Do CFBb"},   {2, "Re DGC"},     {3, "Mib EbAbDb"},
    {8, "Lab AbDbGb"}, {1, "Reb DbGbB"},  {11, "Si BEA"},    {6, "Fa# F#BE"},
};
constexpr int N_TUNINGS = sizeof(kTunings) / sizeof(kTunings[0]);

// Notas de cada botón respecto a la tónica de su hilera.
const int8_t kPush[11] = {-5, 0, 4, 7, 12, 16, 19, 24, 28, 31, 36};   // cerrando
const int8_t kPull[11] = {-1, 2, 5, 9, 11, 14, 17, 21, 23, 26, 29};   // abriendo
const int    kRowLen[3] = {10, 11, 10};
const int    kRowShift[3] = {0, 5, 10};

const char* const kRowKeys[3]  = {"qwertyuiop", "asdfghjkl;'", "zxcvbnm,./"};
const char* const kRowShift_[3] = {"QWERTYUIOP", "ASDFGHJKL:\"", "ZXCVBNM<>?"};
const char  kBassKeys[]  = "1234567890-=";
const char  kBassShift[] = "!@#$%^&*()_+";

// Bajos: grado (semitonos sobre la tónica de la hilera 1) y si es menor.
struct BassDef { int deg; bool minor; };
const BassDef kBass[6] = {{0, false}, {5, false}, {7, false}, {10, false}, {9, true}, {2, false}};

const char* const kNoteNames[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};

// Persisten mientras el equipo esté encendido.
int s_tuning = 0;
int s_sound  = 0;
int s_octave = 0;

constexpr uint8_t VOL_MEL   = 150;
constexpr uint8_t VOL_BASS  = 120;
constexpr uint8_t VOL_CHORD = 70;

inline int ownerMel(int row, int btn) { return row * 16 + btn; }
inline int ownerBass(int btn, int n)  { return 100 + btn * 4 + n; }

bool findKey(char c, int& row, int& btn, int& bass) {
    row = btn = bass = -1;
    if (c == 0) return false;
    for (int r = 0; r < 3; ++r) {
        const char* p = strchr(kRowKeys[r], c);
        if (!p) p = strchr(kRowShift_[r], c);
        if (p) {
            // Como en un acordeón real, el botón 1 (el más grave) queda a la derecha.
            int pos = (int)(p - (strchr(kRowKeys[r], c) ? kRowKeys[r] : kRowShift_[r]));
            row = r; btn = kRowLen[r] - 1 - pos;
            return true;
        }
    }
    const char* p = strchr(kBassKeys, c);
    if (p) { bass = (int)(p - kBassKeys); return true; }
    p = strchr(kBassShift, c);
    if (p) { bass = (int)(p - kBassShift); return true; }
    return false;
}

int wrapPc(int v) { return ((v % 12) + 12) % 12; }

}  // namespace

// --- Notas -------------------------------------------------------------------

int AccordionApp::melodyNote(int row, int btn, bool open) const {
    int pc = wrapPc(kTunings[s_tuning].pc + kRowShift[row]);
    int tonic = 60 + wrapPc(pc - 60);             // entre Do4 y Si4
    return tonic + (open ? kPull[btn] : kPush[btn]) + 12 * s_octave;
}

void AccordionApp::bassNotes(int btn, int* out, int& n) const {
    const BassDef& b = kBass[btn / 2];
    int root = wrapPc(kTunings[s_tuning].pc + b.deg);
    int oct = 12 * (s_octave < 0 ? s_octave : 0);
    if ((btn & 1) == 0) {                          // bajo: octava 3
        out[0] = 48 + root + oct; n = 1;
    } else {                                       // acorde: tríada en la octava 4
        int r = 60 + root + oct;
        out[0] = r; out[1] = r + (b.minor ? 3 : 4); out[2] = r + 7; n = 3;
    }
}

// --- Ciclo de vida -----------------------------------------------------------

void AccordionApp::onOpen() {
    synth::build(s_sound, _mel, _bass);
    _lastTick = millis();
}

void AccordionApp::onClose() { stopAll(); }

void AccordionApp::stopAll() {
    _voices.releaseAll();
    memset(_held, 0, sizeof(_held));
    memset(_bassHeld, 0, sizeof(_bassHeld));
}

void AccordionApp::changeSound(int d) {
    stopAll();
    s_sound = (s_sound + d + synth::presetCount()) % synth::presetCount();
    synth::build(s_sound, _mel, _bass);
}

void AccordionApp::pressMelody(int row, int btn) {
    _held[row][btn] = true;
    float hz = synth::midiToHz((float)melodyNote(row, btn, _open)) / synth::CYCLES;
    _voices.play(ownerMel(row, btn), hz, _mel, synth::MEL_LEN, VOL_MEL);
}

void AccordionApp::pressBass(int btn) {
    _bassHeld[btn] = true;
    int notes[3], n = 0;
    bassNotes(btn, notes, n);
    for (int i = 0; i < n; ++i)
        _voices.play(ownerBass(btn, i), synth::midiToHz((float)notes[i]), _bass, synth::BASS_LEN,
                     n == 1 ? VOL_BASS : VOL_CHORD);
}

// Al cambiar el sentido del fuelle, los botones sostenidos cambian de nota.
void AccordionApp::setBellows(bool open) {
    if (open == _open) return;
    _open = open;
    for (int r = 0; r < ROWS; ++r)
        for (int b = 0; b < kRowLen[r]; ++b)
            if (_held[r][b]) {
                float hz = synth::midiToHz((float)melodyNote(r, b, _open)) / synth::CYCLES;
                _voices.retune(ownerMel(r, b), hz, _mel, synth::MEL_LEN, VOL_MEL);
            }
    requestRedraw();
}

void AccordionApp::onKey(const KeyEvent& e) {
    if (e.repeat) return;

    if (e.up) {
        if (e.key != Key::Char) return;
        if (e.ch == ' ') { setBellows(false); return; }
        int row, btn, bass;
        if (!findKey(e.ch, row, btn, bass)) return;
        if (row >= 0 && _held[row][btn]) {
            _held[row][btn] = false;
            _voices.release(ownerMel(row, btn));
        } else if (bass >= 0 && _bassHeld[bass]) {
            _bassHeld[bass] = false;
            for (int i = 0; i < 3; ++i) _voices.release(ownerBass(bass, i));
        }
        requestRedraw();
        return;
    }

    switch (e.key) {
        case Key::Esc:   requestClose(); return;
        case Key::Tab:
            stopAll();
            s_tuning = (s_tuning + (e.has(mods::Shift) ? N_TUNINGS - 1 : 1)) % N_TUNINGS;
            requestRedraw();
            return;
        case Key::Up:    if (s_octave < 1)  { stopAll(); ++s_octave; requestRedraw(); } return;
        case Key::Down:  if (s_octave > -2) { stopAll(); --s_octave; requestRedraw(); } return;
        case Key::Left:  changeSound(-1); requestRedraw(); return;
        case Key::Right: changeSound(+1); requestRedraw(); return;
        case Key::Char:  break;
        default:         return;
    }
    if (e.has(mods::Ctrl) || e.has(mods::Alt) || e.has(mods::Fn)) return;

    if (e.ch == ' ') { setBellows(true); return; }
    int row, btn, bass;
    if (!findKey(e.ch, row, btn, bass)) return;
    if (row >= 0 && !_held[row][btn]) pressMelody(row, btn);
    else if (bass >= 0 && !_bassHeld[bass]) pressBass(bass);
    requestRedraw();
}

void AccordionApp::onTick(uint32_t now) {
    float dt = (now - _lastTick) / 1000.f;
    _lastTick = now;
    float target = _open ? 1.f : 0.f;
    if (_bellows != target) {
        float step = dt * 4.f;
        if (_bellows < target) _bellows = _bellows + step > target ? target : _bellows + step;
        else                   _bellows = _bellows - step < target ? target : _bellows - step;
        requestRedraw();
    }
}

// --- Dibujo ------------------------------------------------------------------

namespace {
constexpr uint16_t K_BG      = theme::rgb(0x1E, 0x1E, 0x22);
constexpr uint16_t K_RED     = theme::rgb(0xB0, 0x1E, 0x24);
constexpr uint16_t K_RED_D   = theme::rgb(0x70, 0x10, 0x14);
constexpr uint16_t K_PEARL   = theme::rgb(0xEC, 0xE6, 0xDA);
constexpr uint16_t K_GREEN   = theme::rgb(0x3C, 0xB4, 0x5A);
}

void AccordionApp::onDraw(LovyanGFX& g, const Rect& a) {
    const int x0 = a.x, y0 = a.y;
    g.fillRect(a.x, a.y, a.w, a.h, K_BG);

    // Encabezado: tono, sonido, octava y sentido del fuelle.
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, kTunings[s_tuning].name, x0 + 3, y0 + 6);
    g.setTextColor(theme::GRAY_LIGHT);
    char snd[40];
    if (s_octave) snprintf(snd, sizeof(snd), "%s %+d", synth::presetName(s_sound), s_octave);
    else          snprintf(snd, sizeof(snd), "%s", synth::presetName(s_sound));
    ui::drawTextFit(g, snd, x0 + 70, y0 + 6, 118);
    g.fillRoundRect(x0 + a.w - 46, y0 + 1, 44, 11, 3, _open ? K_GREEN : theme::ORANGE_DARK);
    g.setTextDatum(lgfx::textdatum_t::middle_center);
    g.setTextColor(theme::WHITE);
    ui::drawText(g, _open ? "ABRE" : "CIERRA", x0 + a.w - 24, y0 + 7);
    g.drawFastHLine(x0, y0 + 13, a.w, theme::GRAY_DARK);

    // Bajos (lado izquierdo): 6 filas de bajo + acorde.
    const int by = y0 + 17, bh = 12, bs = 13;
    for (int i = 0; i < BASS_BTN; ++i) {
        int r = i / 2, c = i & 1;
        int bx = x0 + 2 + c * 24, yy = by + r * bs;
        bool on = _bassHeld[i];
        g.fillRoundRect(bx, yy, 22, bh, 3, on ? theme::ORANGE : (c ? theme::CHARCOAL_LIGHT : K_PEARL));
        const BassDef& b = kBass[r];
        char lab[5];
        snprintf(lab, sizeof(lab), "%s%s", kNoteNames[wrapPc(kTunings[s_tuning].pc + b.deg)], (c && b.minor) ? "m" : "");
        g.setTextColor(on ? theme::WHITE : (c ? theme::WHITE : theme::BLACK));
        ui::drawText(g, lab, bx + 11, yy + bh / 2 + 1);
    }

    // Fuelle: pliegues que se separan al abrir.
    const int fx = x0 + 51, fw = 18, fy = by, fh = 6 * bs - 1;
    g.fillRect(fx, fy, fw, fh, K_RED_D);
    int folds = 6;
    float gap = 1.5f + _bellows * 1.6f;
    float total = gap * (folds - 1);
    for (int k = 0; k < folds; ++k) {
        int xx = fx + fw / 2 + (int)lroundf(-total / 2 + k * gap);
        g.drawFastVLine(xx, fy + 1, fh - 2, k & 1 ? K_RED : theme::rgb(0xE0, 0x60, 0x50));
    }
    g.drawRect(fx, fy, fw, fh, theme::BLACK);

    // Botones de melodía.
    const int kx = x0 + 79, sp = 15, rad = 7;
    const int rowY[3] = {y0 + 25, y0 + 52, y0 + 79};
    for (int r = 0; r < ROWS; ++r) {
        int off = kRowLen[r] == 11 ? 0 : 7;
        for (int b = 0; b < kRowLen[r]; ++b) {
            int pos = kRowLen[r] - 1 - b;              // botón 1 a la derecha
            int cx = kx + off + pos * sp, cy = rowY[r];
            bool on = _held[r][b];
            g.fillCircle(cx, cy, rad, on ? theme::ORANGE : K_PEARL);
            g.drawCircle(cx, cy, rad, on ? theme::ORANGE_LIGHT : theme::GRAY);
            char k[2] = {(char)toupper((unsigned char)kRowKeys[r][pos]), 0};
            g.setTextDatum(lgfx::textdatum_t::middle_center);
            g.setTextColor(on ? theme::WHITE : theme::GRAY_DARK);
            ui::drawText(g, k, cx + 1, cy + 1);
            g.setTextColor(on ? theme::ORANGE_LIGHT : theme::GRAY);
            ui::drawText(g, kNoteNames[wrapPc(melodyNote(r, b, _open))], cx + 1, cy + 13);
        }
    }

    // Ayuda.
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::GRAY_DARK);
    ui::drawTextFit(g, "Esp=abrir Tab=tono Fn,/=sonido Fn;.=8va", x0 + 2, y0 + a.h - 5, a.w - 4);
}
