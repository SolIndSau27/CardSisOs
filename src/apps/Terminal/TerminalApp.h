/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Terminal/TerminalApp.h — Consola de comandos (archivos, red, sistema).
 */
#pragma once
#include "apps/App.h"
#include "ui/LineEdit.h"
#include <WString.h>

class TerminalApp : public App {
public:
    static App* create() { return new TerminalApp(); }
    void onOpen() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

private:
    static constexpr int COLS = 39;
    static constexpr int LINES = 80;          // historial de pantalla
    static constexpr int HISTORY = 12;        // comandos anteriores

    void   print(const char* s, uint16_t color = 0);
    void   printf_(uint16_t color, const char* fmt, ...);
    void   run(const char* cmd);
    String resolve(const String& p) const;

    char     _lines[LINES][COLS + 1] = {};
    uint16_t _color[LINES] = {};
    int      _head = 0, _count = 0;
    int      _back = 0;                       // líneas desplazadas hacia arriba
    char     _hist[HISTORY][LineEdit::CAP] = {};
    int      _histN = 0, _histPos = -1;
    String   _cwd = "/";
    LineEdit _edit;
    uint32_t _blink = 0;
    bool     _cursorOn = true;
    bool     _scanWait = false;
};
