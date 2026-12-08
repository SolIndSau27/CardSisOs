/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/WindowManager.cpp
 *
 *  ┌──────────────────────────────────────────┐
 *  │ [ic] Título de la app           ─   ✕    │  13 px (barra de título)
 *  ├──────────────────────────────────────────┤
 *  │                                          │
 *  │            área cliente 240x107          │
 *  │                                          │
 *  └──────────────────────────────────────────┘
 *  [ Inicio ][ App 1 ][ App 2 ]        87% 14:05   15 px (barra de tareas)
 */
#include "WindowManager.h"
#include "Theme.h"
#include "apps/AppRegistry.h"
#include "core/hal/Hal.h"
#include "ui/Anim.h"
#include "ui/Icons.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <string.h>

namespace wm {

static Window   s_win[MAX_WINDOWS];
static int      s_count = 0;
static uint32_t s_seq   = 0;
static bool     s_dirty = false;

// Alt + Tab: índices de ventana en orden MRU y selección actual.
static bool s_switching = false;
static int  s_swList[MAX_WINDOWS];
static int  s_swCount = 0;
static int  s_swSel   = 0;

// Animaciones: la ventana enfocada entra deslizándose; al cerrar o
// minimizar, un "cascarón" de la ventana se encoge hacia su destino.
enum class Fx : uint8_t { None, Open, Close, Minimize };
static Fx       s_fx = Fx::None;
static uint32_t s_fxStart = 0;
static App*     s_fxApp = nullptr;            // ventana que entra (Open)
static int      s_fxSlot = 0;                 // posición en la barra (Minimize)
static constexpr uint32_t FX_OPEN_MS = 210, FX_CLOSE_MS = 170;

static void startFx(Fx fx, App* app, int slot = 0) {
    if (!anim::enabled()) { s_fx = Fx::None; return; }
    s_fx = fx; s_fxStart = millis(); s_fxApp = app; s_fxSlot = slot;
    anim::keepAlive(s_fxStart + (fx == Fx::Open ? FX_OPEN_MS : FX_CLOSE_MS) + 30);
}

static float fxProgress(uint32_t now) {
    if (s_fx == Fx::None) return 1.f;
    float t = anim::progress(s_fxStart, s_fx == Fx::Open ? FX_OPEN_MS : FX_CLOSE_MS, now);
    if (t >= 1.f) s_fx = Fx::None;
    return t;
}

int           count()        { return s_count; }
const Window& at(int i)      { return s_win[i]; }
bool          switching()    { return s_switching; }

Rect clientArea() {
    Rect r;
    r.x = 0;
    r.y = TITLE_H;
    r.w = theme::SCREEN_W;
    r.h = theme::DESKTOP_H - TITLE_H;
    return r;
}

int focused() {
    int best = -1;
    for (int i = 0; i < s_count; ++i) {
        if (s_win[i].minimized) continue;
        if (best < 0 || s_win[i].focusSeq > s_win[best].focusSeq) best = i;
    }
    return best;
}

void focus(int i) {
    if (i < 0 || i >= s_count) return;
    if (s_win[i].minimized || focused() != i) startFx(Fx::Open, s_win[i].app);
    s_win[i].minimized = false;
    s_win[i].focusSeq  = ++s_seq;
    s_win[i].app->requestRedraw();
    s_dirty = true;
}

OpenResult open(const AppInfo& info) {
    if (!info.create) return OpenResult::NotAvailable;

    // Una instancia por app: si ya está abierta, sólo se enfoca.
    for (int i = 0; i < s_count; ++i) {
        if (s_win[i].info == &info) { focus(i); return OpenResult::Focused; }
    }
    if (s_count >= MAX_WINDOWS) return OpenResult::TooMany;
    if (hal::freeHeap() < MIN_FREE_HEAP) return OpenResult::NoMemory;

    App* app = info.create();
    if (!app) return OpenResult::NoMemory;

    Window& w = s_win[s_count++];
    w.info = &info;
    w.app = app;
    w.minimized = false;
    w.focusSeq = ++s_seq;
    app->onOpen();
    startFx(Fx::Open, app);
    s_dirty = true;
    return OpenResult::Opened;
}

void close(int i) {
    if (i < 0 || i >= s_count) return;
    if (s_switching) switchCancel();
    if (i == focused()) startFx(Fx::Close, nullptr);
    App* app = s_win[i].app;
    if (s_fxApp == app) s_fxApp = nullptr;
    app->onClose();
    delete app;
    for (int k = i; k < s_count - 1; ++k) s_win[k] = s_win[k + 1];
    s_win[--s_count] = Window();
    s_dirty = true;
}

void closeFocused()    { close(focused()); }

int freeMemory(const App* keep) {
    int n = 0;
    for (int i = s_count - 1; i >= 0; --i) {
        App* a = s_win[i].app;
        if (a == keep || a->hasUnsavedWork()) continue;
        a->onClose();
        delete a;
        for (int k = i; k < s_count - 1; ++k) s_win[k] = s_win[k + 1];
        s_win[--s_count] = Window();
        ++n;
    }
    if (n) s_dirty = true;
    return n;
}

void minimizeFocused() {
    int f = focused();
    if (f < 0) return;
    startFx(Fx::Minimize, nullptr, f);
    s_win[f].minimized = true;
    s_dirty = true;
}

void showDesktop() {
    if (focused() >= 0) startFx(Fx::Minimize, nullptr, focused());
    for (int i = 0; i < s_count; ++i) s_win[i].minimized = true;
    s_dirty = true;
}

bool onKey(const KeyEvent& e) {
    int f = focused();
    if (f < 0) return false;
    s_win[f].app->onKey(e);
    return true;
}

void onKeyUp(const KeyEvent& e) {
    // A todas (no sólo la enfocada): si el usuario cambió de ventana con una
    // nota sostenida, la app igual se entera de que se soltó.
    for (int i = 0; i < s_count; ++i)
        if (s_win[i].app->wantsKeyUp()) s_win[i].app->onKey(e);
}

App* focusedApp() {
    int f = focused();
    return f < 0 ? nullptr : s_win[f].app;
}

bool tick(uint32_t now) {
    bool redraw = s_dirty;
    s_dirty = false;
    int f = focused();
    // Todas las apps reciben onTick (pueden seguir trabajando minimizadas),
    // pero sólo la ventana visible provoca redibujado.
    for (int i = 0; i < s_count; ++i) {
        s_win[i].app->onTick(now);
        bool d = s_win[i].app->consumeDirty();
        if (i == f && d) redraw = true;
    }
    // Cierres pedidos por las propias apps (p. ej. "Salir" en un menú).
    for (int i = s_count - 1; i >= 0; --i) {
        if (s_win[i].app->closeRequested()) { close(i); redraw = true; }
    }
    return redraw;
}

// Botón de la barra de título. kind: 0 = minimizar, 1 = cerrar.
static void drawTitleButton(LovyanGFX& g, int x, int y, int s, int kind) {
    switch (theme::style()) {
    case theme::Style::Clasico:        // botón con bisel
        g.fillRect(x, y, s, s, theme::rgb(0xD4, 0xD0, 0xC8));
        g.drawFastHLine(x, y, s, theme::WHITE);          g.drawFastVLine(x, y, s, theme::WHITE);
        g.drawFastHLine(x, y + s - 1, s, theme::BLACK);  g.drawFastVLine(x + s - 1, y, s, theme::BLACK);
        break;
    case theme::Style::Naranja:
        g.fillRoundRect(x, y, s, s, 2, kind ? theme::rgb(0xD8, 0x33, 0x2C) : theme::ORANGE_LIGHT);
        break;
    default:
        if (kind) g.fillRect(x, y, s, s, theme::ORANGE_DARK);
        else      g.drawRect(x, y, s, s, theme::GRAY_DARK);
        break;
    }
    uint16_t ink = theme::style() == theme::Style::Clasico ? theme::BLACK : theme::WHITE;
    if (kind) {
        g.drawLine(x + 2, y + 2, x + s - 3, y + s - 3, ink);
        g.drawLine(x + s - 3, y + 2, x + 2, y + s - 3, ink);
    } else {
        g.drawFastHLine(x + 2, y + s - 3, s - 4, ink);
    }
}

static void drawTitleBar(LovyanGFX& g, const Window& w, int oy = 0) {
    const int W = theme::SCREEN_W;
    if (theme::modern()) {
        // Plano, del mismo color que la ventana, con una línea fina abajo.
        g.fillRect(0, oy, W, TITLE_H, theme::MD_BASE);
        g.drawFastHLine(0, oy + TITLE_H - 1, W, theme::MD_LAYER);
        ui::drawIcon(g, w.info->icon, 3, oy, 12);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(theme::GRAY_LIGHT);
        ui::drawTextFit(g, w.info->title, 19, oy + TITLE_H / 2, W - 19 - 34);
        const uint16_t ink = theme::MD_TEXT_DIM;
        int my = oy + TITLE_H / 2;
        g.drawFastHLine(W - 30, my, 7, ink);                               // minimizar
        g.drawLine(W - 12, my - 3, W - 7, my + 2, ink);                    // cerrar
        g.drawLine(W - 7, my - 3, W - 12, my + 2, ink);
        return;
    }
    switch (theme::style()) {
    case theme::Style::Naranja:
        for (int y = 0; y < TITLE_H; ++y)
            g.drawFastHLine(0, y, W, theme::mix(theme::ORANGE, theme::ORANGE_DARK, (uint8_t)(y * 255 / TITLE_H)));
        break;
    case theme::Style::Clasico:        // degradado horizontal, como Windows 98
        for (int x = 0; x < W; ++x)
            g.drawFastVLine(x, 0, TITLE_H, theme::mix(theme::ORANGE_DARK, theme::ORANGE_LIGHT, (uint8_t)(x * 255 / W)));
        break;
    default:
        for (int y = 0; y < TITLE_H - 1; ++y)
            g.drawFastHLine(0, y, W, theme::mix(theme::CHARCOAL_LIGHT, theme::CHARCOAL_DARK, (uint8_t)(y * 255 / TITLE_H)));
        g.drawFastHLine(0, TITLE_H - 1, W, theme::ORANGE);
        break;
    }

    ui::drawIcon(g, w.info->icon, 1, 0, 12);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::WHITE);
    ui::drawTextFit(g, w.info->title, 16, TITLE_H / 2, W - 16 - 30);

    // Minimizar (Ctrl+M) y cerrar (Ctrl+W): indicadores visuales.
    const int bs = 9, by = (TITLE_H - bs) / 2;
    drawTitleButton(g, W - 2 * (bs + 3) - 1, by, bs, 0);
    drawTitleButton(g, W - (bs + 3) - 1, by, bs, 1);
}

bool needsBackdrop() { fxProgress(millis()); return s_fx == Fx::Open || s_fx == Fx::Close || s_fx == Fx::Minimize; }

bool draw(LovyanGFX& g) {
    int f = focused();
    if (f < 0) return false;
    Window& w = s_win[f];

    // Entrada: la ventana sube desde abajo con desaceleración.
    int oy = 0;
    if (s_fx == Fx::Open && s_fxApp == w.app && theme::modern()) {
        float t = fxProgress(millis());
        oy = anim::lerp(28, 0, anim::easeOut(t));
        if (oy) w.app->requestRedraw();
    }

    drawTitleBar(g, w, oy);

    Rect a = clientArea();
    a.y += oy;
    int visH = theme::DESKTOP_H - a.y;
    if (visH > a.h) visH = a.h;
    g.fillRect(a.x, a.y, a.w, visH, theme::windowBg());
    g.setClipRect(a.x, a.y, a.w, visH);
    g.setTextDatum(lgfx::textdatum_t::top_left);
    g.setTextColor(theme::windowFg());
    g.setTextSize(1);
    w.app->onDraw(g, a);
    g.clearClipRect();
    g.setTextSize(1);
    if (oy && theme::modern()) {                 // esquinas redondeadas mientras se mueve
        g.drawRoundRect(0, oy, theme::SCREEN_W, theme::DESKTOP_H - oy + 8, 7, theme::MD_STROKE);
    }
    return true;
}

// Cascarón de la ventana que se cierra (se encoge al centro) o se minimiza
// (se encoge hacia la barra de tareas).
void drawEffects(LovyanGFX& g) {
    if (s_fx != Fx::Close && s_fx != Fx::Minimize) return;
    float t = fxProgress(millis());
    if (s_fx == Fx::None) return;
    float e = anim::easeIn(t);
    const int W = theme::SCREEN_W, H = theme::DESKTOP_H;
    int tx, ty, tw, th;
    if (s_fx == Fx::Close) { tw = W * 3 / 5; th = H * 3 / 5; tx = (W - tw) / 2; ty = (H - th) / 2 + 10; }
    else { tw = 14; th = 6; tx = W / 2 - 7 + (s_fxSlot - 1) * 8; ty = H - 4; }
    int x = anim::lerp(0, tx, e), y = anim::lerp(0, ty, e);
    int w = anim::lerp(W, tw, e), h = anim::lerp(H, th, e);
    // Se desvanece hacia el fondo conforme avanza.
    uint16_t body = theme::mix(theme::windowBg(), theme::CHARCOAL_DARK, (uint8_t)(t * 200));
    uint16_t bar  = theme::modern() ? theme::mix(theme::MD_BASE, theme::CHARCOAL_DARK, (uint8_t)(t * 200))
                                    : theme::mix(theme::CHARCOAL_LIGHT, theme::CHARCOAL_DARK, (uint8_t)(t * 200));
    int r = w > 20 && h > 20 ? 6 : 2;
    g.fillRoundRect(x, y, w, h, r, body);
    int bh = h * TITLE_H / H; if (bh < 1) bh = 1;
    g.fillRoundRect(x, y, w, bh + r, r, bar);
    g.fillRect(x, y + bh, w, r, body);
    g.drawRoundRect(x, y, w, h, r, theme::mix(theme::ORANGE, theme::CHARCOAL_DARK, (uint8_t)(t * 255)));
}

// --- Alt + Tab -------------------------------------------------------------------

void switchNext() {
    if (!s_switching) {
        if (s_count == 0) return;
        // Lista MRU: la ventana actual primero, luego las demás por uso.
        s_swCount = 0;
        for (int i = 0; i < s_count; ++i) s_swList[s_swCount++] = i;
        for (int a = 1; a < s_swCount; ++a) {
            int v = s_swList[a], b = a - 1;
            while (b >= 0 && s_win[s_swList[b]].focusSeq < s_win[v].focusSeq) {
                s_swList[b + 1] = s_swList[b];
                --b;
            }
            s_swList[b + 1] = v;
        }
        // Si la más reciente está minimizada (estamos en el escritorio),
        // Alt + Tab la trae de vuelta; si no, salta a la siguiente.
        bool onDesktop = focused() < 0;
        s_swSel = (s_swCount > 1 && !onDesktop) ? 1 : 0;
        s_switching = true;
    } else {
        s_swSel = (s_swSel + 1) % s_swCount;
    }
    s_dirty = true;
}

void switchCommit() {
    if (!s_switching) return;
    s_switching = false;
    focus(s_swList[s_swSel]);
}

void switchCancel() {
    s_switching = false;
    s_dirty = true;
}

void drawSwitcher(LovyanGFX& g) {
    if (!s_switching || s_swCount == 0) return;
    const int cell = 34;
    int w = s_swCount * cell + 12;
    int h = 56;
    int x = (theme::SCREEN_W - w) / 2;
    int y = (theme::DESKTOP_H - h) / 2;

    g.fillRoundRect(x + 2, y + 2, w, h, 5, theme::BLACK);
    g.fillRoundRect(x, y, w, h, 5, theme::CHARCOAL_DARK);
    g.drawRoundRect(x, y, w, h, 5, theme::GRAY_DARK);

    for (int k = 0; k < s_swCount; ++k) {
        const Window& win = s_win[s_swList[k]];
        int cx = x + 6 + k * cell;
        if (k == s_swSel) {
            g.fillRoundRect(cx, y + 5, cell - 2, cell - 2, 3, theme::mix(theme::CHARCOAL_DARK, theme::ORANGE, 80));
            g.drawRoundRect(cx, y + 5, cell - 2, cell - 2, 3, theme::ORANGE);
        }
        ui::drawIcon(g, win.info->icon, cx + (cell - 2 - 24) / 2, y + 5 + (cell - 2 - 24) / 2);
        if (win.minimized) g.drawFastHLine(cx + 10, y + cell, cell - 22, theme::GRAY);
    }

    g.setTextDatum(lgfx::textdatum_t::middle_center);
    g.setTextColor(theme::WHITE);
    ui::drawTextFit(g, s_win[s_swList[s_swSel]].info->title, x + w / 2, y + h - 10, w - 8);
}

}  // namespace wm
