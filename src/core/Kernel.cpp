/*
 * SaucedoOS — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/Kernel.cpp
 *
 * Doble buffer: todo se dibuja en un sprite de 240x135x16 bits (~64 KB de
 * RAM interna) y se envía completo a la pantalla, así no hay parpadeo.
 * Sólo se redibuja cuando algo cambia (tecla, reloj, batería, toast).
 */
#include "Kernel.h"
#include "Clock.h"
#include "Settings.h"
#include "Theme.h"
#include "Version.h"
#include "hal/Hal.h"
#include "apps/AppRegistry.h"
#include "ui/Desktop.h"
#include "ui/Splash.h"
#include "ui/Taskbar.h"
#include "ui/Text.h"
#include "ui/Toast.h"

#include <M5Unified.h>
#include <stdio.h>

namespace kernel {

static M5Canvas* s_canvas = nullptr;
static Desktop   s_desktop;
static Taskbar   s_taskbar;
static Toast     s_toast;
static bool      s_dirty = true;
static uint32_t  s_lastStatusCheck = 0;
static uint32_t  s_frames = 0, s_fps = 0, s_fpsWindow = 0;

static constexpr uint32_t FRAME_MS = 33;      // ~30 fps máximo

M5Canvas& canvas() { return *s_canvas; }
uint32_t  fps()    { return s_fps; }
void requestRedraw() { s_dirty = true; }

void notify(const char* s) {
    s_toast.show(s);
    s_dirty = true;
}

void launch(const AppInfo& app) {
    hal::beep(2600, 25);
    if (!app.create) {
        char msg[64];
        snprintf(msg, sizeof(msg), "%s: disponible pronto", app.title);
        notify(msg);
        return;
    }
    // Fase 2: crear la ventana en el gestor de ventanas.
    notify("Gestor de ventanas: Fase 2");
}

static void render() {
    M5Canvas& c = *s_canvas;
    uint32_t now = millis();
    s_desktop.draw(c);
    s_taskbar.draw(c, false, nullptr, 0);
    s_toast.draw(c, now);
    c.pushSprite(0, 0);
    ++s_frames;
}

static void handleKey(const KeyEvent& e) {
    if (settings::get().keyClick && !e.repeat) hal::clickSound();

    if (e.key == Key::Start) {
        notify("Menú Inicio: llega en la Fase 2");
        return;
    }
    bool handled = false;
    const AppInfo* open = s_desktop.onKey(e, handled);
    if (open) launch(*open);
    if (handled) s_dirty = true;
}

void begin() {
    hal::begin();

    s_canvas = new M5Canvas(&M5.Display);
    s_canvas->setColorDepth(16);
    if (!s_canvas->createSprite(theme::SCREEN_W, theme::SCREEN_H)) {
        // Sin RAM para el doble buffer: no debería pasar en el ESP32-S3.
        M5.Display.fillScreen(theme::ERR_RED);
        M5.Display.drawString("Sin memoria para el buffer de video", 4, 4);
        for (;;) delay(1000);
    }
    ui::setupText(*s_canvas);

    splash::play(*s_canvas);

    splash::progress(*s_canvas, 15, "Cargando configuración…");
    settings::load();
    const auto& cfg = settings::get();
    hal::setBrightness(cfg.brightness);
    hal::setVolume(cfg.volume);
    delay(120);

    char msg[48];
    snprintf(msg, sizeof(msg), "Hardware: %s", hal::board().name);
    splash::progress(*s_canvas, 40, msg);
    delay(250);

    splash::progress(*s_canvas, 60, "Zona horaria: America/Chihuahua");
    sysclock::begin(cfg.tzPosix);
    delay(120);

    splash::progress(*s_canvas, 80, "Montando microSD…");
    bool sd = hal::sdMount();
    splash::progress(*s_canvas, 95, sd ? "microSD lista" : "Sin microSD");
    delay(200);

    s_desktop.begin();
    splash::progress(*s_canvas, 100, "Listo");
    delay(150);

    hal::beep(1800, 40);
    if (!sd) notify("Inserta una microSD para usar archivos");

    Serial.printf("[%s %s] %s, heap libre %u B\n", SAUCEDOOS_NAME, SAUCEDOOS_VERSION,
                  hal::board().name, (unsigned)hal::freeHeap());
    s_dirty = true;
}

void loop() {
    uint32_t start = millis();
    hal::update();

    KeyEvent e;
    while (hal::pollKey(e)) handleKey(e);

    if (s_toast.expired(start)) s_dirty = true;

    if (start - s_lastStatusCheck >= 1000) {
        s_lastStatusCheck = start;
        if (s_taskbar.needsRefresh()) s_dirty = true;
    }

    if (s_dirty) {
        s_dirty = false;
        render();
    }

    if (start - s_fpsWindow >= 1000) {
        s_fps = s_frames;
        s_frames = 0;
        s_fpsWindow = start;
    }

    uint32_t elapsed = millis() - start;
    if (elapsed < FRAME_MS) delay(FRAME_MS - elapsed);
}

}  // namespace kernel
