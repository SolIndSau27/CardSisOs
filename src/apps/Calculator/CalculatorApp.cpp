/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Calculator/CalculatorApp.cpp
 *
 * Escribe la operación y Enter: 2+3*4, (1+2)^2, raiz(2), sen(30), 15%*200,
 * ans/2, pi, e. Ángulos en grados. Esc borra; con la línea vacía, cierra.
 */
#include "CalculatorApp.h"
#include "core/Theme.h"
#include "ui/Text.h"
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// --- Evaluador (descenso recursivo) -------------------------------------------

namespace {

struct Parser {
    const char* p;
    double      ans;
    const char* err = nullptr;

    void skip() { while (*p == ' ') ++p; }
    bool eat(char c) { skip(); if (*p == c) { ++p; return true; } return false; }

    double expr() {                       // suma y resta
        double v = term();
        while (!err) {
            if (eat('+')) v += term();
            else if (eat('-')) v -= term();
            else break;
        }
        return v;
    }
    double term() {                       // producto, división, módulo
        double v = power();
        while (!err) {
            skip();
            if (eat('*') || eat('x')) v *= power();
            else if (eat('/')) { double d = power(); if (d == 0) { err = "División entre cero"; return 0; } v /= d; }
            else if (*p == '(' || isalpha((unsigned char)*p)) v *= power();   // 2pi, 3(4+1)
            else break;
        }
        return v;
    }
    double power() {
        double b = unary();
        if (eat('^')) return pow(b, power());          // asociativa a la derecha
        return b;
    }
    double unary() {
        if (eat('-')) return -unary();
        if (eat('+')) return unary();
        double v = primary();
        while (eat('%')) v /= 100.0;                    // 15% = 0.15
        while (eat('!')) {                              // factorial
            if (v < 0 || v > 170 || v != floor(v)) { err = "Factorial inválido"; return 0; }
            double f = 1; for (int i = 2; i <= (int)v; ++i) f *= i; v = f;
        }
        return v;
    }
    double primary() {
        skip();
        if (eat('(')) {
            double v = expr();
            if (!eat(')') && !err) err = "Falta ')'";
            return v;
        }
        if (isdigit((unsigned char)*p) || *p == '.') {
            char* end;
            double v = strtod(p, &end);
            if (end == p) { err = "Número inválido"; return 0; }
            p = end;
            return v;
        }
        if (isalpha((unsigned char)*p)) {
            char name[12]; int n = 0;
            while (isalpha((unsigned char)*p) && n < 11) name[n++] = (char)tolower((unsigned char)*p++);
            name[n] = 0;
            if (!strcmp(name, "pi"))  return M_PI;
            if (!strcmp(name, "e"))   return M_E;
            if (!strcmp(name, "ans")) return ans;
            const double D = M_PI / 180.0;
            double a = unary();
            if (err) return 0;
            if (!strcmp(name, "raiz") || !strcmp(name, "sqrt")) { if (a < 0) { err = "Raíz de negativo"; return 0; } return sqrt(a); }
            if (!strcmp(name, "sen") || !strcmp(name, "sin")) return sin(a * D);
            if (!strcmp(name, "cos")) return cos(a * D);
            if (!strcmp(name, "tan")) return tan(a * D);
            if (!strcmp(name, "asen") || !strcmp(name, "asin")) return asin(a) / D;
            if (!strcmp(name, "acos")) return acos(a) / D;
            if (!strcmp(name, "atan")) return atan(a) / D;
            if (!strcmp(name, "ln"))  { if (a <= 0) { err = "Logaritmo inválido"; return 0; } return log(a); }
            if (!strcmp(name, "log")) { if (a <= 0) { err = "Logaritmo inválido"; return 0; } return log10(a); }
            if (!strcmp(name, "abs")) return fabs(a);
            if (!strcmp(name, "redondo") || !strcmp(name, "round")) return round(a);
            err = "Función desconocida";
            return 0;
        }
        err = *p ? "Sintaxis" : "Incompleto";
        return 0;
    }
};

}  // namespace

bool CalculatorApp::evaluate(const char* expr, double ans, double& out, const char*& err) {
    Parser ps;
    ps.p = expr; ps.ans = ans;
    double v = ps.expr();
    ps.skip();
    if (!ps.err && *ps.p) ps.err = "Sintaxis";
    if (!ps.err && (isnan(v) || isinf(v))) ps.err = "Fuera de rango";
    err = ps.err;
    out = v;
    return !err;
}

void CalculatorApp::format(double v, char* out, size_t n) {
    if (fabs(v) < 1e-12) v = 0;
    if (fabs(v) >= 1e12 || (fabs(v) < 1e-6 && v != 0)) { snprintf(out, n, "%.6e", v); return; }
    snprintf(out, n, "%.10f", v);
    // Quitar ceros sobrantes.
    char* dot = strchr(out, '.');
    if (dot) {
        char* end = out + strlen(out) - 1;
        while (end > dot && *end == '0') *end-- = 0;
        if (end == dot) *end = 0;
    }
}

// --- App ---------------------------------------------------------------------

void CalculatorApp::onKey(const KeyEvent& e) {
    if (e.key == Key::Esc || (e.key == Key::Char && e.ch == '`' && !e.mods)) {
        if (_edit.length() == 0) { requestClose(); return; }
        _edit.clear(); _preview[0] = 0; _recall = -1; requestRedraw(); return;
    }
    if (e.key == Key::Up || e.key == Key::Down) {
        if (_count == 0) return;
        if (e.key == Key::Up) _recall = _recall < 0 ? _count - 1 : (_recall > 0 ? _recall - 1 : 0);
        else                  _recall = _recall < 0 ? -1 : (_recall + 1 < _count ? _recall + 1 : -1);
        _edit.set(_recall >= 0 ? _hist[_recall].expr : "");
    } else {
        // Al empezar con un operador se continúa con el resultado anterior.
        if (e.key == Key::Char && _edit.length() == 0 && _count > 0 && strchr("+-*/^%", e.ch)) _edit.set("ans");
        LineEdit::Result r = _edit.onKey(e);
        if (r == LineEdit::Result::Enter) {
            if (_edit.length() == 0) return;
            double v; const char* err;
            if (_count == HIST) { memmove(_hist, _hist + 1, sizeof(Line) * (HIST - 1)); --_count; }
            Line& l = _hist[_count++];
            snprintf(l.expr, sizeof(l.expr), "%s", _edit.text());
            l.error = !evaluate(_edit.text(), _ans, v, err);
            if (l.error) snprintf(l.result, sizeof(l.result), "%s", err);
            else { _ans = v; format(v, l.result, sizeof(l.result)); }
            _edit.clear();
            _recall = -1;
        }
    }
    // Vista previa del resultado.
    double v; const char* err;
    if (_edit.length() && evaluate(_edit.text(), _ans, v, err)) { _preview[0] = '='; format(v, _preview + 1, sizeof(_preview) - 1); }
    else _preview[0] = 0;
    _cursorOn = true; _blink = 0;
    requestRedraw();
}

void CalculatorApp::onTick(uint32_t now) {
    if (now - _blink > 500) { _blink = now; _cursorOn = !_cursorOn; requestRedraw(); }
}

void CalculatorApp::onDraw(LovyanGFX& g, const Rect& a) {
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    const bool classic = theme::style() == theme::Style::Clasico;
    const int lineH = 10;
    const int editH = 22;
    const int histBottom = a.y + a.h - editH - 14;

    // Historial: operación a la izquierda, resultado a la derecha.
    int y = histBottom;
    for (int i = _count - 1; i >= 0 && y - lineH * 2 >= a.y; --i) {
        const Line& l = _hist[i];
        g.setTextDatum(lgfx::textdatum_t::middle_right);
        g.setTextColor(l.error ? theme::ERR_RED : fg);
        char r[28]; snprintf(r, sizeof(r), l.error ? "%s" : "= %s", l.result);
        ui::drawText(g, r, a.x + a.w - 4, y - 4);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(dim);
        ui::drawTextFit(g, l.expr, a.x + 4, y - 4 - lineH, a.w - 8);
        y -= lineH * 2 + 1;
    }
    if (_count == 0) {
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(dim);
        ui::drawText(g, "Ej.: 2+3*4   (1+2)^2   raiz(2)", a.x + 6, a.y + 14);
        ui::drawText(g, "    sen(30)  15%*200   ans/2", a.x + 6, a.y + 26);
        ui::drawText(g, "Ángulos en grados. Fn+; Fn+. historial", a.x + 6, a.y + 40);
    }

    // Campo de edición
    int ey = a.y + a.h - editH - 12;
    uint16_t box = classic ? theme::WHITE : theme::CHARCOAL_DARK;
    g.fillRoundRect(a.x + 3, ey, a.w - 6, editH, 3, box);
    g.drawRoundRect(a.x + 3, ey, a.w - 6, editH, 3, theme::ORANGE);
    _edit.draw(g, a.x + 8, ey + 7, a.w - 16, classic ? theme::BLACK : theme::WHITE, theme::ORANGE, _cursorOn);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, _preview, a.x + a.w - 8, ey + 16);

    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(dim);
    ui::drawTextFit(g, "Enter calcular · Esc borrar · ans=último", a.x + 4, a.y + a.h - 5, a.w - 8);
}
