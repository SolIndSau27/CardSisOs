/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Taskbar.h — Barra de tareas: Inicio, apps abiertas, reloj y batería.
 */
#pragma once
#include <stdint.h>

#include <M5GFX.h>
#include "Icons.h"
#include "Anim.h"

struct TaskbarItem {
    const char* label;
    bool        active;
    ui::Icon    icon;
};

class Taskbar {
public:
    // items: ventanas abiertas (la Fase 2 las llena desde el gestor de ventanas)
    void draw(LovyanGFX& g, bool startOpen, const TaskbarItem* items, int count);

    // true si cambió algo visible (minuto o batería) desde el último dibujo.
    bool needsRefresh() const;

private:
    void drawBattery(LovyanGFX& g, int rightX, int y);
    void drawModern(LovyanGFX& g, bool startOpen, const TaskbarItem* items, int count);
    void drawWifi(LovyanGFX& g, int wx, int wy);

    static constexpr int MAX_ITEMS = 8;
    anim::Follow _pill[MAX_ITEMS];      // ancho del indicador bajo cada ícono
    anim::Follow _groupX;               // el grupo centrado se desliza al abrir/cerrar apps

    char _lastClock[8] = "";
    int  _lastBattery  = -2;
};
