/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Icons.cpp — Cada ícono se diseña en una cuadrícula de 24x24 unidades
 * y se escala al tamaño pedido.
 */
#include "Icons.h"
#include "Logo.h"
#include "core/Theme.h"
#include <M5GFX.h>
#include <math.h>

namespace ui {


namespace {

struct Pen {
    LovyanGFX& g;
    int ox, oy;
    float s;
    int X(float v) const { return ox + (int)lroundf(v * s); }
    int Y(float v) const { return oy + (int)lroundf(v * s); }
    int L(float v) const { int r = (int)lroundf(v * s); return r < 1 ? 1 : r; }
    void rect(float x, float y, float w, float h, uint16_t c) { g.fillRect(X(x), Y(y), L(w), L(h), c); }
    void frame(float x, float y, float w, float h, uint16_t c) { g.drawRect(X(x), Y(y), L(w), L(h), c); }
    void rrect(float x, float y, float w, float h, float r, uint16_t c) { g.fillRoundRect(X(x), Y(y), L(w), L(h), (int)(r * s), c); }
    void circle(float x, float y, float r, uint16_t c) { g.fillCircle(X(x), Y(y), L(r), c); }
    void hline(float x, float y, float w, uint16_t c) { g.drawFastHLine(X(x), Y(y), L(w), c); }
    void tri(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) {
        g.fillTriangle(X(x0), Y(y0), X(x1), Y(y1), X(x2), Y(y2), c);
    }
};

constexpr uint16_t FOLDER_Y   = theme::rgb(0xF5, 0xB7, 0x3B);
constexpr uint16_t FOLDER_YD  = theme::rgb(0xD0, 0x8E, 0x1E);
constexpr uint16_t TERM_GREEN = theme::rgb(0x5A, 0xE0, 0x6A);
constexpr uint16_t BLUE       = theme::rgb(0x3A, 0x8D, 0xDE);

void folder(Pen& p) {
    p.rrect(1, 5, 9, 4, 1, FOLDER_YD);
    p.rrect(1, 7, 22, 14, 2, FOLDER_YD);
    p.rrect(1, 9, 22, 12, 2, FOLDER_Y);
}

void page(Pen& p, uint16_t paper) {
    p.rect(5, 2, 12, 20, paper);
    p.rect(5, 2, 14, 2, paper);
    p.tri(17, 2, 19, 4, 17, 4, theme::GRAY);
    p.rect(17, 4, 2, 18, paper);
    p.rect(19, 4, 1, 18, theme::GRAY);
    p.rect(5, 22, 15, 1, theme::GRAY);
}

void notepad(Pen& p) {
    page(p, theme::WHITE);
    for (int i = 0; i < 5; ++i) p.hline(7, 7 + i * 3, 10, theme::GRAY);
    p.rect(4, 2, 2, 21, theme::ORANGE);                     // margen naranja
}

void fileIcon(Pen& p) {
    page(p, theme::GRAY_LIGHT);
    for (int i = 0; i < 3; ++i) p.hline(8, 9 + i * 3, 8, theme::GRAY_DARK);
}

void gear(Pen& p) {
    const int cx = p.X(12), cy = p.Y(12);
    for (int i = 0; i < 8; ++i) {                    // dientes
        float a = i * 45.f;
        p.g.fillArc(cx, cy, p.L(11.5f), p.L(7), a - 11.f, a + 11.f, theme::GRAY_LIGHT);
    }
    p.g.fillCircle(cx, cy, p.L(8.5f), theme::GRAY_LIGHT);
    p.g.fillCircle(cx, cy, p.L(3.5f), theme::CHARCOAL_DARK);
    p.g.fillCircle(cx, cy, p.L(1.8f), theme::ORANGE);
}

void terminal(Pen& p) {
    p.rrect(1, 3, 22, 18, 2, theme::GRAY_LIGHT);
    p.rect(2, 6, 20, 14, theme::BLACK);
    p.rect(2, 4, 20, 2, theme::GRAY_DARK);
    p.tri(4, 9, 8, 12, 4, 15, TERM_GREEN);
    p.tri(4, 10, 6.5f, 12, 4, 14, theme::BLACK);
    p.rect(10, 15, 6, 2, TERM_GREEN);
}

void calculator(Pen& p) {
    p.rrect(4, 1, 16, 22, 2, theme::GRAY_DARK);
    p.rect(6, 3, 12, 5, theme::rgb(0xB8, 0xD8, 0xB0));
    for (int r = 0; r < 3; ++r)
        for (int c = 0; c < 3; ++c)
            p.rect(6 + c * 4.3f, 10 + r * 4.2f, 3, 3, c == 2 ? theme::ORANGE : theme::GRAY_LIGHT);
}

void taskManager(Pen& p) {
    p.rrect(1, 2, 22, 16, 2, theme::GRAY_LIGHT);
    p.rect(2, 3, 20, 14, theme::CHARCOAL_DARK);
    p.rect(9, 18, 6, 3, theme::GRAY);
    p.rect(6, 21, 12, 1, theme::GRAY);
    const float h[5] = {4, 8, 6, 11, 7};
    for (int i = 0; i < 5; ++i) p.rect(4 + i * 3.6f, 16 - h[i], 2.4f, h[i], i == 3 ? theme::ORANGE : TERM_GREEN);
}

void about(Pen& p) {
    p.rrect(0, 0, 24, 24, 4, theme::CHARCOAL_DARK);
    p.g.drawRoundRect(p.X(0), p.Y(0), p.L(24), p.L(24), (int)(4 * p.s), theme::ORANGE);
    int h = p.L(16);
    drawLogo(p.g, p.X(12), p.Y(12), h);
}

void serialMon(Pen& p) {
    p.rrect(1, 3, 22, 18, 2, theme::GRAY_LIGHT);
    p.rect(2, 4, 20, 16, theme::BLACK);
    for (int i = 0; i < 4; ++i) p.hline(4, 7 + i * 3.5f, 8 + (i % 2) * 6, i == 3 ? theme::ORANGE : TERM_GREEN);
}

void modbus(Pen& p) {
    p.rect(2, 10, 20, 2, theme::GRAY_LIGHT);
    for (int i = 0; i < 3; ++i) {
        p.rect(3 + i * 7, 4, 4, 6, theme::GRAY_LIGHT);
        p.rrect(1 + i * 7, 14, 8, 7, 1, i == 1 ? theme::ORANGE : BLUE);
        p.rect(4 + i * 7, 12, 2, 2, theme::GRAY_LIGHT);
    }
}

void sensor(Pen& p) {
    p.rrect(9, 2, 6, 14, 3, theme::GRAY_LIGHT);
    p.circle(12, 18, 5, theme::GRAY_LIGHT);
    p.circle(12, 18, 3.4f, theme::ERR_RED);
    p.rect(11, 6, 2, 11, theme::ERR_RED);
    for (int i = 0; i < 3; ++i) p.hline(16, 5 + i * 3, 3, theme::GRAY);
}

// Monitor de red: arcos de WiFi sobre una gráfica.
void network(Pen& p) {
    p.rrect(1, 13, 22, 10, 2, theme::CHARCOAL_LIGHT);
    const float pts[] = {20, 17, 19, 15, 18, 20};
    for (int i = 0; i < 6; ++i) p.rect(3 + i * 3.2f, pts[i], 2, 22 - pts[i], i == 4 ? theme::ORANGE : BLUE);
    const int cx = p.X(12), cy = p.Y(11);
    for (int r = 0; r < 3; ++r)
        p.g.fillArc(cx, cy, p.L(4 + r * 3.5f), p.L(2.6f + r * 3.5f), 225, 315, r == 0 ? theme::ORANGE : theme::GRAY_LIGHT);
    p.circle(12, 10.5f, 1.4f, theme::ORANGE);
}

void generic(Pen& p) {
    p.rrect(2, 2, 20, 20, 3, theme::GRAY_DARK);
    p.rect(2, 2, 20, 5, theme::ORANGE);
}

// Acordeón: tapas rojas con botones y fuelle plegado al centro.
void accordion(Pen& p) {
    constexpr uint16_t RED  = theme::rgb(0xC8, 0x24, 0x2A);
    constexpr uint16_t REDD = theme::rgb(0x7A, 0x12, 0x16);
    p.rect(7, 5, 10, 15, REDD);                          // fuelle
    for (int i = 0; i < 5; ++i) p.rect(7.5f + i * 2, 5, 1, 15, theme::rgb(0xF0, 0x80, 0x70));
    p.rrect(1, 3, 7, 19, 1.5f, RED);                     // tapa de bajos
    p.rrect(16, 3, 7, 19, 1.5f, RED);                    // tapa de melodía
    for (int i = 0; i < 3; ++i) p.circle(4.5f, 7 + i * 5, 1.2f, theme::WHITE);
    for (int i = 0; i < 4; ++i) p.circle(19.5f, 6 + i * 4, 1.2f, theme::WHITE);
    p.rect(1, 2, 22, 1, theme::GRAY_LIGHT);              // correa
}

// Tienda: bolsa naranja con asas y una flecha de descarga.
void store(Pen& p) {
    p.rrect(3, 7, 18, 15, 3, theme::ORANGE);
    p.rect(3, 7, 18, 3, theme::ORANGE_DARK);
    p.g.drawArc(p.X(12), p.Y(8), p.L(5), p.L(4), 180, 360, theme::GRAY_LIGHT);
    p.rect(11, 11, 2, 6, theme::WHITE);
    p.tri(8, 15, 16, 15, 12, 19.5f, theme::WHITE);
}

// Juego: control con cruceta y botones.
void game(Pen& p) {
    constexpr uint16_t BODY = theme::rgb(0x5B, 0x4F, 0xD6);
    p.rrect(1, 7, 22, 12, 5, BODY);
    p.circle(5, 17, 3.5f, BODY);
    p.circle(19, 17, 3.5f, BODY);
    p.rect(5, 12, 6, 2, theme::WHITE);
    p.rect(7, 10, 2, 6, theme::WHITE);
    p.circle(16, 11.5f, 1.3f, theme::ORANGE);
    p.circle(19, 14, 1.3f, theme::rgb(0x5A, 0xE0, 0x6A));
}

// Script Lua: luna azul con su satélite.
void script(Pen& p) {
    constexpr uint16_t NAVY = theme::rgb(0x00, 0x00, 0x80);
    p.circle(11, 13, 9, NAVY);
    p.circle(14, 10, 3, theme::WHITE);
    p.circle(20.5f, 3.5f, 2.5f, NAVY);
}

// Reloj / cronómetro.
void clockIcon(Pen& p) {
    p.circle(12, 13, 10, theme::GRAY_LIGHT);
    p.circle(12, 13, 8.5f, theme::CHARCOAL_DARK);
    p.rect(10, 1, 4, 2, theme::GRAY_LIGHT);
    p.rect(11.5f, 6, 1.5f, 7.5f, theme::WHITE);
    p.g.drawLine(p.X(12), p.Y(13), p.X(16), p.Y(16), theme::ORANGE);
    p.circle(12, 13, 1.2f, theme::ORANGE);
}

// Clima: sol detrás de una nube.
void weather(Pen& p) {
    constexpr uint16_t SUN = theme::rgb(0xF5, 0xC2, 0x3B);
    p.circle(15, 8, 6, SUN);
    p.circle(8, 16, 5, theme::WHITE);
    p.circle(14, 14, 6, theme::WHITE);
    p.circle(19, 17, 4, theme::WHITE);
    p.rect(5, 17, 16, 4, theme::WHITE);
}

}  // namespace

void drawIcon(LovyanGFX& g, Icon icon, int x, int y, int size) {
    Pen p{g, x, y, size / 24.0f};
    switch (icon) {
        case Icon::Files:         folder(p); break;
        case Icon::Folder:        folder(p); break;
        case Icon::Notepad:       notepad(p); break;
        case Icon::File:          fileIcon(p); break;
        case Icon::Settings:      gear(p); break;
        case Icon::Terminal:      terminal(p); break;
        case Icon::Calculator:    calculator(p); break;
        case Icon::TaskManager:   taskManager(p); break;
        case Icon::About:         about(p); break;
        case Icon::SerialMonitor: serialMon(p); break;
        case Icon::Modbus:        modbus(p); break;
        case Icon::Sensor:        sensor(p); break;
        case Icon::Accordion:     accordion(p); break;
        case Icon::Network:       network(p); break;
        case Icon::Store:         store(p); break;
        case Icon::Game:          game(p); break;
        case Icon::Script:        script(p); break;
        case Icon::Clock:         clockIcon(p); break;
        case Icon::Weather:       weather(p); break;
        default:                  generic(p); break;
    }
}

}  // namespace ui
