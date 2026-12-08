/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/SerialMonitor/SerialMonitorApp.h — Monitor serial por el puerto Grove
 * (UART en G1/G2) o por el USB.
 */
#pragma once
#include "apps/App.h"
#include "ui/LineEdit.h"

class SerialMonitorApp : public App {
public:
    void onOpen() override;
    void onClose() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

private:
    static constexpr int COLS = 39;
    static constexpr int LINES = 120;

    void openPort();
    void closePort();
    void addByte(uint8_t b, bool tx);
    void newLine(bool tx);
    void sendLine();

    char     _lines[LINES][COLS + 1] = {};
    bool     _isTx[LINES] = {};
    int      _head = 0, _count = 0, _back = 0;
    int      _col = 0;                  // columna de la línea en curso
    bool     _curTx = false;
    bool     _lastCR = false;
    int      _baudIdx = 7;              // 115200
    int      _eol = 1;                  // 0 nada, 1 LF, 2 CR, 3 CRLF
    bool     _hex = false;
    bool     _paused = false;
    bool     _usb = false;              // false = Grove
    bool     _swap = false;             // intercambiar RX/TX en el Grove
    bool     _open = false;
    char     _err[48] = "";
    uint32_t _rx = 0, _tx = 0;
    LineEdit _edit;
    uint32_t _blink = 0;
    bool     _cursorOn = true;
};

App* createSerialMonitorApp();
