/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Files/FilesApp.cpp
 *
 * Enter / Fn+→ abre · Backspace / Fn+← sube de carpeta · Fn+Backspace borra
 * Ctrl+N carpeta nueva · Ctrl+T archivo de texto nuevo · Ctrl+R renombrar
 * Ctrl+C copiar · Ctrl+V pegar · una letra salta a ese nombre. Los de texto se abren
 * en el Bloc de notas.
 */
#include "FilesApp.h"
#include "apps/AppRegistry.h"
#include "apps/Notepad/NotepadApp.h"
#include "core/Theme.h"
#include "core/WindowManager.h"
#include "core/hal/Hal.h"
#include "ui/Icons.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <SD.h>
#include <algorithm>
#include <ctype.h>
#include <stdio.h>

static constexpr int ROW_H = 12;
static constexpr int HEAD_H = 12;
static constexpr int FOOT_H = 10;

static bool isText(const String& n) {
    String l = n; l.toLowerCase();
    const char* ext[] = {".txt", ".md", ".csv", ".log", ".ini", ".json", ".cfg", ".lua", ".py", ".h", ".c", ".cpp", ".xml", ".html", ".conf", ".yaml", ".yml"};
    for (const char* e : ext) if (l.endsWith(e)) return true;
    return false;
}

static void formatSize(uint64_t b, char* out, size_t n) {
    if (b < 1024) snprintf(out, n, "%u B", (unsigned)b);
    else if (b < 1024 * 1024) snprintf(out, n, "%.1f KB", b / 1024.0);
    else if (b < 1024ULL * 1024 * 1024) snprintf(out, n, "%.1f MB", b / 1048576.0);
    else snprintf(out, n, "%.1f GB", b / 1073741824.0);
}

void FilesApp::onOpen() { refresh(); }

void FilesApp::setStatus(const char* s) {
    snprintf(_status, sizeof(_status), "%s", s);
    _statusUntil = millis() + 2500;
    requestRedraw();
}

String FilesApp::fullPath(const String& name) const {
    return _cwd == "/" ? "/" + name : _cwd + "/" + name;
}

void FilesApp::refresh() {
    _items.clear();
    _sdOk = hal::sdMount();
    if (!_sdOk) { requestRedraw(); return; }
    File d = SD.open(_cwd);
    if (!d || !d.isDirectory()) { _cwd = "/"; d = SD.open("/"); }
    while (true) {
        File f = d.openNextFile();
        if (!f) break;
        String n = f.name();
        int slash = n.lastIndexOf('/');
        if (slash >= 0) n = n.substring(slash + 1);
        if (!n.startsWith(".") && _items.size() < 256) _items.push_back(Entry{n, f.isDirectory(), (uint32_t)f.size()});
        f.close();
    }
    d.close();
    std::sort(_items.begin(), _items.end(), [](const Entry& a, const Entry& b) {
        if (a.dir != b.dir) return a.dir;
        return strcasecmp(a.name.c_str(), b.name.c_str()) < 0;
    });
    _total = SD.totalBytes();
    _used = SD.usedBytes();
    if (_sel >= (int)_items.size()) _sel = _items.empty() ? 0 : (int)_items.size() - 1;
    requestRedraw();
}

void FilesApp::goUp() {
    if (_cwd == "/") return;
    String prev = _cwd.substring(_cwd.lastIndexOf('/') + 1);
    int slash = _cwd.lastIndexOf('/');
    _cwd = slash <= 0 ? "/" : _cwd.substring(0, slash);
    _sel = 0; _scroll = 0;
    refresh();
    for (size_t i = 0; i < _items.size(); ++i) if (_items[i].name == prev) { _sel = (int)i; break; }
}

void FilesApp::enter() {
    if (_items.empty()) return;
    const Entry& en = _items[_sel];
    if (en.dir) {
        _cwd = fullPath(en.name);
        _sel = 0; _scroll = 0;
        refresh();
        return;
    }
    if (isText(en.name)) {
        NotepadApp::openFile(fullPath(en.name).c_str());
        if (const AppInfo* np = apps::find("notepad")) wm::open(*np);
        return;
    }
    String l = en.name; l.toLowerCase();
    if (l.endsWith(".bin")) setStatus("Instalar .bin llega en la Fase 4");
    else setStatus("No hay app para este tipo de archivo");
}

bool FilesApp::copyFile(const String& from, const String& to) {
    File in = SD.open(from, FILE_READ);
    if (!in) return false;
    File out = SD.open(to, FILE_WRITE);
    if (!out) { in.close(); return false; }
    uint8_t buf[512];
    bool ok = true;
    while (in.available()) {
        int n = in.read(buf, sizeof(buf));
        if (n <= 0 || out.write(buf, n) != (size_t)n) { ok = false; break; }
    }
    in.close(); out.close();
    return ok;
}

static void removeRecursive(const String& path) {
    File f = SD.open(path);
    if (!f) return;
    if (!f.isDirectory()) { f.close(); SD.remove(path); return; }
    while (true) {
        File c = f.openNextFile();
        if (!c) break;
        String n = c.name();
        int slash = n.lastIndexOf('/');
        if (slash >= 0) n = n.substring(slash + 1);
        c.close();
        removeRecursive(path + "/" + n);
    }
    f.close();
    SD.rmdir(path);
}

void FilesApp::onKey(const KeyEvent& e) {
    requestRedraw();
    if (!_sdOk) {
        if (e.key == Key::Enter || (e.key == Key::Char && tolower(e.ch) == 'r')) refresh();
        else if (e.navBack()) requestClose();
        return;
    }

    if (_mode == Mode::NewFolder || _mode == Mode::NewFile || _mode == Mode::Rename) {
        LineEdit::Result r = _edit.onKey(e);
        if (r == LineEdit::Result::Cancel) { _mode = Mode::Browse; return; }
        if (r != LineEdit::Result::Enter || !_edit.length()) return;
        String name = _edit.text();
        if (name.indexOf('/') >= 0) { setStatus("El nombre no puede llevar /"); return; }
        String path = fullPath(name);
        bool ok;
        if (_mode == Mode::NewFolder) ok = SD.mkdir(path);
        else if (_mode == Mode::NewFile) {
            if (name.indexOf('.') < 0) path += ".txt";
            File f = SD.open(path, FILE_WRITE); ok = (bool)f; if (f) f.close();
            if (ok) { NotepadApp::openFile(path.c_str()); if (const AppInfo* np = apps::find("notepad")) wm::open(*np); }
        } else ok = SD.rename(fullPath(_items[_sel].name), path);
        setStatus(ok ? "Listo" : "No se pudo");
        _mode = Mode::Browse;
        refresh();
        for (size_t i = 0; i < _items.size(); ++i) if (_items[i].name == name) { _sel = (int)i; break; }
        return;
    }
    if (_mode == Mode::ConfirmDelete) {
        if ((e.key == Key::Char && tolower(e.ch) == 's') || e.key == Key::Enter) {
            removeRecursive(fullPath(_items[_sel].name));
            setStatus("Eliminado");
            refresh();
        }
        _mode = Mode::Browse;
        return;
    }

    if (e.key == Key::Char && e.has(mods::Ctrl)) {
        switch (tolower((unsigned char)e.ch)) {
            case 'n': _mode = Mode::NewFolder; _edit.set("Carpeta nueva"); return;
            case 't': _mode = Mode::NewFile;   _edit.set("nota.txt"); return;
            case 'r': if (!_items.empty()) { _mode = Mode::Rename; _edit.set(_items[_sel].name.c_str()); } return;
            case 'c':
                if (!_items.empty() && !_items[_sel].dir) { _clip = fullPath(_items[_sel].name); setStatus("Copiado"); }
                else setStatus("Sólo se copian archivos");
                return;
            case 'v': {
                if (!_clip.length()) { setStatus("Nada que pegar"); return; }
                String name = _clip.substring(_clip.lastIndexOf('/') + 1);
                String dest = fullPath(name);
                if (SD.exists(dest)) {
                    int dot = name.lastIndexOf('.');
                    String base = dot > 0 ? name.substring(0, dot) : name, ext = dot > 0 ? name.substring(dot) : "";
                    for (int k = 2; SD.exists(dest) && k < 100; ++k) dest = fullPath(base + " (" + k + ")" + ext);
                }
                setStatus(copyFile(_clip, dest) ? "Pegado" : "No se pudo pegar");
                refresh();
                return;
            }
            default: return;
        }
    }

    const int visible = (107 - HEAD_H - FOOT_H) / ROW_H;
    const int n = (int)_items.size();
    if (e.navUp() && n)        _sel = (_sel - 1 + n) % n;
    else if (e.navDown() && n) _sel = (_sel + 1) % n;
    else if (e.key == Key::Enter || e.navRight()) enter();
    else if (e.key == Key::Backspace || e.navLeft()) goUp();
    else if (e.key == Key::Delete && n) _mode = Mode::ConfirmDelete;
    else if (e.key == Key::Esc) requestClose();
    else if (e.key == Key::Char && isalnum((unsigned char)e.ch)) {
        // Saltar al primer elemento que empieza con esa letra.
        for (int k = 1; k <= n; ++k) {
            int i = (_sel + k) % n;
            if (tolower((unsigned char)_items[i].name[0]) == tolower((unsigned char)e.ch)) { _sel = i; break; }
        }
    }
    if (_sel < _scroll) _scroll = _sel;
    if (_sel >= _scroll + visible) _scroll = _sel - visible + 1;
}

void FilesApp::onTick(uint32_t now) {
    if (_statusUntil && (int32_t)(now - _statusUntil) > 0) { _statusUntil = 0; requestRedraw(); }
}

void FilesApp::onDraw(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();

    if (!_sdOk) {
        ui::drawIcon(g, ui::Icon::Folder, a.x + a.w / 2 - 12, a.y + 20);
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(fg);
        ui::drawText(g, "No se encontró la microSD", a.x + a.w / 2, a.y + 58);
        g.setTextColor(dim);
        ui::drawText(g, "Insértala y presiona Enter", a.x + a.w / 2, a.y + 72);
        return;
    }

    // Encabezado: ruta y espacio libre.
    g.fillRect(a.x, a.y, a.w, HEAD_H, classic ? theme::WHITE : theme::CHARCOAL_DARK);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    g.setTextColor(theme::ORANGE);
    char freeS[16]; formatSize(_total - _used, freeS, sizeof(freeS));
    char head[24]; snprintf(head, sizeof(head), "%s libres", freeS);
    int hw = ui::textWidth(head);
    ui::drawTextFit(g, ("SD:" + _cwd).c_str(), a.x + 3, a.y + 6, a.w - hw - 10);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(dim);
    ui::drawText(g, head, a.x + a.w - 3, a.y + 6);

    const int listY = a.y + HEAD_H + 1;
    const int visible = (a.h - HEAD_H - FOOT_H) / ROW_H;
    if (_items.empty()) {
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(dim);
        ui::drawText(g, "Carpeta vacía", a.x + 8, listY + 10);
    }
    for (int r = 0; r < visible && _scroll + r < (int)_items.size(); ++r) {
        int i = _scroll + r;
        const Entry& en = _items[i];
        int y = listY + r * ROW_H;
        bool sel = i == _sel;
        if (sel) g.fillRect(a.x, y, a.w - 3, ROW_H, classic ? theme::ORANGE_DARK : theme::mix(theme::CHARCOAL, theme::ORANGE, 90));
        ui::drawIcon(g, en.dir ? ui::Icon::Folder : ui::Icon::File, a.x + 3, y, 12);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(sel ? theme::WHITE : fg);
        ui::drawTextFit(g, en.name.c_str(), a.x + 18, y + ROW_H / 2 + 1, a.w - 18 - 58);
        if (!en.dir) {
            char s[16]; formatSize(en.size, s, sizeof(s));
            g.setTextDatum(lgfx::textdatum_t::middle_right);
            g.setTextColor(sel ? theme::WHITE : dim);
            ui::drawText(g, s, a.x + a.w - 6, y + ROW_H / 2 + 1);
        }
    }
    if ((int)_items.size() > visible) {
        int trackH = visible * ROW_H;
        int th = trackH * visible / (int)_items.size(); if (th < 6) th = 6;
        int ty = listY + (trackH - th) * _scroll / ((int)_items.size() - visible);
        g.fillRect(a.x + a.w - 2, ty, 2, th, theme::ORANGE);
    }

    // Pie
    int fy = a.y + a.h - FOOT_H;
    g.drawFastHLine(a.x, fy, a.w, classic ? theme::GRAY : theme::GRAY_DARK);
    g.setTextDatum(lgfx::textdatum_t::middle_left);
    if (_statusUntil) { g.setTextColor(theme::ORANGE); ui::drawText(g, _status, a.x + 3, fy + 5); }
    else {
        g.setTextColor(dim);
        ui::drawTextFit(g, "Ctrl+N carpeta  Ctrl+T texto  Ctrl+R nombre  Fn+Bksp borrar", a.x + 3, fy + 5, a.w - 6);
    }

    // Diálogos
    if (_mode != Mode::Browse) {
        int dw = 210, dh = 40, dx = a.x + (a.w - dw) / 2, dy = a.y + 30;
        g.fillRoundRect(dx + 2, dy + 2, dw, dh, 4, theme::BLACK);
        g.fillRoundRect(dx, dy, dw, dh, 4, theme::CHARCOAL);
        g.drawRoundRect(dx, dy, dw, dh, 4, theme::ORANGE);
        g.setTextDatum(lgfx::textdatum_t::middle_left);
        g.setTextColor(theme::WHITE);
        if (_mode == Mode::ConfirmDelete) {
            char q[64];
            snprintf(q, sizeof(q), "¿Eliminar %s?", _items[_sel].name.c_str());
            ui::drawTextFit(g, q, dx + 6, dy + 11, dw - 12);
            g.setTextColor(theme::ORANGE);
            ui::drawText(g, _items[_sel].dir ? "Con todo su contenido. S / Esc" : "S: sí   Esc: no", dx + 6, dy + 27);
        } else {
            ui::drawText(g, _mode == Mode::NewFolder ? "Nombre de la carpeta:" : _mode == Mode::NewFile ? "Nombre del archivo:" : "Nuevo nombre:", dx + 6, dy + 9);
            g.fillRect(dx + 5, dy + 18, dw - 10, 14, theme::CHARCOAL_DARK);
            _edit.draw(g, dx + 8, dy + 25, dw - 16, theme::WHITE, theme::ORANGE);
        }
    }
}

App* createFilesApp() { return new FilesApp(); }
