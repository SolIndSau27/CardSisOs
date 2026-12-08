/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * ui/StartMenu.cpp
 *
 * Navegación: ↑ ↓ (o ; .), Enter o → abre, ← / Esc regresa, Inicio cierra.
 * Letras y números filtran; Backspace borra el filtro.
 */
#include "StartMenu.h"
#include "Icons.h"
#include "Logo.h"
#include "Text.h"
#include "apps/AppRegistry.h"
#include "core/Theme.h"
#include <Arduino.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>


static constexpr int ROW_H   = 13;
static constexpr int MENU_Y  = 2;
static constexpr int MENU_H  = theme::DESKTOP_H - MENU_Y;
static constexpr int HEAD_H  = 18;           // estilos Carbón / Naranja
static constexpr int BANNER_W = 14;          // estilo Clásico (franja vertical)

static const char* actionLabel(StartMenu::Action a) {
    switch (a) {
        case StartMenu::Action::ShowDesktop: return "Mostrar escritorio";
        case StartMenu::Action::Reboot:      return "Reiniciar";
        default:                             return "";
    }
}

// Búsqueda sin distinguir mayúsculas (ASCII; los acentos se comparan tal cual).
static bool matches(const char* text, const char* filter) {
    if (!filter[0]) return true;
    size_t n = strlen(filter);
    for (const char* p = text; *p; ++p) {
        size_t k = 0;
        while (k < n && p[k] && tolower((unsigned char)p[k]) == tolower((unsigned char)filter[k])) ++k;
        if (k == n) return true;
    }
    return false;
}

void StartMenu::open() {
    _open = true;
    _closing = false;
    _filter[0] = 0;
    _launch = nullptr;
    _folder = -1;
    _sel = 0;
    _rowScroll = 0;
    _openStart = millis();
    _navDir = 0;
    _hlX.init = _hlY.init = false;
    anim::keepAlive(_openStart + 220);
    rebuild();
}

void StartMenu::close() {
    if (!_open) return;
    _open = false;
    if (theme::modern() && anim::enabled()) {
        _closing = true;
        _closeStart = millis();
        anim::keepAlive(_closeStart + 160);
    }
}

void StartMenu::navTo(int dir) {
    _navDir = (int8_t)dir;
    _navStart = millis();
    _rowScroll = 0;
    _hlX.init = _hlY.init = false;
    anim::keepAlive(_navStart + 180);
}

void StartMenu::rebuild() {
    if (theme::modern()) { rebuildModern(); return; }
    _n = 0;
    if (_filter[0]) {
        // Búsqueda: todas las apps que coinciden, sin carpetas.
        for (int i = 0; i < apps::count() && _n < MAX_ENTRIES; ++i)
            if (matches(apps::at(i).title, _filter)) _e[_n++] = Entry{Kind::App, (int8_t)i, Action::None, false};
    } else if (_folder >= 0) {
        _e[_n++] = Entry{Kind::Back, _folder, Action::None, false};
        bool sep = true;
        for (int i = 0; i < apps::count() && _n < MAX_ENTRIES; ++i) {
            if ((int)apps::at(i).category != _folder) continue;
            _e[_n++] = Entry{Kind::App, (int8_t)i, Action::None, sep};
            sep = false;
        }
        if (_sel >= _n) _sel = _n - 1;
        _scroll = 0;
        return;
    } else {
        for (int c = 0; c < APP_CATEGORIES && _n < MAX_ENTRIES; ++c)
            _e[_n++] = Entry{Kind::Folder, (int8_t)c, Action::None, false};
    }
    const Action acts[] = {Action::ShowDesktop, Action::Reboot};
    bool sep = true;
    for (Action a : acts) {
        if (!matches(actionLabel(a), _filter) || _n >= MAX_ENTRIES) continue;
        _e[_n++] = Entry{Kind::Action, -1, a, sep && _n > 0};
        sep = false;
    }
    if (_filter[0]) _sel = 0;
    if (_sel >= _n) _sel = _n ? _n - 1 : 0;
    _scroll = 0;
}

StartMenu::Action StartMenu::onKey(const KeyEvent& e) {
    if (!_open) return Action::None;
    if (theme::modern()) return onKeyModern(e);
    const int visible = (MENU_H - (theme::style() == theme::Style::Clasico ? 4 : HEAD_H + 2)) / ROW_H;

    if (e.key == Key::Start) { close(); return Action::Close; }

    // Regresar de una carpeta (o borrar la búsqueda).
    const bool back = e.key == Key::Esc || e.key == Key::Backspace || e.navLeft();
    if (back) {
        size_t l = strlen(_filter);
        if (l > 0) {
            if (e.key == Key::Esc) _filter[0] = 0; else if (e.key == Key::Backspace) _filter[l - 1] = 0; else return Action::None;
            rebuild();
            return Action::None;
        }
        if (_folder >= 0) {
            int was = _folder;
            _folder = -1;
            rebuild();
            _sel = was;                          // la carpeta de la que venimos
        } else if (e.key == Key::Esc || e.key == Key::Backspace) {
            close();
            return Action::Close;
        }
        if (_sel < _scroll) _scroll = _sel;
        return Action::None;
    }

    if (e.key == Key::Enter || e.navRight()) {
        if (_n == 0) return Action::None;
        const Entry& en = _e[_sel];
        switch (en.kind) {
            case Kind::Folder:
                _folder = en.index; _sel = 1; rebuild();
                return Action::None;
            case Kind::Back: {
                int was = _folder;
                _folder = -1; rebuild(); _sel = was;
                return Action::None;
            }
            case Kind::App:
                if (e.key != Key::Enter) return Action::None;
                close();
                _launch = &apps::at(en.index);
                return Action::Launch;
            case Kind::Action:
                if (e.key != Key::Enter) return Action::None;
                close();
                return en.action;
        }
    }
    if (e.navUp() && _n)   { _sel = (_sel - 1 + _n) % _n; }
    else if (e.navDown() && _n) { _sel = (_sel + 1) % _n; }
    else if (e.key == Key::Char && (isalnum((unsigned char)e.ch) || e.ch == ' ')) {
        size_t l = strlen(_filter);
        if (l + 1 < sizeof(_filter)) { _filter[l] = e.ch; _filter[l + 1] = 0; rebuild(); }
        return Action::None;
    } else {
        return Action::None;
    }
    if (_sel < _scroll) _scroll = _sel;
    if (_sel >= _scroll + visible) _scroll = _sel - visible + 1;
    return Action::None;
}

// Ícono pequeño para las acciones del sistema.
static void drawActionGlyph(LovyanGFX& g, StartMenu::Action a, int x, int y, uint16_t ink) {
    if (a == StartMenu::Action::Reboot) {        // símbolo de encendido
        g.drawCircle(x + 6, y + 6, 4, ink);
        g.fillRect(x + 5, y, 3, 5, theme::style() == theme::Style::Clasico ? theme::rgb(0xD4, 0xD0, 0xC8) : theme::CHARCOAL_DARK);
        g.drawFastVLine(x + 6, y + 1, 5, ink);
    } else {                                     // monitor = escritorio
        g.drawRect(x + 1, y + 2, 11, 8, ink);
        g.fillRect(x + 2, y + 3, 9, 6, theme::ORANGE_DARK);
        g.drawFastHLine(x + 4, y + 11, 5, ink);
    }
}

void StartMenu::draw(LovyanGFX& g) {
    if (theme::modern()) { drawModern(g); return; }
    if (!_open) return;
    const bool classic = theme::style() == theme::Style::Clasico;
    const bool orange  = theme::style() == theme::Style::Naranja;
    const int x = 0, y = MENU_Y;
    const uint16_t bg   = classic ? theme::rgb(0xD4, 0xD0, 0xC8) : theme::CHARCOAL_DARK;
    const uint16_t ink  = classic ? theme::BLACK : theme::WHITE;
    const uint16_t dim  = classic ? theme::GRAY_DARK : theme::GRAY;

    // Panel y sombra
    g.fillRect(x + W, y + 3, 3, MENU_H - 3, theme::BLACK);
    if (classic) {
        g.fillRect(x, y, W, MENU_H, bg);
        g.drawFastHLine(x, y, W, theme::WHITE);           g.drawFastVLine(x, y, MENU_H, theme::WHITE);
        g.drawFastVLine(x + W - 1, y, MENU_H, theme::GRAY_DARK);
    } else {
        // Esquinas redondeadas sólo arriba: el panel se recorta en la barra de tareas.
        g.setClipRect(0, 0, theme::SCREEN_W, theme::DESKTOP_H);
        g.fillRoundRect(x, y, W, MENU_H + 6, orange ? 6 : 3, bg);
        g.drawRoundRect(x, y, W, MENU_H + 6, orange ? 6 : 3, orange ? theme::ORANGE : theme::GRAY_DARK);
        g.clearClipRect();
    }

    int listX, listY, listW;
    if (classic) {
        // Franja vertical con la marca, de abajo hacia arriba (Windows 95/98).
        for (int yy = 0; yy < MENU_H; ++yy)
            g.drawFastHLine(x + 2, y + 2 + yy, BANNER_W, theme::mix(theme::ORANGE_DARK, theme::ORANGE, (uint8_t)(yy * 255 / MENU_H)));
        const char* brand = "CardSisOs";
        g.setTextDatum(lgfx::textdatum_t::top_left);
        g.setTextColor(theme::WHITE);
        int n = (int)strlen(brand);
        for (int i = 0; i < n; ++i) {
            char c[2] = {brand[n - 1 - i], 0};
            ui::drawText(g, c, x + 6, y + MENU_H - 12 - i * 9);
        }
        listX = x + BANNER_W + 4; listY = y + 3; listW = W - BANNER_W - 7;
        if (_filter[0]) {
            g.fillRect(listX, listY, listW, ROW_H, theme::WHITE);
            g.drawRect(listX, listY, listW, ROW_H, theme::GRAY_DARK);
            g.setTextDatum(lgfx::textdatum_t::middle_left);
            g.setTextColor(theme::BLACK);
            char buf[24]; snprintf(buf, sizeof(buf), "%s_", _filter);
            ui::drawTextFit(g, buf, listX + 3, listY + ROW_H / 2 + 1, listW - 6);
            listY += ROW_H + 2;
        }
    } else {
        // Encabezado con logo o campo de búsqueda
        if (orange) g.fillRoundRect(x + 1, y + 1, W - 2, HEAD_H, 5, theme::ORANGE);
        ui::drawLogoMini(g, x + 5, y + 4);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        if (_filter[0]) {
            g.fillRoundRect(x + 20, y + 3, W - 25, HEAD_H - 5, 3, orange ? theme::ORANGE_DARK : theme::CHARCOAL_LIGHT);
            g.setTextColor(theme::WHITE);
            char buf[24]; snprintf(buf, sizeof(buf), "%s_", _filter);
            ui::drawTextFit(g, buf, x + 24, y + HEAD_H / 2 + 1, W - 32);
        } else {
            g.setTextColor(theme::WHITE);
            ui::drawText(g, "CardSisOs", x + 20, y + HEAD_H / 2 + 1);
            g.setTextColor(orange ? theme::CHARCOAL_DARK : dim);
            ui::drawText(g, "escribe…", x + 82, y + HEAD_H / 2 + 1);
        }
        if (!orange) g.drawFastHLine(x + 4, y + HEAD_H, W - 8, theme::ORANGE);
        listX = x + 3; listY = y + HEAD_H + 2; listW = W - 6;
    }

    const int visible = (y + MENU_H - listY) / ROW_H;
    if (_n == 0) {
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(dim);
        ui::drawText(g, "Sin resultados", listX + 4, listY + ROW_H / 2 + 1);
        return;
    }
    for (int r = 0; r < visible && _scroll + r < _n; ++r) {
        int i = _scroll + r;
        const Entry& en = _e[i];
        int ry = listY + r * ROW_H;
        if (en.sepBefore && r > 0) g.drawFastHLine(listX + 2, ry - 1, listW - 4, classic ? theme::GRAY : theme::GRAY_DARK);
        bool sel = i == _sel;
        if (sel) {
            if (classic)      g.fillRect(listX, ry, listW, ROW_H - 1, theme::ORANGE_DARK);
            else if (orange)  g.fillRoundRect(listX, ry, listW, ROW_H - 1, 4, theme::ORANGE);
            else { g.fillRect(listX, ry, listW, ROW_H - 1, theme::mix(theme::CHARCOAL_DARK, theme::ORANGE, 70)); g.fillRect(listX, ry, 2, ROW_H - 1, theme::ORANGE); }
        }
        uint16_t c = sel ? theme::WHITE : ink;
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(c);
        const int ty = ry + ROW_H / 2;
        switch (en.kind) {
            case Kind::App: {
                const AppInfo& a = apps::at(en.index);
                ui::drawIcon(g, a.icon, listX + 3, ry, 12);
                ui::drawTextFit(g, a.title, listX + 19, ty, listW - 22);
                break;
            }
            case Kind::Folder:
                ui::drawIcon(g, ui::Icon::Folder, listX + 3, ry, 12);
                ui::drawTextFit(g, categoryName((AppCategory)en.index), listX + 19, ty, listW - 30);
                g.setTextColor(sel ? theme::WHITE : dim);
                ui::drawText(g, "\xC2\xBB", listX + listW - 9, ty);     // »
                break;
            case Kind::Back:
                g.setTextColor(sel ? theme::WHITE : theme::ORANGE);
                ui::drawText(g, "\xC2\xAB", listX + 5, ty);              // «
                g.setTextColor(c);
                ui::drawTextFit(g, categoryName((AppCategory)en.index), listX + 19, ty, listW - 22);
                break;
            case Kind::Action:
                drawActionGlyph(g, en.action, listX + 3, ry, c);
                ui::drawTextFit(g, actionLabel(en.action), listX + 19, ty, listW - 22);
                break;
        }
    }
    // Barra de desplazamiento
    if (_n > visible) {
        int trackY = listY, trackH = visible * ROW_H;
        int th = trackH * visible / _n; if (th < 6) th = 6;
        int ty = trackY + (trackH - th) * _scroll / (_n - visible);
        g.fillRect(x + W - 3, ty, 2, th, classic ? theme::GRAY_DARK : theme::ORANGE);
    }
}

// =============================================================================
// Estilo Moderno (tipo Windows 11): panel flotante con buscador, cuadrícula de
// carpetas/apps de 4 columnas y pie con "Mostrar escritorio" y "Reiniciar".
// =============================================================================

static constexpr int MW = 228, MH = 116;
static constexpr int MX = (theme::SCREEN_W - MW) / 2, MY = theme::DESKTOP_H - MH - 2;
static constexpr int COLS = 4, GRID_ROWS = 2;
static constexpr int CELL_W = (MW - 12) / COLS, CELL_H = 32;
static constexpr int GRID_X = MX + 6, GRID_Y = MY + 36;
static constexpr int FOOT_Y = MY + MH - 15;

void StartMenu::rebuildModern() {
    _n = 0;
    if (_filter[0]) {
        for (int i = 0; i < apps::count() && _n < MAX_ENTRIES; ++i)
            if (matches(apps::at(i).title, _filter) || matches(apps::at(i).label, _filter))
                _e[_n++] = Entry{Kind::App, (int8_t)i, Action::None, false};
    } else if (_folder >= 0) {
        for (int i = 0; i < apps::count() && _n < MAX_ENTRIES; ++i)
            if ((int)apps::at(i).category == _folder) _e[_n++] = Entry{Kind::App, (int8_t)i, Action::None, false};
    } else {
        for (int c = 0; c < APP_CATEGORIES && _n < MAX_ENTRIES; ++c)
            _e[_n++] = Entry{Kind::Folder, (int8_t)c, Action::None, false};
    }
    if (_sel > _n + 1) _sel = 0;
}

StartMenu::Action StartMenu::onKeyModern(const KeyEvent& e) {
    if (e.key == Key::Start) { close(); return Action::Close; }
    const int total = _n + 2;                         // + pie: escritorio, reiniciar
    const bool inFoot = _sel >= _n;

    if (e.key == Key::Esc || e.key == Key::Backspace) {
        size_t l = strlen(_filter);
        if (l) {
            if (e.key == Key::Esc) _filter[0] = 0; else _filter[l - 1] = 0;
            _sel = 0; rebuild(); _rowScroll = 0;
            return Action::None;
        }
        if (_folder >= 0) {
            int was = _folder;
            _folder = -1; rebuild(); _sel = was; navTo(-1);
            return Action::None;
        }
        close();
        return Action::Close;
    }

    if (e.key == Key::Enter) {
        if (_sel == _n)     { close(); return Action::ShowDesktop; }
        if (_sel == _n + 1) { close(); return Action::Reboot; }
        if (_n == 0) return Action::None;
        const Entry& en = _e[_sel];
        if (en.kind == Kind::Folder) { _folder = en.index; _sel = 0; rebuild(); navTo(1); return Action::None; }
        close();
        _launch = &apps::at(en.index);
        return Action::Launch;
    }

    if (e.navRight()) {
        if (inFoot) _sel = _sel == _n ? _n + 1 : _n;
        else if (_sel + 1 < _n) ++_sel;
    } else if (e.navLeft()) {
        if (inFoot) _sel = _sel == _n + 1 ? _n : _n + 1;
        else if (_sel > 0) --_sel;
        else if (_folder >= 0) { int was = _folder; _folder = -1; rebuild(); _sel = was; navTo(-1); return Action::None; }
    } else if (e.navDown()) {
        if (inFoot) return Action::None;
        if (_sel + COLS < _n) _sel += COLS;
        else if (_sel / COLS < (_n - 1) / COLS) _sel = _n - 1;       // fila incompleta
        else _sel = _n;                                              // al pie
    } else if (e.navUp()) {
        if (inFoot) _sel = _n ? _n - 1 : 0;
        else if (_sel >= COLS) _sel -= COLS;
    } else if (e.key == Key::Char && (isalnum((unsigned char)e.ch) || e.ch == ' ')) {
        size_t l = strlen(_filter);
        if (l + 1 < sizeof(_filter)) { _filter[l] = e.ch; _filter[l + 1] = 0; _sel = 0; rebuild(); _rowScroll = 0; }
        return Action::None;
    } else {
        return Action::None;
    }
    (void)total;
    if (_sel < _n) {
        int row = _sel / COLS;
        if (row < _rowScroll) _rowScroll = row;
        if (row >= _rowScroll + GRID_ROWS) _rowScroll = row - GRID_ROWS + 1;
    }
    return Action::None;
}

static void drawPowerGlyph(LovyanGFX& g, int cx, int cy, uint16_t ink, uint16_t bg) {
    g.drawCircle(cx, cy, 4, ink);
    g.fillRect(cx - 1, cy - 5, 3, 4, bg);
    g.drawFastVLine(cx, cy - 5, 5, ink);
}

static void drawDesktopGlyph(LovyanGFX& g, int cx, int cy, uint16_t ink) {
    g.drawRoundRect(cx - 5, cy - 4, 11, 8, 1, ink);
    g.drawFastHLine(cx - 2, cy + 5, 5, ink);
}

void StartMenu::drawModern(LovyanGFX& g) {
    const uint32_t now = millis();
    if (!_open && !_closing) return;

    // Desplazamiento vertical: entra subiendo, sale bajando.
    int dy = 0;
    if (_closing) {
        float t = anim::progress(_closeStart, 140, now);
        if (t >= 1.f) { _closing = false; return; }
        dy = anim::lerp(0, 30, anim::easeIn(t));
    } else {
        float t = anim::progress(_openStart, 200, now);
        dy = anim::lerp(22, 0, anim::easeOut(t));
    }
    // Desplazamiento horizontal del contenido al cambiar de carpeta.
    int dx = 0;
    if (_navDir) {
        float t = anim::progress(_navStart, 170, now);
        if (t >= 1.f) _navDir = 0;
        else dx = anim::lerp(_navDir * 24, 0, anim::easeOut(t));
    }

    const int x = MX, y = MY + dy;
    g.setClipRect(0, 0, theme::SCREEN_W, theme::DESKTOP_H);

    // Panel con sombra suave
    g.fillRoundRect(x + 1, y + 2, MW, MH, 8, theme::rgb(0x0C, 0x0C, 0x0C));
    g.fillRoundRect(x, y, MW, MH, 8, theme::MD_LAYER);
    g.drawRoundRect(x, y, MW, MH, 8, theme::MD_STROKE);

    // Buscador
    const int sx = x + 6, sy = y + 5, sw = MW - 12, sh = 14;
    g.fillRoundRect(sx, sy, sw, sh, 7, theme::MD_BASE);
    g.drawRoundRect(sx, sy, sw, sh, 7, _filter[0] ? theme::ORANGE : theme::MD_STROKE);
    g.drawCircle(sx + 9, sy + 6, 3, theme::MD_TEXT_DIM);
    g.drawLine(sx + 11, sy + 8, sx + 13, sy + 10, theme::MD_TEXT_DIM);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    if (_filter[0]) {
        char buf[24];
        snprintf(buf, sizeof(buf), "%s%s", _filter, (now / 450) % 2 ? "_" : "");
        g.setTextColor(theme::WHITE);
        ui::drawTextFit(g, buf, sx + 18, sy + sh / 2 + 1, sw - 24);
        anim::keepAlive(now + 60);
    } else {
        g.setTextColor(theme::MD_TEXT_DIM);
        ui::drawText(g, "Escribe para buscar", sx + 18, sy + sh / 2 + 1);
    }

    // Encabezado de sección
    const char* head = _filter[0] ? "Resultados" : _folder >= 0 ? categoryName((AppCategory)_folder) : "Carpetas";
    g.setTextColor(theme::WHITE);
    int hx = x + 9;
    if (_folder >= 0 && !_filter[0]) {
        g.setTextColor(theme::ORANGE);
        ui::drawText(g, "\xC2\xAB", hx, y + 27);
        hx += 9;
        g.setTextColor(theme::WHITE);
    }
    ui::drawTextFit(g, head, hx, y + 27, MW - 70);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::MD_TEXT_DIM);
    char cnt[16];
    if (_folder >= 0 || _filter[0]) { snprintf(cnt, sizeof(cnt), "%d apps", _n); ui::drawText(g, cnt, x + MW - 9, y + 27); }

    // Cuadrícula
    const int gy = GRID_Y + dy;
    if (_n == 0) {
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(theme::MD_TEXT_DIM);
        ui::drawText(g, _filter[0] ? "Sin resultados" : "Carpeta vacía", x + MW / 2, gy + CELL_H);
    } else {
        g.setClipRect(x + 2, gy - 1, MW - 4, GRID_ROWS * CELL_H + 1);
        // Resaltado deslizante
        if (_sel < _n) {
            int r = _sel / COLS - _rowScroll, c = _sel % COLS;
            int hx2 = _hlX.step(GRID_X + c * CELL_W, now);
            int hy2 = _hlY.step(GRID_Y + r * CELL_H, now);
            g.fillRoundRect(hx2 + dx, hy2 + dy, CELL_W - 1, CELL_H - 1, 5, theme::MD_LAYER_HI);
            g.fillRoundRect(hx2 + dx + CELL_W / 2 - 5, hy2 + dy + CELL_H - 3, 10, 2, 1, theme::ORANGE);
        }
        for (int k = 0; k < GRID_ROWS * COLS; ++k) {
            int i = _rowScroll * COLS + k;
            if (i >= _n) break;
            const Entry& en = _e[i];
            int cx = GRID_X + (k % COLS) * CELL_W + dx, cy = gy + (k / COLS) * CELL_H;
            const char* label;
            ui::Icon icon;
            static const char* kShort[] = {"Sistema", "Apps", "Redes", "Juegos", "Industria", "Mis apps"};
            static const ui::Icon kBadge[] = {ui::Icon::Settings, ui::Icon::Notepad, ui::Icon::Network,
                                              ui::Icon::Game, ui::Icon::Modbus, ui::Icon::Store};
            if (en.kind == Kind::Folder) { icon = ui::Icon::Folder; label = kShort[en.index % 6]; }
            else { icon = apps::at(en.index).icon; label = apps::at(en.index).label; }
            const int ix = cx + (CELL_W - 1 - 24) / 2;
            ui::drawIcon(g, icon, ix, cy + 1);
            if (en.kind == Kind::Folder) ui::drawIcon(g, kBadge[en.index % 6], ix + 13, cy + 12, 12);
            g.setTextDatum(lgfx::textdatum_t::middle_center);
            g.setTextColor(i == _sel ? theme::WHITE : theme::GRAY_LIGHT);
            ui::drawTextFit(g, label, cx + (CELL_W - 1) / 2, cy + 27, CELL_W);
        }
        g.setClipRect(0, 0, theme::SCREEN_W, theme::DESKTOP_H);
        // Indicador de páginas (filas)
        int rows = (_n + COLS - 1) / COLS;
        if (rows > GRID_ROWS) {
            int pages = rows - GRID_ROWS + 1;
            int px = x + MW - 4, py0 = gy + CELL_H - pages * 3;
            for (int p = 0; p < pages; ++p)
                g.fillCircle(px, py0 + p * 6, p == _rowScroll ? 2 : 1, p == _rowScroll ? theme::ORANGE : theme::GRAY_DARK);
        }
    }

    // Pie: marca a la izquierda, acciones a la derecha
    const int fy = FOOT_Y + dy;
    g.fillRoundRect(x + 1, fy, MW - 2, 14, 7, theme::MD_BASE);
    g.fillRect(x + 1, fy, MW - 2, 7, theme::MD_BASE);
    g.drawFastHLine(x + 1, fy, MW - 2, theme::MD_STROKE);
    ui::drawLogoMini(g, x + 6, fy + 1);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::GRAY_LIGHT);
    ui::drawText(g, "Soluciones Saucedo", x + 21, fy + 8);
    const int b1 = x + MW - 38, b2 = x + MW - 20;
    if (_sel == _n)     g.fillRoundRect(b1 - 1, fy + 1, 16, 12, 3, theme::MD_LAYER_HI);
    if (_sel == _n + 1) g.fillRoundRect(b2 - 1, fy + 1, 16, 12, 3, theme::MD_LAYER_HI);
    drawDesktopGlyph(g, b1 + 7, fy + 7, _sel == _n ? theme::ORANGE : theme::GRAY_LIGHT);
    drawPowerGlyph(g, b2 + 7, fy + 7, _sel == _n + 1 ? theme::ORANGE : theme::GRAY_LIGHT,
                   _sel == _n + 1 ? theme::MD_LAYER_HI : theme::MD_BASE);
    if (_sel >= _n) {           // descripción de la acción seleccionada
        g.fillRect(x + 20, fy + 2, MW - 62, 11, theme::MD_BASE);
        g.setTextColor(theme::WHITE);
        ui::drawText(g, _sel == _n ? "Mostrar escritorio" : "Reiniciar", x + 21, fy + 8);
    }
    g.clearClipRect();
}
