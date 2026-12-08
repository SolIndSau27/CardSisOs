/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Taskbar.h — Barra de tareas: Inicio, apps abiertas, reloj y batería.
 */
#pragma once
#include <stdint.h>

#include <M5GFX.h>

struct TaskbarItem {
    const char* label;
    bool        active;
};

class Taskbar {
public:
    // items: ventanas abiertas (la Fase 2 las llena desde el gestor de ventanas)
    void draw(LovyanGFX& g, bool startOpen, const TaskbarItem* items, int count);

    // true si cambió algo visible (minuto o batería) desde el último dibujo.
    bool needsRefresh() const;

private:
    void drawBattery(LovyanGFX& g, int rightX, int y);

    char _lastClock[8] = "";
    int  _lastBattery  = -2;
};
