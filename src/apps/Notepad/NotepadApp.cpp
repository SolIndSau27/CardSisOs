/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Notepad/NotepadApp.cpp
 *
 * Ctrl+S guardar · Ctrl+N nuevo · Ctrl+O abrir (Explorador) · Fn+flechas
 * mueven el cursor · Esc cierra (pregunta si hay cambios sin guardar).
 * Los archivos nuevos se guardan en /notas de la microSD.
 */
#include "NotepadApp.h"
#include "apps/AppRegistry.h"
#include "core/Theme.h"
#include "core/WindowManager.h"
#include "core/hal/Hal.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <SD.h>
#include <ctype.h>
#include <new>
#include <stdio.h>
#include <string.h>

static char s_pending[96] = "";

static constexpr int LINE_H = 9;
static constexpr int STATUS_H = 11;

void NotepadApp::openFile(const char* path) {
    strncpy(s_pending, path, sizeof(s_pending) - 1);
    s_pending[sizeof(s_pending) - 1] = 0;
}

void NotepadApp::onOpen() {
    _buf = new (std::nothrow) char[CAP];
    if (!_buf) { requestClose(); return; }
    newDoc();
    onTick(millis());
}

void NotepadApp::onClose() {
    delete[] _buf;
    _buf = nullptr;
}

void NotepadApp::newDoc() {
    _len = _cur = 0;
    _buf[0] = 0;
    _top = _hscroll = 0;
    _wantCol = -1;
    _modified = false;
    _path[0] = 0;
}

void NotepadApp::setStatus(const char* s) {
    snprintf(_status, sizeof(_status), "%s", s);
    _statusUntil = millis() + 2500;
    requestRedraw();
}

bool NotepadApp::load(const char* path) {
    if (!hal::sdMount()) { setStatus("No hay microSD"); return false; }
    File f = SD.open(path, FILE_READ);
    if (!f || f.isDirectory()) { setStatus("No se pudo abrir"); return false; }
    size_t sz = f.size();
    if (sz >= CAP) { f.close(); setStatus("Archivo muy grande (máx. 16 KB)"); return false; }
    newDoc();
    _len = f.read((uint8_t*)_buf, sz);
    f.close();
    // Quitar \r (archivos de Windows) y NUL.
    size_t o = 0;
    for (size_t i = 0; i < _len; ++i) if (_buf[i] != '\r' && _buf[i] != 0) _buf[o++] = _buf[i];
    _len = o;
    _buf[_len] = 0;
    snprintf(_path, sizeof(_path), "%s", path);
    setStatus("Abierto");
    return true;
}

bool NotepadApp::save(const char* path) {
    if (!hal::sdMount()) { setStatus("No hay microSD"); return false; }
    // Crear carpetas intermedias.
    char dir[96];
    snprintf(dir, sizeof(dir), "%s", path);
    for (char* p = dir + 1; *p; ++p) if (*p == '/') { *p = 0; if (!SD.exists(dir)) SD.mkdir(dir); *p = '/'; }
    File f = SD.open(path, FILE_WRITE);
    if (!f) { setStatus("No se pudo guardar"); return false; }
    size_t w = f.write((const uint8_t*)_buf, _len);
    f.close();
    if (w != _len) { setStatus("Error al escribir"); return false; }
    snprintf(_path, sizeof(_path), "%s", path);
    _modified = false;
    setStatus("Guardado");
    return true;
}

// --- Edición -----------------------------------------------------------------

size_t NotepadApp::lineStart(size_t p) const { while (p > 0 && _buf[p - 1] != '\n') --p; return p; }
size_t NotepadApp::lineEnd(size_t p) const   { while (p < _len && _buf[p] != '\n') ++p; return p; }
int NotepadApp::lineOf(size_t p) const {
    int n = 0;
    for (size_t i = 0; i < p; ++i) if (_buf[i] == '\n') ++n;
    return n;
}

void NotepadApp::insert(char c) {
    if (_len + 1 >= CAP) { setStatus("Archivo lleno (16 KB)"); return; }
    memmove(_buf + _cur + 1, _buf + _cur, _len - _cur + 1);
    _buf[_cur++] = c;
    ++_len;
    _modified = true;
}

void NotepadApp::erase(size_t at) {
    if (at >= _len) return;
    memmove(_buf + at, _buf + at + 1, _len - at);
    --_len;
    _modified = true;
}

void NotepadApp::moveVert(int dir) {
    size_t ls = lineStart(_cur);
    if (_wantCol < 0) _wantCol = (int)(_cur - ls);
    size_t target;
    if (dir < 0) {
        if (ls == 0) return;
        target = lineStart(ls - 1);
    } else {
        size_t le = lineEnd(_cur);
        if (le >= _len) return;
        target = le + 1;
    }
    size_t te = lineEnd(target);
    _cur = target + (size_t)_wantCol > te ? te : target + _wantCol;
}

void NotepadApp::ensureVisible() {
    const int rows = (107 - STATUS_H) / LINE_H;
    const int cols = 39;
    int line = lineOf(_cur);
    if (line < _top) _top = line;
    if (line >= _top + rows) _top = line - rows + 1;
    int col = (int)(_cur - lineStart(_cur));
    if (col < _hscroll) _hscroll = col;
    if (col >= _hscroll + cols) _hscroll = col - cols + 1;
}

void NotepadApp::onKey(const KeyEvent& e) {
    if (!_buf) return;
    _cursorOn = true; _blink = millis();
    requestRedraw();

    if (_mode == Mode::SaveAs) {
        LineEdit::Result r = _name.onKey(e);
        if (r == LineEdit::Result::Cancel) { _mode = Mode::Edit; _closeAfterSave = false; }
        else if (r == LineEdit::Result::Enter && _name.length()) {
            char path[96];
            snprintf(path, sizeof(path), "%s%s", _name.text()[0] == '/' ? "" : "/notas/", _name.text());
            if (!strchr(strrchr(path, '/'), '.')) strncat(path, ".txt", sizeof(path) - strlen(path) - 1);
            if (save(path)) { _mode = Mode::Edit; if (_closeAfterSave) requestClose(); }
        }
        return;
    }
    if (_mode == Mode::AskSave) {
        char c = e.key == Key::Char ? (char)tolower((unsigned char)e.ch) : 0;
        if (c == 's' || e.key == Key::Enter) {
            if (_path[0]) { if (save(_path)) requestClose(); }
            else { _closeAfterSave = true; _mode = Mode::SaveAs; _name.set("nota.txt"); }
        } else if (c == 'n') requestClose();
        else if (e.key == Key::Esc) _mode = Mode::Edit;
        return;
    }

    // Atajos con Ctrl
    if (e.key == Key::Char && e.has(mods::Ctrl)) {
        switch (tolower((unsigned char)e.ch)) {
            case 's':
                if (_path[0]) save(_path);
                else { _mode = Mode::SaveAs; _name.set("nota.txt"); }
                return;
            case 'n':
                if (_modified) { setStatus("Guarda primero (Ctrl+S)"); return; }
                newDoc(); setStatus("Documento nuevo");
                return;
            case 'o':
                if (const AppInfo* f = apps::find("files")) wm::open(*f);
                return;
            case 'g':                                   // guardar como
                _mode = Mode::SaveAs;
                _name.set(_path[0] ? _path : "nota.txt");
                return;
            default: return;
        }
    }

    switch (e.key) {
        case Key::Esc:
            if (_modified) _mode = Mode::AskSave; else requestClose();
            return;
        case Key::Left:  if (_cur) --_cur; _wantCol = -1; break;
        case Key::Right: if (_cur < _len) ++_cur; _wantCol = -1; break;
        case Key::Up:    moveVert(-1); break;
        case Key::Down:  moveVert(+1); break;
        case Key::Enter: insert('\n'); _wantCol = -1; break;
        case Key::Tab:   insert(' '); insert(' '); _wantCol = -1; break;
        case Key::Backspace: if (_cur) { --_cur; erase(_cur); } _wantCol = -1; break;
        case Key::Delete:    erase(_cur); _wantCol = -1; break;
        case Key::Char:
            if (e.has(mods::Alt)) return;
            insert(e.ch); _wantCol = -1; break;
        default: return;
    }
    ensureVisible();
}

void NotepadApp::onTick(uint32_t now) {
    if (s_pending[0] && _buf) {
        char p[96];
        snprintf(p, sizeof(p), "%s", s_pending);
        s_pending[0] = 0;
        if (_modified) setStatus("Hay cambios sin guardar");
        else { load(p); requestRedraw(); }
    }
    if (now - _blink > 500) { _blink = now; _cursorOn = !_cursorOn; requestRedraw(); }
    if (_statusUntil && (int32_t)(now - _statusUntil) > 0) { _statusUntil = 0; requestRedraw(); }
}

void NotepadApp::onDraw(LovyanGFX& g, const Rect& a) {
    if (!_buf) return;
    const bool classic = theme::style() == theme::Style::Clasico;
    const uint16_t paper = classic ? theme::WHITE : theme::rgb(0x18, 0x18, 0x1A);
    const uint16_t ink = classic ? theme::BLACK : theme::rgb(0xE8, 0xE8, 0xE8);
    const int rows = (a.h - STATUS_H) / LINE_H;
    g.fillRect(a.x, a.y, a.w, a.h - STATUS_H, paper);

    // Avanzar hasta la primera línea visible.
    size_t p = 0;
    for (int l = 0; l < _top; ++l) {
        size_t le = lineEnd(p);
        if (le >= _len) { p = _len + 1; break; }
        p = le + 1;
    }

    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(ink);
    const size_t curLs = lineStart(_cur);
    for (int r = 0; r < rows && p <= _len; ++r) {
        size_t le = lineEnd(p);
        size_t from = p + _hscroll;
        char tmp[42];
        size_t n = 0;
        for (size_t i = from; i < le && n < 40; ++i) tmp[n++] = _buf[i];
        tmp[n] = 0;
        int y = a.y + 1 + r * LINE_H;
        ui::drawText(g, tmp, a.x + 2, y);
        if (p == curLs && _cursorOn && _mode == Mode::Edit) {
            int cx = a.x + 2 + (int)(_cur - p - _hscroll) * 6;
            g.fillRect(cx, y - 1, 1, LINE_H, theme::ORANGE);
        }
        if (le >= _len) break;
        p = le + 1;
    }

    // Barra de estado
    int sy = a.y + a.h - STATUS_H;
    g.fillRect(a.x, sy, a.w, STATUS_H, classic ? theme::rgb(0xD4, 0xD0, 0xC8) : theme::CHARCOAL_DARK);
    g.drawFastHLine(a.x, sy, a.w, theme::ORANGE);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    char st[64];
    if (_statusUntil) {
        g.setTextColor(theme::ORANGE);
        snprintf(st, sizeof(st), "%s", _status);
    } else {
        g.setTextColor(classic ? theme::BLACK : theme::GRAY_LIGHT);
        const char* name = _path[0] ? strrchr(_path, '/') + 1 : "Sin título";
        snprintf(st, sizeof(st), "%s%s  Ln %d Col %d", _modified ? "*" : "", name, lineOf(_cur) + 1, (int)(_cur - curLs) + 1);
    }
    ui::drawTextFit(g, st, a.x + 2, sy + 6, a.w - 70);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(classic ? theme::GRAY_DARK : theme::GRAY);
    ui::drawText(g, "Ctrl+S guardar", a.x + a.w - 2, sy + 6);

    // Diálogos
    if (_mode != Mode::Edit) {
        int dw = 200, dh = 40, dx = a.x + (a.w - dw) / 2, dy = a.y + 22;
        g.fillRoundRect(dx + 2, dy + 2, dw, dh, 4, theme::BLACK);
        g.fillRoundRect(dx, dy, dw, dh, 4, theme::CHARCOAL);
        g.drawRoundRect(dx, dy, dw, dh, 4, theme::ORANGE);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(theme::WHITE);
        if (_mode == Mode::SaveAs) {
            ui::drawText(g, "Guardar como (en /notas):", dx + 6, dy + 9);
            g.fillRect(dx + 5, dy + 18, dw - 10, 14, theme::CHARCOAL_DARK);
            _name.draw(g, dx + 8, dy + 25, dw - 16, theme::WHITE, theme::ORANGE, _cursorOn);
        } else {
            ui::drawText(g, "¿Guardar los cambios?", dx + 6, dy + 11);
            g.setTextColor(theme::ORANGE);
            ui::drawText(g, "S: sí   N: no   Esc: volver", dx + 6, dy + 27);
        }
    }
}

App* createNotepadApp() { return new NotepadApp(); }
