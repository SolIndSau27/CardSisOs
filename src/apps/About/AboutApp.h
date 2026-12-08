/*
 * SaucedoOS — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/About/AboutApp.h — "Acerca de": versión, hardware, memoria y contacto.
 */
#pragma once
#include "apps/App.h"

class AboutApp : public App {
public:
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& a) override;
    void onTick(uint32_t now) override;

    static App* create() { return new AboutApp(); }

private:
    uint32_t _lastRefresh = 0;
};
