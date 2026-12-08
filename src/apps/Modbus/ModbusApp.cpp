/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Modbus/ModbusApp.cpp
 *
 * Fn+; / Fn+. eligen un campo, Fn+, / Fn+/ cambian su valor y los números
 * se escriben directo (Enter confirma). Con el cursor fuera de edición:
 * Enter envía la petición, P activa el sondeo cada segundo, H cambia
 * decimal/hexadecimal y Ctrl+; / Ctrl+. desplazan los resultados.
 *
 * RTU: G2 = TX, G1 = RX hacia un módulo RS-485 con control automático de
 * dirección (p. ej. la unidad RS485 de M5Stack).
 */
#include "ModbusApp.h"
#include "core/Theme.h"
#include "core/hal/Hal.h"
#include "core/net/Net.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

App* createModbusApp() { return new ModbusApp(); }

namespace {
struct Func { uint8_t code; const char* name; bool write; bool bits; };
const Func kFuncs[] = {
    {0x01, "01 Leer bobinas", false, true},
    {0x02, "02 Leer entradas", false, true},
    {0x03, "03 Leer registros", false, false},
    {0x04, "04 Leer reg. entrada", false, false},
    {0x05, "05 Escribir bobina", true, true},
    {0x06, "06 Escribir registro", true, false},
};
constexpr int N_FUNCS = sizeof(kFuncs) / sizeof(kFuncs[0]);
const uint32_t kBauds[] = {1200, 2400, 4800, 9600, 19200, 38400, 57600, 115200};
constexpr int N_BAUDS = sizeof(kBauds) / sizeof(kBauds[0]);
const char* const kParity[] = {"8N1", "8E1", "8O1"};
const char* const kLabels[] = {"Modo", "Baudios", "Paridad", "Esclavo", "Función", "Dirección", "Cantidad", "Sondeo"};

uint16_t crc16(const uint8_t* d, int n) {
    uint16_t c = 0xFFFF;
    for (int i = 0; i < n; ++i) {
        c ^= d[i];
        for (int b = 0; b < 8; ++b) c = (c & 1) ? (c >> 1) ^ 0xA001 : c >> 1;
    }
    return c;
}

const char* exceptionText(uint8_t code) {
    switch (code) {
        case 1: return "Función no soportada";
        case 2: return "Dirección inválida";
        case 3: return "Valor inválido";
        case 4: return "Falla del esclavo";
        case 6: return "Esclavo ocupado";
        default: return "Excepción";
    }
}
}  // namespace

void ModbusApp::onOpen()  {}
void ModbusApp::onClose() { closeLink(); }

bool ModbusApp::openLink() {
    if (_linkOpen) return true;
    if (_tcp) {
        if (!net::connected()) { fail("Sin WiFi"); return false; }
        snprintf(_status, sizeof(_status), "Conectando...");
        if (!_client.connect(_host, _port, 2000)) { fail("No se pudo conectar"); return false; }
        _client.setNoDelay(true);
    } else {
        if (!hal::groveAcquire(this, "Modbus")) {
            char m[48]; snprintf(m, sizeof(m), "Grove en uso: %s", hal::groveOwnerName()); fail(m); return false;
        }
        const hal::BoardConfig& b = hal::board();
        uint32_t cfg = _parity == 1 ? SERIAL_8E1 : _parity == 2 ? SERIAL_8O1 : SERIAL_8N1;
        Serial1.begin(kBauds[_baudIdx], cfg, b.groveScl, b.groveSda);   // RX = G1, TX = G2
    }
    _linkOpen = true;
    return true;
}

void ModbusApp::closeLink() {
    if (!_linkOpen) return;
    if (_tcp) _client.stop();
    else { Serial1.end(); hal::groveRelease(this); }
    _linkOpen = false;
    _phase = Phase::Idle;
}

void ModbusApp::fail(const char* why) {
    snprintf(_status, sizeof(_status), "%s", why);
    _statusErr = true;
    ++_errors;
    _phase = Phase::Idle;
    requestRedraw();
}

int ModbusApp::expectedPduLen() const {
    const Func& f = kFuncs[_func];
    if (f.write) return 5;
    return 2 + (f.bits ? (_qty + 7) / 8 : _qty * 2);
}

void ModbusApp::send() {
    if (_phase != Phase::Idle) return;
    if (!openLink()) return;
    const Func& f = kFuncs[_func];
    uint8_t pdu[5];
    pdu[0] = f.code;
    pdu[1] = _addr >> 8; pdu[2] = _addr & 0xFF;
    uint16_t v = f.code == 0x05 ? (_qty ? 0xFF00 : 0x0000) : (uint16_t)_qty;
    pdu[3] = v >> 8; pdu[4] = v & 0xFF;
    uint8_t frame[16]; int n = 0;
    if (_tcp) {
        ++_tid;
        frame[n++] = _tid >> 8; frame[n++] = _tid & 0xFF;
        frame[n++] = 0; frame[n++] = 0;              // protocolo
        frame[n++] = 0; frame[n++] = 6;              // longitud: unidad + PDU
        frame[n++] = (uint8_t)_slave;
        memcpy(frame + n, pdu, 5); n += 5;
        while (_client.available()) _client.read();
        if (_client.write(frame, n) != (size_t)n) { closeLink(); fail("Conexión perdida"); return; }
    } else {
        frame[n++] = (uint8_t)_slave;
        memcpy(frame + n, pdu, 5); n += 5;
        uint16_t c = crc16(frame, n);
        frame[n++] = c & 0xFF; frame[n++] = c >> 8;
        while (Serial1.available()) Serial1.read();
        Serial1.write(frame, n);
        Serial1.flush();
    }
    _rxN = 0;
    _sentAt = millis();
    _phase = Phase::Waiting;
    snprintf(_status, sizeof(_status), "Esperando respuesta...");
    _statusErr = false;
}

void ModbusApp::handleResponse(const uint8_t* pdu, int len) {
    _lastMs = (int)(millis() - _sentAt);
    _phase = Phase::Idle;
    const Func& f = kFuncs[_func];
    if (pdu[0] == (f.code | 0x80)) {
        char m[48]; snprintf(m, sizeof(m), "Excepción %u: %s", pdu[1], exceptionText(pdu[1]));
        fail(m);
        return;
    }
    if (pdu[0] != f.code) { fail("Respuesta inesperada"); return; }
    ++_ok;
    _statusErr = false;
    snprintf(_status, sizeof(_status), "OK en %d ms", _lastMs);
    if (f.write) { _valN = 0; snprintf(_status, sizeof(_status), "Escrito OK (%d ms)", _lastMs); return; }
    _valAddr = _addr;
    _valBits = f.bits;
    int cnt = _qty > 64 ? 64 : _qty;
    _valN = 0;
    for (int i = 0; i < cnt && 2 + (f.bits ? i / 8 : i * 2 + 1) < len; ++i) {
        _vals[_valN++] = f.bits ? (pdu[2 + i / 8] >> (i % 8)) & 1 : (uint16_t)((pdu[2 + i * 2] << 8) | pdu[3 + i * 2]);
    }
    (void)len;
    requestRedraw();
}

void ModbusApp::onTick(uint32_t now) {
    if (_phase == Phase::Waiting) {
        Stream& s = _tcp ? (Stream&)_client : (Stream&)Serial1;
        while (s.available() && _rxN < (int)sizeof(_rx)) _rx[_rxN++] = (uint8_t)s.read();
        const int hdr = _tcp ? 7 : 1;               // MBAP + unidad, o dirección del esclavo
        const int tail = _tcp ? 0 : 2;              // CRC
        if (_rxN >= hdr + 2) {
            const uint8_t* pdu = _rx + hdr;
            bool exc = pdu[0] & 0x80;
            int want = exc ? 2 : expectedPduLen();
            if (_rxN >= hdr + want + tail) {
                if (!_tcp) {
                    uint16_t c = crc16(_rx, hdr + want);
                    if (_rx[0] != _slave) fail("Respondió otro esclavo");
                    else if ((_rx[hdr + want] | (_rx[hdr + want + 1] << 8)) != c) fail("Error de CRC");
                    else handleResponse(pdu, want);
                } else handleResponse(pdu, want);
            }
        }
        if (_phase == Phase::Waiting && now - _sentAt > (_tcp ? 2000u : 1000u)) {
            if (_tcp) closeLink();
            fail(_rxN ? "Respuesta incompleta" : "Sin respuesta (tiempo agotado)");
        }
        requestRedraw();
    }
    if (_poll && _phase == Phase::Idle && now - _lastPoll >= 1000) { _lastPoll = now; send(); requestRedraw(); }
}

void ModbusApp::fieldText(int f, char* out, size_t n) const {
    switch (f) {
        case F_MODE:  snprintf(out, n, "%s", _tcp ? "TCP (WiFi)" : "RTU (Grove)"); break;
        case F_LINK:  if (_tcp) snprintf(out, n, "%s", _host); else snprintf(out, n, "%lu", (unsigned long)kBauds[_baudIdx]); break;
        case F_LINK2: if (_tcp) snprintf(out, n, "%d", _port); else snprintf(out, n, "%s", kParity[_parity]); break;
        case F_SLAVE: snprintf(out, n, "%d", _slave); break;
        case F_FUNC:  snprintf(out, n, "%s", kFuncs[_func].name); break;
        case F_ADDR:  snprintf(out, n, "%d", _addr); break;
        case F_QTY:   snprintf(out, n, "%d", _qty); break;
        case F_POLL:  snprintf(out, n, "%s", _poll ? "Cada 1 s" : "No"); break;
    }
}

void ModbusApp::editField(const KeyEvent& e) {
    int d = e.navLeft() ? -1 : e.navRight() ? 1 : 0;
    const bool write = kFuncs[_func].write;
    if (d) {
        switch (_field) {
            case F_MODE:  closeLink(); _tcp = !_tcp; break;
            case F_LINK:  if (!_tcp) { closeLink(); _baudIdx = (_baudIdx + d + N_BAUDS) % N_BAUDS; } break;
            case F_LINK2: if (!_tcp) { closeLink(); _parity = (_parity + d + 3) % 3; } else _port = constrain(_port + d, 1, 65535); break;
            case F_SLAVE: _slave = constrain(_slave + d, 1, 247); break;
            case F_FUNC:  _func = (_func + d + N_FUNCS) % N_FUNCS; if (kFuncs[_func].code == 0x05) _qty = _qty ? 1 : 0; break;
            case F_ADDR:  _addr = constrain(_addr + d, 0, 65535); break;
            case F_QTY:   _qty = write ? (kFuncs[_func].code == 0x05 ? !_qty : constrain(_qty + d, 0, 65535)) : constrain(_qty + d, 1, kFuncs[_func].bits ? 64 : 60); break;
            case F_POLL:  _poll = !_poll; break;
        }
        return;
    }
    // Escribir un número (o la IP) directamente.
    bool textField = (_field == F_LINK && _tcp);
    bool numField = _field == F_SLAVE || _field == F_ADDR || _field == F_QTY || (_field == F_LINK2 && _tcp);
    if (e.key == Key::Char && !e.mods && ((numField && isdigit((unsigned char)e.ch)) || (textField && (isalnum((unsigned char)e.ch) || e.ch == '.' || e.ch == '-')))) {
        _editing = true;
        _edit.clear();
        _edit.onKey(e);
    }
}

void ModbusApp::onKey(const KeyEvent& e) {
    requestRedraw();
    if (_editing) {
        LineEdit::Result r = _edit.onKey(e);
        if (r == LineEdit::Result::Cancel) { _editing = false; return; }
        if (r != LineEdit::Result::Enter) return;
        _editing = false;
        long v = atol(_edit.text());
        const bool write = kFuncs[_func].write;
        switch (_field) {
            case F_LINK:  if (_tcp) { closeLink(); snprintf(_host, sizeof(_host), "%s", _edit.text()); } break;
            case F_LINK2: if (_tcp) { closeLink(); _port = constrain(v, 1, 65535); } break;
            case F_SLAVE: _slave = constrain(v, 1, 247); break;
            case F_ADDR:  _addr = constrain(v, 0, 65535); break;
            case F_QTY:   _qty = write ? constrain(v, 0, 65535) : constrain(v, 1, kFuncs[_func].bits ? 64 : 60); break;
        }
        return;
    }
    if (e.key == Key::Esc) { requestClose(); return; }
    if (e.key == Key::Enter) { send(); return; }
    if (e.key == Key::Up)   { _field = (_field - 1 + F_COUNT) % F_COUNT; return; }
    if (e.key == Key::Down) { _field = (_field + 1) % F_COUNT; return; }
    if (e.key == Key::Char && e.has(mods::Ctrl)) {
        if (e.ch == ';' && _scroll > 0) --_scroll;
        else if (e.ch == '.' && _scroll + 8 < _valN) ++_scroll;
        return;
    }
    if (e.key == Key::Char && !e.mods) {
        char c = (char)tolower((unsigned char)e.ch);
        if (c == 'p' && !(_field == F_LINK && _tcp)) { _poll = !_poll; return; }
        if (c == 'h' && !(_field == F_LINK && _tcp)) { _hexView = !_hexView; return; }
    }
    editField(e);
}

void ModbusApp::onDraw(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    const int fw = 132, rowH = 11;
    char buf[40];

    // Formulario (izquierda)
    for (int f = 0; f < F_COUNT; ++f) {
        int y = a.y + 1 + f * rowH;
        bool sel = f == _field;
        if (sel) g.fillRect(a.x, y, fw, rowH, theme::mix(theme::CHARCOAL, theme::ORANGE, 90));
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(sel ? theme::WHITE : dim);
        const char* lbl = kLabels[f];
        if (_tcp && f == F_LINK) lbl = "IP";
        if (_tcp && f == F_LINK2) lbl = "Puerto";
        if (f == F_QTY && kFuncs[_func].write) lbl = "Valor";
        ui::drawText(g, lbl, a.x + 2, y + rowH / 2 + 1);
        if (sel && _editing) {
            _edit.draw(g, a.x + 50, y + rowH / 2 + 1, fw - 52, theme::WHITE, theme::WHITE);
        } else {
            fieldText(f, buf, sizeof(buf));
            g.setTextColor(sel ? theme::WHITE : fg);
            ui::drawTextFit(g, buf, a.x + 50, y + rowH / 2 + 1, fw - 52);
        }
    }
    g.drawFastVLine(a.x + fw + 2, a.y, a.h - 11, classic ? theme::GRAY : theme::GRAY_DARK);

    // Resultados (derecha)
    const int rx = a.x + fw + 6, rw = a.w - fw - 8;
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    if (_valN == 0) {
        g.setTextColor(dim);
        ui::drawText(g, "Sin datos", rx, a.y + 6);
    }
    for (int i = 0; i < 8 && _scroll + i < _valN; ++i) {
        int k = _scroll + i, y = a.y + 1 + i * rowH;
        g.setTextColor(dim);
        snprintf(buf, sizeof(buf), "%d", _valAddr + k);
        ui::drawText(g, buf, rx, y + rowH / 2 + 1);
        g.setTextDatum(lgfx::textdatum_t::middle_right);
        g.setTextColor(_valBits ? (_vals[k] ? theme::OK_GREEN : dim) : fg);
        if (_valBits) snprintf(buf, sizeof(buf), "%s", _vals[k] ? "ON" : "OFF");
        else if (_hexView) snprintf(buf, sizeof(buf), "0x%04X", _vals[k]);
        else snprintf(buf, sizeof(buf), "%u", _vals[k]);
        ui::drawText(g, buf, rx + rw, y + rowH / 2 + 1);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
    }

    // Estado
    int sy = a.y + a.h - 10;
    g.drawFastHLine(a.x, sy - 1, a.w, classic ? theme::GRAY : theme::GRAY_DARK);
    g.setTextColor(_statusErr ? theme::ERR_RED : (_phase == Phase::Waiting ? theme::ORANGE : fg));
    ui::drawTextFit(g, _status, a.x + 2, sy + 5, a.w - 70);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(dim);
    snprintf(buf, sizeof(buf), "%lu ok %lu err", (unsigned long)_ok, (unsigned long)_errors);
    ui::drawText(g, buf, a.x + a.w - 2, sy + 5);
}
