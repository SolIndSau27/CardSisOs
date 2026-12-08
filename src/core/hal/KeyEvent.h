/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/hal/KeyEvent.h — Evento de teclado independiente del modelo.
 *
 * Las apps sólo ven KeyEvent; nunca leen el teclado físico directamente.
 * Así el mismo código funciona con la matriz GPIO (Cardputer original)
 * y con el TCA8418 por I2C (Cardputer ADV).
 */
#pragma once
#include <stdint.h>

enum class Key : uint8_t {
    None = 0,
    Char,        // carácter imprimible en KeyEvent::ch (incluye espacio)
    Enter,
    Backspace,
    Delete,      // Fn + Backspace
    Tab,
    Esc,         // Fn + `
    Up,          // Fn + ;
    Down,        // Fn + .
    Left,        // Fn + ,
    Right,       // Fn + /
    Start,       // Opt (toque) · Fn + Espacio · botón G0
    Switch,      // Alt + Tab  (cambiar de ventana; cada Tab avanza)
    SwitchEnd,   // se soltó Alt después de Alt + Tab (confirma la ventana)
};

namespace mods {
constexpr uint8_t Ctrl  = 0x01;
constexpr uint8_t Shift = 0x02;
constexpr uint8_t Alt   = 0x04;
constexpr uint8_t Fn    = 0x08;
constexpr uint8_t Opt   = 0x10;
}

struct KeyEvent {
    Key     key    = Key::None;
    char    ch     = 0;      // carácter (sólo si key == Key::Char)
    uint8_t mods   = 0;      // máscara mods::*
    bool    repeat = false;  // autorrepetición por mantener la tecla
    bool    up     = false;  // se SOLTÓ la tecla (sólo lo reciben las apps que lo piden,
                             // p. ej. instrumentos; ver App::wantsKeyUp)

    bool has(uint8_t m) const { return (mods & m) != 0; }

    // Navegación "relajada": en pantallas sin texto (escritorio, menús)
    // se aceptan ; . , / sin Fn como flechas, igual que en el teclado impreso.
    bool navUp()    const { return key == Key::Up    || (key == Key::Char && ch == ';' && !mods); }
    bool navDown()  const { return key == Key::Down  || (key == Key::Char && ch == '.' && !mods); }
    bool navLeft()  const { return key == Key::Left  || (key == Key::Char && ch == ',' && !mods); }
    bool navRight() const { return key == Key::Right || (key == Key::Char && ch == '/' && !mods); }
    bool navBack()  const { return key == Key::Esc   || (key == Key::Char && ch == '`' && !mods) || key == Key::Backspace; }
};
