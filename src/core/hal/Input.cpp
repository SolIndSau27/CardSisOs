/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/hal/Input.cpp — Convierte el estado crudo del teclado en eventos.
 *
 * Trabaja con la POSICIÓN física de cada tecla (fila/columna 4x14), que la
 * librería M5Cardputer normaliza igual para la matriz GPIO y para el TCA8418.
 * Aquí se resuelven: detección de flancos, autorrepetición, combinaciones
 * con Fn (flechas, Esc, Supr), Opt como tecla "Inicio" y Alt+Tab.
 */
#include "Input.h"
#include <M5Cardputer.h>

namespace hal {
namespace input {

static constexpr int ROWS = 4, COLS = 14;
static constexpr uint32_t REPEAT_DELAY_MS = 420;
static constexpr uint32_t REPEAT_RATE_MS  = 65;
static constexpr int QUEUE_SIZE = 32;

// Posiciones de teclas especiales en la matriz lógica 4x14.
static inline int idx(int x, int y) { return y * COLS + x; }
static const int K_BACKSPACE = idx(13, 0);
static const int K_TAB       = idx(0, 1);
static const int K_FN        = idx(0, 2);
static const int K_SHIFT     = idx(1, 2);
static const int K_ENTER     = idx(13, 2);
static const int K_CTRL      = idx(0, 3);
static const int K_OPT       = idx(1, 3);
static const int K_ALT       = idx(2, 3);
static const int K_SPACE     = idx(13, 3);

static uint64_t s_prev = 0;
static KeyEvent s_queue[QUEUE_SIZE];
static uint8_t  s_head = 0, s_tail = 0;

static int      s_repeatIdx   = -1;
static KeyEvent s_repeatEvt;
static uint32_t s_repeatNext  = 0;

static bool     s_optClean    = false;   // Opt pulsado sin otra tecla
static bool     s_btnPrev     = false;
static bool     s_switching   = false;   // Alt + Tab en curso
static KeyEvent s_down[ROWS * COLS];      // evento emitido al presionar cada tecla

static void push(const KeyEvent& e) {
    uint8_t next = (s_head + 1) % QUEUE_SIZE;
    if (next == s_tail) return;          // cola llena: se descarta
    s_queue[s_head] = e;
    s_head = next;
}

static bool isModifier(int i) {
    return i == K_FN || i == K_SHIFT || i == K_CTRL || i == K_OPT || i == K_ALT;
}

// Traduce una tecla recién pulsada a evento, según los modificadores activos.
static KeyEvent translate(int i, uint8_t m) {
    KeyEvent e;
    e.mods = m;
    const bool fn = m & mods::Fn;

    if (i == K_ENTER)     { e.key = Key::Enter; return e; }
    if (i == K_BACKSPACE) { e.key = fn ? Key::Delete : Key::Backspace; return e; }
    if (i == K_TAB)       { e.key = (m & mods::Alt) ? Key::Switch : Key::Tab; return e; }
    if (i == K_SPACE && fn) { e.key = Key::Start; return e; }

    const KeyValue_t& kv = _key_value_map[i / COLS][i % COLS];
    char c = (m & mods::Shift) ? kv.value_second : kv.value_first;

    if (fn) {
        switch (kv.value_first) {
            case ';': e.key = Key::Up;    return e;
            case '.': e.key = Key::Down;  return e;
            case ',': e.key = Key::Left;  return e;
            case '/': e.key = Key::Right; return e;
            case '`': e.key = Key::Esc;   return e;
            default: break;
        }
    }
    e.key = Key::Char;
    e.ch  = c;
    return e;
}

void begin() {
    s_prev = 0;
    s_head = s_tail = 0;
    s_repeatIdx = -1;
    s_switching = false;
}

void update(uint32_t now) {
    uint64_t cur = 0;
    for (const auto& p : M5Cardputer.Keyboard.keyList()) {
        if (p.x >= 0 && p.x < COLS && p.y >= 0 && p.y < ROWS) cur |= 1ULL << idx(p.x, p.y);
    }

    uint8_t m = 0;
    if (cur & (1ULL << K_CTRL))  m |= mods::Ctrl;
    if (cur & (1ULL << K_SHIFT)) m |= mods::Shift;
    if (cur & (1ULL << K_ALT))   m |= mods::Alt;
    if (cur & (1ULL << K_FN))    m |= mods::Fn;
    if (cur & (1ULL << K_OPT))   m |= mods::Opt;

    uint64_t pressed  = cur & ~s_prev;
    uint64_t released = s_prev & ~cur;

    // Opt funciona como tecla "Inicio" si se toca sola.
    if (pressed & (1ULL << K_OPT)) s_optClean = true;
    if (pressed & ~(1ULL << K_OPT)) s_optClean = false;
    if ((released & (1ULL << K_OPT)) && s_optClean) {
        KeyEvent e; e.key = Key::Start;
        push(e);
        s_optClean = false;
    }

    for (int i = 0; i < ROWS * COLS; ++i) {
        if (!(pressed & (1ULL << i)) || isModifier(i)) continue;
        KeyEvent e = translate(i, m);
        if (e.key == Key::Switch) s_switching = true;
        push(e);
        s_down[i] = e;
        s_repeatIdx  = i;
        s_repeatEvt  = e;
        s_repeatEvt.repeat = true;
        s_repeatNext = now + REPEAT_DELAY_MS;
    }

    // Teclas soltadas: el mismo evento de la pulsación, marcado como "up".
    for (int i = 0; i < ROWS * COLS; ++i) {
        if (!(released & (1ULL << i)) || isModifier(i) || s_down[i].key == Key::None) continue;
        KeyEvent e = s_down[i];
        e.up = true;
        e.repeat = false;
        push(e);
        s_down[i] = KeyEvent();
    }

    // Al soltar Alt termina el Alt + Tab (como en Windows).
    if (s_switching && !(m & mods::Alt)) {
        KeyEvent e; e.key = Key::SwitchEnd;
        push(e);
        s_switching = false;
    }

    // Autorrepetición de la última tecla mantenida.
    if (s_repeatIdx >= 0) {
        if (!(cur & (1ULL << s_repeatIdx))) {
            s_repeatIdx = -1;
        } else if ((int32_t)(now - s_repeatNext) >= 0 && s_repeatEvt.key != Key::Start
                   && s_repeatEvt.key != Key::Switch) {
            push(s_repeatEvt);
            s_repeatNext = now + REPEAT_RATE_MS;
        }
    }

    // Botón G0 (lateral) = Inicio.
    bool btn = M5.BtnA.isPressed();
    if (btn && !s_btnPrev) {
        KeyEvent e; e.key = Key::Start;
        push(e);
    }
    s_btnPrev = btn;

    s_prev = cur;
}

bool poll(KeyEvent& out) {
    if (s_head == s_tail) return false;
    out = s_queue[s_tail];
    s_tail = (s_tail + 1) % QUEUE_SIZE;
    return true;
}

bool anyHeld() { return s_prev != 0; }

}  // namespace input
}  // namespace hal
