/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Clock.cpp
 */
#include "Clock.h"
#include <Arduino.h>
#include <time.h>
#include <stdio.h>

namespace sysclock {

void begin(const char* tzPosix) { setTimezone(tzPosix); }

void setTimezone(const char* tzPosix) {
    setenv("TZ", tzPosix, 1);
    tzset();
}

void startNtp(const char* server, const char* tzPosix) {
    configTzTime(tzPosix, server, "time.google.com");
}

bool isValid() { return time(nullptr) > 1700000000; }   // posterior a nov/2023

void formatHHMM(char* out, size_t n) {
    if (!isValid()) { snprintf(out, n, "--:--"); return; }
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    snprintf(out, n, "%02d:%02d", tmv.tm_hour, tmv.tm_min);
}

void formatDate(char* out, size_t n) {
    if (!isValid()) { snprintf(out, n, "--/--/----"); return; }
    time_t t = time(nullptr);
    struct tm tmv;
    localtime_r(&t, &tmv);
    snprintf(out, n, "%02d/%02d/%04d", tmv.tm_mday, tmv.tm_mon + 1, tmv.tm_year + 1900);
}

}  // namespace sysclock
