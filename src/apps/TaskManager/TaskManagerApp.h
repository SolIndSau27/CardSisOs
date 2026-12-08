/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/TaskManager/TaskManagerApp.h — Apps abiertas y uso de recursos.
 */
#pragma once
#include "apps/App.h"

class TaskManagerApp : public App {
public:
    static App* create() { return new TaskManagerApp(); }
    void onOpen() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

private:
    void drawApps(LovyanGFX& g, const Rect& a);
    void drawPerf(LovyanGFX& g, const Rect& a);
    void sample();

    static constexpr int HIST = 120;     // 2 minutos, una muestra por segundo
    uint8_t  _heapPct[HIST] = {};        // % de memoria usada
    int8_t   _rssi[HIST] = {};
    int      _n = 0;
    int      _tab = 0;                   // 0 = apps, 1 = rendimiento
    int      _sel = 0;
    uint32_t _last = 0;
    uint32_t _loopCount = 0;
};
