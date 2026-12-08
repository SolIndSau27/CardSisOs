/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * tools/preview/preview.cpp — Genera capturas PPM de la UI usando el mismo
 * código de dibujo que el firmware. Uso: ./preview <carpeta_salida>
 */
#include <M5GFX.h>
#include <stdio.h>
#include <string>
#include "core/Theme.h"
#include "ui/StartMenu.h"
#include "ui/Wallpaper.h"
#include "ui/Logo.h"
#include "ui/Splash.h"
#include "ui/Taskbar.h"
#include "ui/Text.h"
#include "ui/Toast.h"
#include "apps/AppRegistry.h"
#include "core/WindowManager.h"
#include "core/Settings.h"

void preview_setTime(uint32_t t);

static void save(LGFX_Sprite& s, const std::string& path) {
    FILE* f = fopen(path.c_str(), "wb");
    fprintf(f, "P6\n%d %d\n255\n", (int)s.width(), (int)s.height());
    for (int y = 0; y < s.height(); ++y)
        for (int x = 0; x < s.width(); ++x) {
            uint16_t c = s.readPixel(x, y);
            uint8_t rgb[3] = {(uint8_t)(((c >> 11) & 0x1F) * 255 / 31),
                              (uint8_t)(((c >> 5) & 0x3F) * 255 / 63),
                              (uint8_t)((c & 0x1F) * 255 / 31)};
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}

int main(int argc, char** argv) {
    std::string out = argc > 1 ? argv[1] : ".";
    LGFX_Sprite c;
    c.setColorDepth(16);
    c.createSprite(theme::SCREEN_W, theme::SCREEN_H);
    ui::setupText(c);
    settings::get().animations = false;      // capturas en el estado final

    const uint32_t ts[] = {200, 500, 900, 1300, 1600};
    for (uint32_t t : ts) {
        splash::drawFrame(c, t);
        save(c, out + "/splash_" + std::to_string(t) + ".ppm");
    }

    Taskbar tb;
    ui::drawWallpaper(c, theme::SCREEN_W, theme::DESKTOP_H);
    tb.draw(c, false, nullptr, 0);
    save(c, out + "/desktop.ppm");

    StartMenu menu; menu.open();
    ui::drawWallpaper(c, theme::SCREEN_W, theme::DESKTOP_H);
    tb.draw(c, true, nullptr, 0);
    menu.draw(c);
    save(c, out + "/start_menu.ppm");

    // Carpeta "Juegos y música" abierta.
    menu.open();
    { KeyEvent d; d.key = Key::Right; menu.onKey(d); menu.onKey(d); menu.onKey(d);
      KeyEvent r; r.key = Key::Enter; menu.onKey(r); }
    ui::drawWallpaper(c, theme::SCREEN_W, theme::DESKTOP_H);
    tb.draw(c, true, nullptr, 0);
    menu.draw(c);
    save(c, out + "/start_folder.ppm");

    // Acordeón con fuelle abierto, dos botones y un bajo.
    wm::open(*apps::find("accordion"));
    App* acc = wm::focusedApp();
    auto press = [&](char ch) { KeyEvent k; k.key = Key::Char; k.ch = ch; acc->onKey(k); };
    press(' '); press('e'); press('g'); press('2');
    for (int i = 0; i < 20; ++i) acc->onTick(1000 + i * 50);
    c.fillScreen(theme::BLACK);
    wm::draw(c);
    tb.draw(c, false, nullptr, 0);
    save(c, out + "/accordion.ppm");

    // Calculadora con historial.
    wm::open(*apps::find("calc"));
    App* calc = wm::focusedApp();
    auto type = [&](const char* s) { for (; *s; ++s) { KeyEvent k; k.key = Key::Char; k.ch = *s; calc->onKey(k); }
                                     KeyEvent en; en.key = Key::Enter; calc->onKey(en); };
    type("2+3*4"); type("(1+2)^2"); type("raiz(2)"); type("sen(30)"); type("15%*200"); type("1/0");
    { const char* s = "ans*2+pi"; for (; *s; ++s) { KeyEvent k; k.key = Key::Char; k.ch = *s; calc->onKey(k); } }
    c.fillScreen(theme::BLACK);
    wm::draw(c);
    { TaskbarItem it[2] = {{"Acordeón", false, ui::Icon::Accordion}, {"Calcular", true, ui::Icon::Calculator}};
      tb.draw(c, false, it, 2); }
    save(c, out + "/calculator.ppm");

    // Configuración
    wm::open(*apps::find("settings"));
    c.fillScreen(theme::BLACK);
    wm::draw(c);
    { TaskbarItem it[3] = {{"Acordeón", false, ui::Icon::Accordion}, {"Calcular", false, ui::Icon::Calculator},
                           {"Config.", true, ui::Icon::Settings}};
      tb.draw(c, false, it, 3); }
    save(c, out + "/settings.ppm");

    // Menú Inicio: carpeta "Mis apps" y búsqueda
    menu.open();
    { KeyEvent d; d.key = Key::Down; menu.onKey(d); KeyEvent r; r.key = Key::Right; menu.onKey(r); menu.onKey(r);
      KeyEvent en; en.key = Key::Enter; menu.onKey(en); }
    ui::drawWallpaper(c, theme::SCREEN_W, theme::DESKTOP_H);
    tb.draw(c, true, nullptr, 0);
    menu.draw(c);
    save(c, out + "/start_misapps.ppm");
    menu.open();
    { KeyEvent k; k.key = Key::Char; k.ch = 'c'; menu.onKey(k); k.ch = 'a'; menu.onKey(k); }
    ui::drawWallpaper(c, theme::SCREEN_W, theme::DESKTOP_H);
    tb.draw(c, true, nullptr, 0);
    menu.draw(c);
    save(c, out + "/start_search.ppm");
    menu.close();

    // Monitor de red: una captura por pestaña.
    wm::open(*apps::find("netmon"));
    App* nm = wm::focusedApp();
    for (int k = 0; k < 8; ++k) nm->onTick(1000 + k * 600);
    const char* names[] = {"net_redes", "net_canal", "net_senal", "net_ping", "net_equipos", "net_vel", "net_audit"};
    KeyEvent tab; tab.key = Key::Tab;
    for (int t = 0; t < 7; ++t) {
        c.fillScreen(theme::BLACK); wm::draw(c); tb.draw(c, false, nullptr, 0);
        save(c, out + "/" + names[t] + ".ppm");
        if (t == 4) {  // Equipos: abrir la vista de puertos y guardarla aparte
            KeyEvent p; p.key = Key::Char; p.ch = 'p'; nm->onKey(p);
            c.fillScreen(theme::BLACK); wm::draw(c); tb.draw(c, false, nullptr, 0);
            save(c, out + "/net_puertos.ppm");
            KeyEvent esc; esc.key = Key::Esc; nm->onKey(esc);
        }
        nm->onKey(tab);
    }

    c.fillScreen(theme::CHARCOAL);
    ui::drawLogo(c, 60, 67, 100);
    ui::drawLogo(c, 180, 67, 100, 1, 1, ui::LogoStyle::Tile);
    save(c, out + "/logo_styles.ppm");
    return 0;
}
