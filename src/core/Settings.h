/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Settings.h — Configuración persistente en NVS (flash interna).
 */
#pragma once
#include <stdint.h>

namespace settings {

struct Values {
    uint8_t brightness = 128;
    uint8_t volume     = 96;
    bool    keyClick   = true;
    uint8_t wifiMode   = 0;                 // forma de conexión que funcionó con el módem (ver net)
    uint8_t uiStyle    = 0;                 // theme::Style (0 Carbón, 1 Naranja, 2 Clásico)
    char    tzName[40] = "America/Chihuahua";
    char    tzPosix[24]= "CST6";            // Chihuahua: UTC-6 sin horario de verano
    char    ntpServer[40] = "pool.ntp.org";
    char    wifiSsid[33] = "";
    char    wifiPass[65] = "";
};

void    load();
void    save();
Values& get();

}  // namespace settings
