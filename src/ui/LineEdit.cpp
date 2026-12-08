/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/LineEdit.cpp
 */
#include "LineEdit.h"
#include "Text.h"
#include <string.h>

void LineEdit::set(const char* t) {
    strncpy(_buf, t ? t : "", CAP - 1);
    _buf[CAP - 1] = 0;
    _len = _cur = strlen(_buf);
}

LineEdit::Result LineEdit::onKey(const KeyEvent& e) {
    switch (e.key) {
        case Key::Enter: return Result::Enter;
        case Key::Esc:   return Result::Cancel;
        case Key::Left:  if (_cur) --_cur; return Result::None;
        case Key::Right: if (_cur < _len) ++_cur; return Result::None;
        case Key::Backspace:
            if (!_cur) return Result::None;
            memmove(_buf + _cur - 1, _buf + _cur, _len - _cur + 1);
            --_cur; --_len;
            return Result::Changed;
        case Key::Delete:
            if (_cur >= _len) return Result::None;
            memmove(_buf + _cur, _buf + _cur + 1, _len - _cur);
            --_len;
            return Result::Changed;
        case Key::Char:
            if (e.has(mods::Ctrl) || (unsigned char)e.ch < 0x20 || _len + 1 >= CAP) return Result::None;
            memmove(_buf + _cur + 1, _buf + _cur, _len - _cur + 1);
            _buf[_cur++] = e.ch;
            ++_len;
            return Result::Changed;
        default: return Result::None;
    }
}

void LineEdit::draw(LovyanGFX& g, int x, int y, int w, uint16_t fg, uint16_t cc, bool showCursor) const {
    const int cols = w / 6;
    // Desplazar para que el cursor siempre quede visible.
    size_t start = _cur + 1 > (size_t)cols ? _cur + 1 - cols : 0;
    char tmp[CAP];
    size_t n = _len - start;
    if (n > (size_t)cols) n = cols;
    memcpy(tmp, _buf + start, n);
    tmp[n] = 0;
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(fg);
    ui::drawText(g, tmp, x, y);
    if (showCursor) g.fillRect(x + (int)(_cur - start) * 6, y - 4, 1, 9, cc);
}
