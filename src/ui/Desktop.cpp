/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/Desktop.cpp
 *
 * Cuadrícula de 4x2 celdas de 60x58 px sobre un degradado carbón.
 * Navegación: flechas (Fn + ; . , /) o ; . , / directas. Enter abre.
 */
#include "Desktop.h"
#include "Icons.h"
#include "Logo.h"
#include "Text.h"
#include "apps/AppRegistry.h"
#include "core/Theme.h"
#include <M5GFX.h>


static constexpr int CELL_W = theme::SCREEN_W / 4;    // 60
static constexpr int CELL_H = 58;
static constexpr int GRID_Y = 2;

void Desktop::begin() {
    _count = 0;
    for (int i = 0; i < apps::count() && _count < MAX_ICONS; ++i) {
        if (apps::at(i).onDesktop) _items[_count++] = i;
    }
    _sel = 0;
    _page = 0;
}

const AppInfo* Desktop::selected() const {
    if (_count == 0) return nullptr;
    return &apps::at(_items[_sel]);
}

void Desktop::drawWallpaper(LovyanGFX& g) {
    for (int y = 0; y < theme::DESKTOP_H; ++y) {
        g.drawFastHLine(0, y, theme::SCREEN_W, theme::mix(theme::DESKTOP_TOP, theme::DESKTOP_BOTTOM, (uint8_t)(y * 255 / theme::DESKTOP_H)));
    }
    // Marca de agua discreta en la esquina inferior derecha.
    g.setTextDatum(lgfx::textdatum_t::bottom_right);
    g.setTextColor(theme::rgb(0x4A, 0x4A, 0x4A));
    ui::drawText(g, "CardSisOs", theme::SCREEN_W - 3, theme::DESKTOP_H - 2);
}

void Desktop::draw(LovyanGFX& g) {
    drawWallpaper(g);

    const int perPage = COLS * ROWS;
    const int first = _page * perPage;
    for (int k = 0; k < perPage && first + k < _count; ++k) {
        const AppInfo& app = apps::at(_items[first + k]);
        int cx = (k % COLS) * CELL_W;
        int cy = GRID_Y + (k / COLS) * CELL_H;
        bool sel = (first + k) == _sel;

        if (sel) {
            g.fillRoundRect(cx + 3, cy + 1, CELL_W - 6, CELL_H - 4, 4, theme::mix(theme::CHARCOAL, theme::ORANGE, 70));
            g.drawRoundRect(cx + 3, cy + 1, CELL_W - 6, CELL_H - 4, 4, theme::ORANGE);
        }

        ui::drawIcon(g, app.icon, cx + (CELL_W - theme::ICON_SIZE) / 2, cy + 6);

        g.setTextDatum(lgfx::textdatum_t::top_center);
        // sombra para legibilidad sobre el degradado
        g.setTextColor(theme::BLACK);
        ui::drawTextFit(g, app.label, cx + CELL_W / 2 + 1, cy + 36, CELL_W - 4);
        g.setTextColor(sel ? theme::WHITE : theme::GRAY_LIGHT);
        ui::drawTextFit(g, app.label, cx + CELL_W / 2, cy + 35, CELL_W - 4);
    }

    // Indicador de página si hay más de 8 íconos.
    int pages = (_count + perPage - 1) / perPage;
    if (pages > 1) {
        for (int p = 0; p < pages; ++p) {
            g.fillCircle(theme::SCREEN_W / 2 - (pages - 1) * 4 + p * 8, theme::DESKTOP_H - 4, 2,
                         p == _page ? theme::ORANGE : theme::GRAY_DARK);
        }
    }
}

const AppInfo* Desktop::onKey(const KeyEvent& e, bool& handled) {
    handled = true;
    if (_count == 0) { handled = false; return nullptr; }
    const int perPage = COLS * ROWS;
    int s = _sel;

    if (e.navRight())      s = (s + 1) % _count;
    else if (e.navLeft())  s = (s - 1 + _count) % _count;
    else if (e.navDown())  { if (s + COLS < _count) s += COLS; }
    else if (e.navUp())    { if (s - COLS >= 0) s -= COLS; }
    else if (e.key == Key::Enter) return &apps::at(_items[_sel]);
    else { handled = false; return nullptr; }

    _sel  = s;
    _page = _sel / perPage;
    return nullptr;
}
