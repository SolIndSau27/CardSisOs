/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/SerialMonitor/SerialMonitorApp.cpp
 *
 * Escribe y Enter para enviar. Ctrl+B baudios · Ctrl+E fin de línea
 * Ctrl+H texto/hex · Ctrl+K pausa · Ctrl+L limpiar · Ctrl+P puerto Grove/USB
 * Ctrl+X intercambiar RX/TX · Ctrl+; / Ctrl+. desplazar · Esc cerrar.
 *
 * Grove: RX = G1, TX = G2 (amarillo/blanco del cable), 3.3 V. Para RS-232 o
 * RS-485 se necesita un adaptador.
 */
#include "SerialMonitorApp.h"
#include "core/Theme.h"
#include "core/hal/Hal.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

App* createSerialMonitorApp() { return new SerialMonitorApp(); }

static const uint32_t kBauds[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200, 230400, 460800, 921600};
static constexpr int N_BAUDS = sizeof(kBauds) / sizeof(kBauds[0]);
static const char* const kEol[] = {"sin fin", "LF", "CR", "CRLF"};
static constexpr int LINE_H = 9;
static constexpr int HEAD_H = 11;

void SerialMonitorApp::onOpen()  { openPort(); }
void SerialMonitorApp::onClose() { closePort(); }

void SerialMonitorApp::openPort() {
    _err[0] = 0;
    _open = false;
    if (_usb) { _open = true; return; }            // Serial (USB) ya está abierto
    if (!hal::groveAcquire(this, "Monitor serial")) {
        snprintf(_err, sizeof(_err), "Grove en uso por %s", hal::groveOwnerName());
        return;
    }
    const hal::BoardConfig& b = hal::board();
    int rx = _swap ? b.groveSda : b.groveScl;      // G1 / G2
    int tx = _swap ? b.groveScl : b.groveSda;
    Serial1.setRxBufferSize(4096);
    Serial1.begin(kBauds[_baudIdx], SERIAL_8N1, rx, tx);
    _open = true;
}

void SerialMonitorApp::closePort() {
    if (!_usb && _open) Serial1.end();
    hal::groveRelease(this);
    _open = false;
}

void SerialMonitorApp::newLine(bool tx) {
    _head = (_head + 1) % LINES;
    if (_count < LINES) ++_count;
    _lines[_head][0] = 0;
    _isTx[_head] = tx;
    _col = 0;
    _curTx = tx;
}

void SerialMonitorApp::addByte(uint8_t b, bool tx) {
    if (_count == 0) { _count = 1; _lines[_head][0] = 0; _isTx[_head] = tx; _col = 0; _curTx = tx; }
    if (tx != _curTx && _col) newLine(tx);
    _isTx[_head] = tx; _curTx = tx;
    if (_hex) {
        if (_col + 3 > COLS) newLine(tx);
        snprintf(_lines[_head] + _col, 4, "%02X ", b);
        _col += 3;
        return;
    }
    if (b == '\r') { _lastCR = true; newLine(tx); return; }
    if (b == '\n') { if (!_lastCR) newLine(tx); _lastCR = false; return; }
    _lastCR = false;
    if (_col >= COLS) newLine(tx);
    _lines[_head][_col++] = (b >= 0x20 && b < 0x7F) ? (char)b : '.';
    _lines[_head][_col] = 0;
}

void SerialMonitorApp::sendLine() {
    if (!_open) return;
    Stream& s = _usb ? (Stream&)Serial : (Stream&)Serial1;
    const char* t = _edit.text();
    size_t n = strlen(t);
    s.write((const uint8_t*)t, n);
    for (size_t i = 0; i < n; ++i) addByte((uint8_t)t[i], true);
    if (_eol == 1 || _eol == 3) { if (_eol == 3) s.write('\r'); s.write('\n'); }
    else if (_eol == 2) s.write('\r');
    _tx += n + (_eol == 3 ? 2 : _eol ? 1 : 0);
    if (!_hex) newLine(false);
    _edit.clear();
}

void SerialMonitorApp::onKey(const KeyEvent& e) {
    requestRedraw();
    _cursorOn = true; _blink = millis();
    if (e.key == Key::Char && e.has(mods::Ctrl)) {
        switch (tolower((unsigned char)e.ch)) {
            case 'b': _baudIdx = (_baudIdx + 1) % N_BAUDS; if (!_usb) { closePort(); openPort(); } break;
            case 'e': _eol = (_eol + 1) % 4; break;
            case 'h': _hex = !_hex; if (_col) newLine(_curTx); break;
            case 'k': _paused = !_paused; break;
            case 'l': _count = 0; _head = 0; _col = 0; _back = 0; _rx = _tx = 0; break;
            case 'p': closePort(); _usb = !_usb; openPort(); break;
            case 'x': if (!_usb) { closePort(); _swap = !_swap; openPort(); } break;
            case ';': if (_back + 8 < _count) ++_back; break;
            case '.': if (_back) --_back; break;
            default: break;
        }
        return;
    }
    if (e.key == Key::Esc && !_edit.length()) { requestClose(); return; }
    if (e.key == Key::Enter) { sendLine(); _back = 0; return; }
    if (!_open && e.key == Key::Char && tolower((unsigned char)e.ch) == 'r' && !_edit.length()) { openPort(); return; }
    if (_edit.onKey(e) == LineEdit::Result::Cancel) _edit.clear();
}

void SerialMonitorApp::onTick(uint32_t now) {
    if (now - _blink > 500) { _blink = now; _cursorOn = !_cursorOn; requestRedraw(); }
    if (!_open) return;
    Stream& s = _usb ? (Stream&)Serial : (Stream&)Serial1;
    int budget = 4096;
    bool any = false;
    while (s.available() && budget--) {
        int c = s.read();
        if (c < 0) break;
        ++_rx;
        if (!_paused) { addByte((uint8_t)c, false); any = true; }
    }
    if (any) requestRedraw();
}

void SerialMonitorApp::onDraw(LovyanGFX& g, const Rect& a) {
    g.fillRect(a.x, a.y, a.w, a.h, theme::BLACK);
    // Encabezado: puerto, baudios, fin de línea, contadores.
    g.fillRect(a.x, a.y, a.w, HEAD_H, theme::CHARCOAL_DARK);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    char h[64];
    snprintf(h, sizeof(h), "%s%s %lu %s%s", _usb ? "USB" : "Grove", (!_usb && _swap) ? "*" : "",
             (unsigned long)kBauds[_baudIdx], kEol[_eol], _hex ? " HEX" : "");
    g.setTextColor(_open ? theme::ORANGE : theme::ERR_RED);
    ui::drawText(g, h, a.x + 2, a.y + 6);
    snprintf(h, sizeof(h), "%s%lu/%lu", _paused ? "PAUSA " : "", (unsigned long)_rx, (unsigned long)_tx);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(_paused ? theme::WARN_YELLOW : theme::GRAY);
    ui::drawText(g, h, a.x + a.w - 2, a.y + 6);

    const int rows = (a.h - HEAD_H - 12) / LINE_H;
    g.setTextDatum(lgfx::textdatum_t::top_left);
    if (_err[0]) {
        g.setTextColor(theme::ERR_RED);
        ui::drawTextFit(g, _err, a.x + 2, a.y + HEAD_H + 2, a.w - 4);
        g.setTextColor(theme::GRAY);
        ui::drawText(g, "Ciérrala y presiona R", a.x + 2, a.y + HEAD_H + 12);
    } else if (_count == 0) {
        g.setTextColor(theme::GRAY);
        ui::drawText(g, _usb ? "Esperando datos por USB..." : "Esperando datos (RX=G1 TX=G2)...", a.x + 2, a.y + HEAD_H + 2);
        ui::drawText(g, "Ctrl+B baudios  Ctrl+E fin de línea", a.x + 2, a.y + HEAD_H + 14);
        ui::drawText(g, "Ctrl+H hex  Ctrl+K pausa  Ctrl+L borrar", a.x + 2, a.y + HEAD_H + 24);
        ui::drawText(g, "Ctrl+P Grove/USB  Ctrl+X cambiar RX/TX", a.x + 2, a.y + HEAD_H + 34);
    } else {
        int shown = _count < rows ? _count : rows;
        for (int r = 0; r < shown; ++r) {
            int idx = _count - 1 - _back - (shown - 1 - r);
            if (idx < 0) continue;
            int li = (_head - (_count - 1 - idx) + LINES) % LINES;
            g.setTextColor(_isTx[li] ? theme::ORANGE_LIGHT : theme::rgb(0xD8, 0xD8, 0xD8));
            ui::drawText(g, _lines[li], a.x + 2, a.y + HEAD_H + 1 + r * LINE_H);
        }
    }
    // Línea para enviar
    int y = a.y + a.h - 11;
    g.drawFastHLine(a.x, y - 1, a.w, theme::GRAY_DARK);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, ">", a.x + 2, y + 5);
    _edit.draw(g, a.x + 10, y + 5, a.w - 12, theme::WHITE, theme::ORANGE, _cursorOn);
}
