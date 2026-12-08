/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Anim.cpp
 */
#include "Anim.h"
#include "core/Settings.h"
#include <math.h>

namespace anim {

static uint32_t s_until = 0;

bool enabled() { return settings::get().animations; }

void keepAlive(uint32_t until) {
    if (!enabled()) return;
    if ((int32_t)(until - s_until) > 0) s_until = until;
}

bool active(uint32_t now) { return enabled() && (int32_t)(s_until - now) > 0; }

float progress(uint32_t start, uint32_t dur, uint32_t now) {
    if (!enabled() || dur == 0) return 1.f;
    uint32_t el = now - start;
    if ((int32_t)el < 0) return 0.f;
    if (el >= dur) return 1.f;
    return (float)el / (float)dur;
}

int Follow::step(int target, uint32_t now) {
    if (!init || !enabled()) { v = (float)target; init = true; last = now; return target; }
    uint32_t dt = now - last;
    last = now;
    if (dt > 100) dt = 100;
    // Se acerca ~70 % cada 50 ms: rápido pero visible.
    float k = 1.f - powf(0.3f, dt / 50.f);
    v += (target - v) * k;
    if (fabsf(target - v) < 0.6f) v = (float)target;
    else keepAlive(now + 40);
    return (int)lroundf(v);
}

}  // namespace anim
