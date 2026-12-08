/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/NetMonitor/NetMonitorApp.h — Monitor de red: redes WiFi, canales,
 * señal, ping, equipos de la red local y prueba de velocidad.
 */
#pragma once
#include "apps/App.h"
#include "ui/LineEdit.h"

class NetMonitorApp : public App {
public:
    void onOpen() override;
    void onClose() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

private:
    enum Tab { T_NETS, T_CHAN, T_SIGNAL, T_PING, T_DEVICES, T_SPEED, T_AUDIT, T_COUNT };
    static constexpr int MAX_AP = 40;
    struct Ap { char ssid[33]; char bssid[18]; int8_t rssi; uint8_t ch; const char* auth; };

    void collectScan();
    void drawNets(LovyanGFX& g, const Rect& a);
    void drawChannels(LovyanGFX& g, const Rect& a);
    void drawSignal(LovyanGFX& g, const Rect& a);
    void drawPing(LovyanGFX& g, const Rect& a);
    void drawDevices(LovyanGFX& g, const Rect& a);
    void drawPorts(LovyanGFX& g, const Rect& a);
    void drawAudit(LovyanGFX& g, const Rect& a);
    int  weakWifiCount(bool list[8], int ssidIdx[8]) const;
    void drawSpeed(LovyanGFX& g, const Rect& a);
    void notConnected(LovyanGFX& g, const Rect& a);

    int      _tab = T_NETS;
    Ap       _ap[MAX_AP];
    int      _apN = 0;
    bool     _scanPending = false;
    uint32_t _lastScan = 0;
    int      _sel = 0, _scroll = 0;
    bool     _detail = false;

    static constexpr int SIG_N = 110;
    int8_t   _sig[SIG_N] = {};
    int      _sigN = 0;
    uint32_t _lastSig = 0;

    LineEdit _host;
    bool     _hostEditing = true;
    int      _devSel = 0, _devScroll = 0;
    bool     _portView = false;
    float    _speedHist[5] = {};
    int      _speedN = 0;
    bool     _speedWasRunning = false;
    uint32_t _blink = 0;
};

App* createNetMonitorApp();
