/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Sensors/SensorsApp.h — Sensores: buscador I2C del puerto Grove con
 * lectura de sensores comunes, entradas analógicas G1/G2 e IMU del ADV.
 */
#pragma once
#include "apps/App.h"

class SensorsApp : public App {
public:
    void onOpen() override;
    void onClose() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

private:
    enum Tab { T_I2C, T_ANALOG, T_IMU, T_COUNT };
    struct Bmp { bool ok; uint16_t T1; int16_t T2, T3; uint16_t P1; int16_t P2, P3, P4, P5, P6, P7, P8, P9; };

    void setTab(int t);
    void scanI2c();
    void readI2c();
    bool readSht(uint8_t addr, float& t, float& h);
    bool readBmp(uint8_t addr, float& t, float& p);
    void drawI2c(LovyanGFX& g, const Rect& a);
    void drawAnalog(LovyanGFX& g, const Rect& a);
    void drawImu(LovyanGFX& g, const Rect& a);

    int      _tab = T_I2C;
    bool     _busOk = false;
    char     _err[48] = "";
    uint8_t  _found[24];
    int      _foundN = 0;
    uint32_t _last = 0;

    // Lecturas
    bool  _hasTH = false;  float _temp = 0, _hum = 0;
    bool  _hasP = false;   float _press = 0, _temp2 = 0;
    bool  _hasLux = false; float _lux = 0;
    uint8_t _bmpAddr = 0;
    Bmp   _bmp = {};

    static constexpr int HIST = 110;
    uint16_t _a1[HIST] = {}, _a2[HIST] = {};
    int      _aN = 0;
    float    _acc[3] = {}, _gyr[3] = {};
};

App* createSensorsApp();
