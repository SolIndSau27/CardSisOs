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
#include "ui/Desktop.h"
#include "ui/Logo.h"
#include "ui/Splash.h"
#include "ui/Taskbar.h"
#include "ui/Text.h"
#include "ui/Toast.h"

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

    const uint32_t ts[] = {200, 500, 900, 1300, 1600};
    for (uint32_t t : ts) {
        splash::drawFrame(c, t);
        save(c, out + "/splash_" + std::to_string(t) + ".ppm");
    }

    Desktop d; d.begin();
    Taskbar tb;
    d.draw(c);
    tb.draw(c, false, nullptr, 0);
    save(c, out + "/desktop.ppm");

    KeyEvent e; e.key = Key::Right; bool h;
    for (int i = 0; i < 5; ++i) d.onKey(e, h);
    preview_setTime(1000);
    Toast toast; toast.show("Menú Inicio: llega en la Fase 2");
    TaskbarItem items[] = {{"Bloc de notas", true}, {"Terminal", false}};
    d.draw(c);
    tb.draw(c, true, items, 2);
    toast.draw(c, 1100);
    save(c, out + "/desktop_toast.ppm");

    c.fillScreen(theme::CHARCOAL);
    ui::drawLogo(c, 60, 67, 100);
    ui::drawLogo(c, 180, 67, 100, 1, 1, ui::LogoStyle::Tile);
    save(c, out + "/logo_styles.ppm");
    return 0;
}
