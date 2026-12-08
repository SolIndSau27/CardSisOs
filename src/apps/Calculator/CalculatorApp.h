/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Calculator/CalculatorApp.h — Calculadora de expresiones con historial.
 */
#pragma once
#include "apps/App.h"
#include "ui/LineEdit.h"

class CalculatorApp : public App {
public:
    static App* create() { return new CalculatorApp(); }
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

    // Evalúa una expresión. Devuelve false y llena err si no es válida.
    static bool evaluate(const char* expr, double ans, double& out, const char*& err);
    static void format(double v, char* out, size_t n);

private:
    static constexpr int HIST = 8;
    struct Line { char expr[48]; char result[24]; bool error; };
    Line     _hist[HIST] = {};
    int      _count = 0;
    int      _recall = -1;          // ↑ ↓ recorren el historial
    double   _ans = 0;
    LineEdit _edit;
    char     _preview[24] = "";     // resultado mientras se escribe
    uint32_t _blink = 0;
    bool     _cursorOn = true;
};
