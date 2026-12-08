/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Settings/SettingsApp.h — Configuración: WiFi, actualizaciones,
 * estilo de la interfaz, brillo, volumen y sonido de teclas.
 */
#pragma once
#include "apps/App.h"

class SettingsApp : public App {
public:
    void onOpen() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& a) override;
    void onTick(uint32_t now) override;

    static App* create() { return new SettingsApp(); }
    // Abre directamente la página de actualizaciones (aviso del kernel).
    static void openUpdatesNext();

private:
    enum class Page : uint8_t { Main, Wifi, Password, Update, Diag };

    void keyMain(const KeyEvent& e);
    void keyWifi(const KeyEvent& e);
    void keyPassword(const KeyEvent& e);
    void freeForUpdate();
    void keyUpdate(const KeyEvent& e);

    void drawMain(LovyanGFX& g, const Rect& a);
    void drawWifi(LovyanGFX& g, const Rect& a);
    void drawPassword(LovyanGFX& g, const Rect& a);
    void drawUpdate(LovyanGFX& g, const Rect& a);
    void drawDiag(LovyanGFX& g, const Rect& a);
    int  _lastLogCount = -1;
    void drawHeader(LovyanGFX& g, const Rect& a, const char* title, const char* hint);

    Page _page = Page::Main;
    int  _sel = 0;
    int  _scroll = 0;

    // WiFi
    static constexpr int MAX_NETS = 24;
    char _nets[MAX_NETS][33];
    int8_t _netRssi[MAX_NETS];
    bool _netOpen[MAX_NETS];
    int  _netCount = 0;
    bool _scanWas = false;
    char _ssid[33] = "";
    char _pass[65] = "";
    bool _showPass = true;
    bool _editSsid = false;   // "Otra red": primero se escribe el nombre

    // Estado observado para redibujar sólo cuando cambia
    uint8_t _lastNet = 255, _lastUpd = 255;
    int     _lastProg = -1;
    uint32_t _lastBlink = 0;
};
