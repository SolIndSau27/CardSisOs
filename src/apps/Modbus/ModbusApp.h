/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Modbus/ModbusApp.h — Maestro Modbus RTU (puerto Grove + adaptador
 * RS-485) y Modbus TCP (WiFi): leer y escribir bobinas y registros.
 */
#pragma once
#include "apps/App.h"
#include "ui/LineEdit.h"
#include <WiFiClient.h>

class ModbusApp : public App {
public:
    void onOpen() override;
    void onClose() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

private:
    enum Field { F_MODE, F_LINK, F_LINK2, F_SLAVE, F_FUNC, F_ADDR, F_QTY, F_POLL, F_COUNT };
    enum class Phase : uint8_t { Idle, Waiting };

    void send();
    void handleResponse(const uint8_t* pdu, int len);
    void fail(const char* why);
    bool openLink();
    void closeLink();
    void editField(const KeyEvent& e);
    void fieldText(int f, char* out, size_t n) const;
    int  expectedPduLen() const;

    // Configuración
    bool     _tcp = false;
    int      _baudIdx = 3;          // 9600
    int      _parity = 0;           // 0 = 8N1, 1 = 8E1, 2 = 8O1
    char     _host[32] = "192.168.1.10";
    int      _port = 502;
    int      _slave = 1;
    int      _func = 2;             // índice en la tabla de funciones (03)
    int      _addr = 0;
    int      _qty = 10;             // cantidad, o valor a escribir
    bool     _poll = false;
    int      _field = F_FUNC;
    bool     _editing = false;      // escribiendo un número o texto
    LineEdit _edit;

    // Comunicación
    WiFiClient _client;
    bool     _linkOpen = false;
    Phase    _phase = Phase::Idle;
    uint8_t  _rx[260];
    int      _rxN = 0;
    uint16_t _tid = 0;
    uint32_t _sentAt = 0, _lastPoll = 0;
    int      _lastMs = 0;
    uint32_t _ok = 0, _errors = 0;
    char     _status[48] = "Enter: enviar";
    bool     _statusErr = false;

    // Resultado
    uint16_t _vals[64];
    int      _valN = 0;
    int      _valAddr = 0;
    bool     _valBits = false;
    bool     _hexView = false;
    int      _scroll = 0;
};

App* createModbusApp();
