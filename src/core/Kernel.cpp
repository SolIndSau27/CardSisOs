/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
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
#include "WindowManager.h"
#include "net/Net.h"
#include "net/Updater.h"
#include "apps/Settings/SettingsApp.h"
#include "apps/AppRegistry.h"
#include "ui/Splash.h"
#include "ui/StartMenu.h"
#include "ui/Taskbar.h"
#include "ui/Text.h"
#include "ui/Toast.h"
#include "ui/Anim.h"
#include "ui/Wallpaper.h"
#include <ctype.h>

#include <M5Unified.h>
#include <stdio.h>

namespace kernel {

static M5Canvas* s_canvas = nullptr;
static Taskbar   s_taskbar;
static Toast     s_toast;
static StartMenu s_start;
static uint32_t  s_lastTick = 0;
static bool      s_autoCheck = false;   // revisión de actualizaciones al conectar
static uint8_t   s_lastNet = 255;
static bool      s_dirty = true;
static uint32_t  s_lastStatusCheck = 0;
static uint32_t  s_frames = 0, s_fps = 0, s_fpsWindow = 0;

static constexpr uint32_t FRAME_MS = 33;      // ~30 fps máximo
static constexpr uint32_t ANIM_FRAME_MS = 20; // durante animaciones
static constexpr uint32_t TICK_MS  = 50;      // onTick de las apps: 20 veces/seg.

M5Canvas& canvas() { return *s_canvas; }
uint32_t  fps()    { return s_fps; }
void requestRedraw() { s_dirty = true; }

void notify(const char* s) {
    s_toast.show(s);
    s_dirty = true;
}

void launch(const AppInfo& app) {
    hal::beep(2600, 25);
    char msg[64];
    switch (wm::open(app)) {
        case wm::OpenResult::Opened:
        case wm::OpenResult::Focused:
            break;
        case wm::OpenResult::NotAvailable:
            snprintf(msg, sizeof(msg), "%s: disponible pronto", app.title);
            notify(msg);
            break;
        case wm::OpenResult::TooMany:
            notify("Cierra una ventana primero (Ctrl+W)");
            break;
        case wm::OpenResult::NoMemory:
            notify("Memoria insuficiente para abrir la app");
            break;
    }
    s_dirty = true;
}

static void render() {
    M5Canvas& c = *s_canvas;
    uint32_t now = millis();

    // Inicio: sólo el fondo de pantalla; las apps se abren desde el menú.
    // Durante una animación de ventana el escritorio se ve detrás.
    if (wm::needsBackdrop()) {
        ui::drawWallpaper(c, theme::SCREEN_W, theme::DESKTOP_H);
        wm::draw(c);
    } else if (!wm::draw(c)) {
        ui::drawWallpaper(c, theme::SCREEN_W, theme::DESKTOP_H);
    }
    wm::drawEffects(c);

    TaskbarItem items[wm::MAX_WINDOWS];
    int n = wm::count(), f = wm::focused();
    for (int i = 0; i < n; ++i) items[i] = TaskbarItem{wm::at(i).info->label, i == f, wm::at(i).info->icon};
    s_taskbar.draw(c, s_start.isOpen(), items, n);

    s_start.draw(c);
    wm::drawSwitcher(c);
    s_toast.draw(c, now);
#ifdef CARDSISOS_DEV
    // Modo desarrollador: FPS y memoria libre en la esquina superior derecha.
    char dbg[24];
    snprintf(dbg, sizeof(dbg), "%ufps %uK", (unsigned)s_fps, (unsigned)(hal::freeHeap() / 1024));
    c.setTextDatum(lgfx::textdatum_t::top_right);
    c.fillRect(theme::SCREEN_W - ui::textWidth(dbg) - 2, 0, ui::textWidth(dbg) + 2, 9, theme::BLACK);
    c.setTextColor(theme::OK_GREEN);
    ui::drawText(c, dbg, theme::SCREEN_W - 1, 1);
#endif
    c.pushSprite(0, 0);
    ++s_frames;
}

static void handleStartAction(StartMenu::Action a) {
    switch (a) {
        case StartMenu::Action::Launch:      if (s_start.app()) launch(*s_start.app()); break;
        case StartMenu::Action::ShowDesktop: wm::showDesktop(); break;
        case StartMenu::Action::Reboot:
            notify("Reiniciando…");
            render();
            delay(400);
            hal::reboot();
            break;
        default: break;
    }
}

static void handleKey(const KeyEvent& e) {
    if (e.up) { wm::onKeyUp(e); return; }        // sólo para instrumentos/juegos

    // Clic de teclado, salvo en apps que lo desactivan (instrumentos).
    App* fa = wm::focusedApp();
    bool clickOk = s_start.isOpen() || !fa || fa->wantsKeyClick();
    if (settings::get().keyClick && !e.repeat && clickOk) hal::clickSound();
    s_dirty = true;

    // 1. Alt + Tab tiene prioridad sobre todo.
    if (e.key == Key::Switch)    { s_start.close(); wm::switchNext(); return; }
    if (e.key == Key::SwitchEnd) { wm::switchCommit(); return; }
    if (wm::switching()) {
        if (e.key == Key::Esc) wm::switchCancel();
        return;
    }

    // 2. Menú Inicio.
    if (e.key == Key::Start) {
        if (s_start.isOpen()) s_start.close(); else s_start.open();
        return;
    }
    if (s_start.isOpen()) { handleStartAction(s_start.onKey(e)); return; }

    // 3. Atajos globales de ventanas.
    if (e.has(mods::Ctrl) && e.key == Key::Char) {
        switch (e.ch) {
            case 'w': case 'W': wm::closeFocused();    return;
            case 'm': case 'M': wm::minimizeFocused(); return;
            case 'd': case 'D': wm::showDesktop();     return;
            default: break;
        }
    }

    // 4. Ventana enfocada.
    if (wm::onKey(e)) return;

    // 5. Inicio (sin ventanas): Enter abre el menú; una letra lo abre ya
    //    buscando, como en Windows.
    if (e.key == Key::Enter) { s_start.open(); return; }
    if (e.key == Key::Char && !e.has(mods::Ctrl) && isalnum((unsigned char)e.ch)) {
        s_start.open();
        s_start.onKey(e);
        return;
    }
    s_dirty = false;
}

// La microSD quedó lista (al arrancar o más tarde, cuando una app la montó):
// restaurar/respaldar la configuración y leer las apps instaladas.
static bool s_sdReady = false;
static bool onSdReady() {
    s_sdReady = true;
    bool restored = false;
    if (settings::wasEmpty() && settings::restoreFromSd()) {
        // Memoria de configuración vacía (p. ej. tras grabar el .bin completo
        // por USB): se restaura la copia de la microSD.
        restored = true;
        const auto& r = settings::get();
        hal::setBrightness(r.brightness);
        hal::setVolume(r.volume);
        theme::style() = (theme::Style)(r.uiStyle < theme::STYLE_COUNT ? r.uiStyle : (uint8_t)theme::Style::Moderno);
        if (r.wifiSsid[0]) net::connect(r.wifiSsid, r.wifiPass);
    } else {
        settings::backupToSd();             // mantener la copia al día
    }
    apps::scanUserApps();                   // apps Lua instaladas en /apps
    return restored;
}

void begin() {
    hal::begin();

    // El WiFi se enciende antes de reservar el buffer de video (64 KB) para
    // que tenga memoria interna contigua suficiente.
    settings::load();
    hal::setVolume(settings::get().volume);   // la melodía de arranque respeta el volumen
    Serial.printf("[boot] heap antes del WiFi: %u B\n", (unsigned)hal::freeHeap());
    net::begin();
    Serial.printf("[boot] heap después del WiFi: %u B\n", (unsigned)hal::freeHeap());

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
    const auto& cfg = settings::get();
    hal::setBrightness(cfg.brightness);
    hal::setVolume(cfg.volume);
    theme::style() = (theme::Style)(cfg.uiStyle < theme::STYLE_COUNT ? cfg.uiStyle : (uint8_t)theme::Style::Moderno);
    delay(120);

    char msg[48];
    snprintf(msg, sizeof(msg), "Hardware: %s", hal::board().name);
    splash::progress(*s_canvas, 40, msg);
    delay(250);

    splash::progress(*s_canvas, 60, "Zona horaria: America/Chihuahua");
    sysclock::begin(cfg.tzPosix);
    delay(120);

    splash::progress(*s_canvas, 70, cfg.wifiSsid[0] ? "Conectando WiFi…" : "WiFi sin configurar");

    splash::progress(*s_canvas, 80, "Montando microSD…");
    bool sd = hal::sdMount();
    splash::progress(*s_canvas, 95, sd ? "microSD lista" : "Sin microSD");
    bool restored = sd && onSdReady();
    delay(200);

    splash::progress(*s_canvas, 100, "Listo");
    delay(150);

    // Llegamos al escritorio: esta versión arranca bien. Si viene de una
    // actualización, se confirma y se cancela el regreso a la anterior.
    updater::confirmBootOk();

    if (!sd) notify("Inserta una microSD para usar archivos");
    else if (restored) notify("Configuración restaurada desde la microSD");

    Serial.printf("[%s %s] pantalla %dx%d\n", CARDSISOS_NAME, CARDSISOS_VERSION, (int)M5.Display.width(), (int)M5.Display.height());
    Serial.printf("[%s %s] %s, heap libre %u B\n", CARDSISOS_NAME, CARDSISOS_VERSION,
                  hal::board().name, (unsigned)hal::freeHeap());
    s_dirty = true;
}

void loop() {
    uint32_t start = millis();
    hal::update();

    KeyEvent e;
    while (hal::pollKey(e)) handleKey(e);

    if (s_toast.expired(start)) s_dirty = true;

    // La microSD se montó después del arranque (Explorador, Tienda…).
    if (!s_sdReady && hal::sdMounted()) {
        if (onSdReady()) notify("Configuración restaurada desde la microSD");
        s_dirty = true;
    }

    // Red y actualizaciones
    net::update(start);
    if ((uint8_t)net::state() != s_lastNet) { s_lastNet = (uint8_t)net::state(); s_dirty = true; }
    if (net::justConnected()) { updater::checkAsync(); s_autoCheck = true; }
    if (s_autoCheck) {
        auto st = updater::state();
        if (st == updater::State::Available) {
            s_autoCheck = false;
            char msg[64];
            snprintf(msg, sizeof(msg), "Actualización %s: Inicio › Configuración", updater::latestVersion());
            s_toast.show(msg, 6000);
            hal::beep(2400, 60);
            s_dirty = true;
        } else if (st == updater::State::UpToDate || st == updater::State::Error) {
            s_autoCheck = false;            // sin novedades: no se molesta al usuario
        }
    }

    if (start - s_lastTick >= TICK_MS) {
        s_lastTick = start;
        if (wm::tick(start)) s_dirty = true;
    }

    if (start - s_lastStatusCheck >= 1000) {
        s_lastStatusCheck = start;
        if (s_taskbar.needsRefresh()) s_dirty = true;
    }

    const bool animating = anim::active(start);
    if (s_dirty || animating) {
        s_dirty = false;
        render();
    }

    if (start - s_fpsWindow >= 1000) {
#ifdef CARDSISOS_DEV
        s_dirty = true;   // refrescar el contador aunque no haya cambios
        Serial.printf("[dev] fps=%u heap=%u min=%u ventanas=%d\n", (unsigned)s_frames,
                      (unsigned)hal::freeHeap(), (unsigned)hal::minFreeHeap(), wm::count());
#endif
        s_fps = s_frames;
        s_frames = 0;
        s_fpsWindow = start;
    }

    // Durante animaciones se apunta a ~50 cuadros por segundo.
    uint32_t elapsed = millis() - start;
    uint32_t frame = animating ? ANIM_FRAME_MS : FRAME_MS;
    if (elapsed < frame) delay(frame - elapsed);
}

}  // namespace kernel
