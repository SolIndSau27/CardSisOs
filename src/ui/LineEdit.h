/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/LineEdit.h — Campo de texto de una línea (nombres de archivo, comandos,
 * operaciones). Fn+← → mueven el cursor; Backspace / Fn+Backspace borran.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "core/hal/KeyEvent.h"

#include <M5GFX.h>

class LineEdit {
public:
    enum class Result : uint8_t { None, Changed, Enter, Cancel };

    void        set(const char* text);
    void        clear()            { set(""); }
    const char* text() const       { return _buf; }
    size_t      length() const     { return _len; }
    size_t      cursor() const     { return _cur; }

    Result onKey(const KeyEvent& e);
    // Dibuja el texto con cursor en (x, y = centro vertical) recortado a w px.
    void   draw(LovyanGFX& g, int x, int y, int w, uint16_t fg, uint16_t cursorColor, bool showCursor = true) const;

    static constexpr size_t CAP = 160;

private:
    char   _buf[CAP] = "";
    size_t _len = 0;
    size_t _cur = 0;
};
