/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Clock.h — Hora del sistema con zona horaria (America/Chihuahua).
 * El Cardputer no tiene RTC con batería: la hora se obtiene por NTP
 * (app Configuración, Fase 3). Mientras no haya hora válida se muestra "--:--".
 */
#pragma once
#include <stddef.h>

namespace sysclock {

void begin(const char* tzPosix);
void setTimezone(const char* tzPosix);
void startNtp(const char* server, const char* tzPosix);   // requiere WiFi
bool isValid();
void formatHHMM(char* out, size_t n);       // "14:05" o "--:--"
void formatDate(char* out, size_t n);       // "08/12/2026"

}  // namespace sysclock
