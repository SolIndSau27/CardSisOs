/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Terminal/TerminalApp.cpp
 *
 * Escribe "ayuda" para ver los comandos. Fn+; / Fn+. recorren comandos
 * anteriores; Ctrl+; / Ctrl+. desplazan la pantalla; Tab completa nombres.
 */
#include "TerminalApp.h"
#include "apps/AppRegistry.h"
#include "apps/Notepad/NotepadApp.h"
#include "core/Clock.h"
#include "core/Theme.h"
#include "core/Version.h"
#include "core/WindowManager.h"
#include "core/hal/Hal.h"
#include "core/net/Net.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <SD.h>
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static constexpr uint16_t C_TEXT = theme::rgb(0xD8, 0xD8, 0xD8);
static constexpr uint16_t C_OK   = theme::rgb(0x5A, 0xE0, 0x6A);
static constexpr uint16_t C_ERR  = theme::rgb(0xF0, 0x5A, 0x50);
static constexpr uint16_t C_DIR  = theme::rgb(0x6A, 0xB0, 0xF0);
static constexpr int LINE_H = 9;

void TerminalApp::onOpen() {
    printf_(theme::ORANGE, "%s %s", CARDSISOS_NAME, CARDSISOS_VERSION);
    print("Escribe 'ayuda' para ver los comandos.", theme::GRAY);
}

void TerminalApp::print(const char* s, uint16_t color) {
    if (!color) color = C_TEXT;
    // Partir en líneas de COLS caracteres (y en cada \n).
    const char* p = s;
    do {
        int n = 0;
        char* dst = _lines[_head];
        while (*p && *p != '\n' && n < COLS) dst[n++] = *p++;
        dst[n] = 0;
        _color[_head] = color;
        _head = (_head + 1) % LINES;
        if (_count < LINES) ++_count;
        if (*p == '\n') ++p;
    } while (*p);
    _back = 0;
    requestRedraw();
}

void TerminalApp::printf_(uint16_t color, const char* fmt, ...) {
    char buf[160];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof(buf), fmt, ap);
    va_end(ap);
    print(buf, color);
}

String TerminalApp::resolve(const String& p) const {
    String in = p.startsWith("/") ? p : (_cwd == "/" ? "/" + p : _cwd + "/" + p);
    // Normalizar . y ..
    String out = "";
    int i = 0;
    while (i < (int)in.length()) {
        int j = in.indexOf('/', i);
        if (j < 0) j = in.length();
        String part = in.substring(i, j);
        if (part == "..") { int s = out.lastIndexOf('/'); out = s <= 0 ? "" : out.substring(0, s); }
        else if (part.length() && part != ".") out += "/" + part;
        i = j + 1;
    }
    return out.length() ? out : "/";
}

void TerminalApp::run(const char* line) {
    printf_(theme::ORANGE, "%s> %s", _cwd.c_str(), line);
    // Separar comando y argumentos (respeta comillas).
    char buf[LineEdit::CAP];
    strncpy(buf, line, sizeof(buf) - 1); buf[sizeof(buf) - 1] = 0;
    char* argv[8]; int argc = 0;
    char* p = buf;
    while (*p && argc < 8) {
        while (*p == ' ') ++p;
        if (!*p) break;
        if (*p == '"') { argv[argc++] = ++p; while (*p && *p != '"') ++p; }
        else { argv[argc++] = p; while (*p && *p != ' ') ++p; }
        if (*p) *p++ = 0;
    }
    if (!argc) return;
    String cmd = argv[0]; cmd.toLowerCase();
    auto sd = [&]() { if (hal::sdMount()) return true; print("No hay microSD", C_ERR); return false; };

    if (cmd == "ayuda" || cmd == "help" || cmd == "?") {
        print("Archivos: ls cd pwd cat mkdir rm mv cp", C_OK);
        print("          touch  echo txt > arch  edit  df");
        print("Sistema:  mem bat uptime ver fecha");
        print("          apps abrir <app> reiniciar");
        print("Red:      wifi ip redes");
        print("Pantalla: cls  brillo <0-255>  vol <0-255>");
    } else if (cmd == "cls" || cmd == "clear") {
        _count = 0; _head = 0;
    } else if (cmd == "ver" || cmd == "version") {
        printf_(0, "%s %s (%s)", CARDSISOS_NAME, CARDSISOS_VERSION, CARDSISOS_PHASE);
        printf_(0, "%s - %s", BRAND_COMPANY, hal::board().name);
    } else if (cmd == "mem" || cmd == "free") {
        printf_(0, "Libre:  %u KB de %u KB", (unsigned)(hal::freeHeap() / 1024), (unsigned)(hal::totalHeap() / 1024));
        printf_(0, "Mínimo: %u KB", (unsigned)(hal::minFreeHeap() / 1024));
    } else if (cmd == "bat") {
        int l = hal::batteryLevel();
        if (l < 0) print("Batería no disponible", C_ERR);
        else printf_(0, "Batería %d%%  %.2f V%s", l, hal::batteryVoltage(), hal::isCharging() ? "  cargando" : "");
    } else if (cmd == "uptime") {
        uint32_t s = millis() / 1000;
        printf_(0, "Encendido: %uh %02um %02us", (unsigned)(s / 3600), (unsigned)(s / 60 % 60), (unsigned)(s % 60));
    } else if (cmd == "fecha" || cmd == "date") {
        char d[16], h[8]; sysclock::formatDate(d, sizeof(d)); sysclock::formatHHMM(h, sizeof(h));
        printf_(0, "%s %s", d, h);
    } else if (cmd == "pwd") {
        print(_cwd.c_str());
    } else if (cmd == "ls" || cmd == "dir") {
        if (!sd()) return;
        String path = argc > 1 ? resolve(argv[1]) : _cwd;
        File d = SD.open(path);
        if (!d || !d.isDirectory()) { print("No existe esa carpeta", C_ERR); return; }
        int n = 0;
        while (File f = d.openNextFile()) {
            String nm = f.name(); int s = nm.lastIndexOf('/'); if (s >= 0) nm = nm.substring(s + 1);
            if (f.isDirectory()) printf_(C_DIR, "%s/", nm.c_str());
            else printf_(0, "%-28s %8u", nm.c_str(), (unsigned)f.size());
            f.close(); ++n;
        }
        d.close();
        if (!n) print("(vacía)", theme::GRAY);
    } else if (cmd == "cd") {
        if (!sd()) return;
        String path = argc > 1 ? resolve(argv[1]) : "/";
        File d = SD.open(path);
        if (d && d.isDirectory()) _cwd = path; else print("No existe esa carpeta", C_ERR);
        if (d) d.close();
    } else if (cmd == "cat" || cmd == "type") {
        if (!sd()) return;
        if (argc < 2) { print("Uso: cat <archivo>", C_ERR); return; }
        File f = SD.open(resolve(argv[1]), FILE_READ);
        if (!f || f.isDirectory()) { print("No se pudo abrir", C_ERR); return; }
        char lb[COLS * 4 + 1]; int n = 0, lines = 0;
        while (f.available() && lines < 200) {
            char c = f.read();
            if (c == '\r') continue;
            if (c == '\n' || n == (int)sizeof(lb) - 1) { lb[n] = 0; print(lb); n = 0; ++lines; if (c == '\n') continue; }
            lb[n++] = c;
        }
        if (n) { lb[n] = 0; print(lb); }
        if (f.available()) print("... (recortado)", theme::GRAY);
        f.close();
    } else if (cmd == "mkdir" || cmd == "md") {
        if (!sd()) return;
        if (argc < 2) { print("Uso: mkdir <carpeta>", C_ERR); return; }
        print(SD.mkdir(resolve(argv[1])) ? "Listo" : "No se pudo", SD.exists(resolve(argv[1])) ? C_OK : C_ERR);
    } else if (cmd == "rm" || cmd == "del") {
        if (!sd()) return;
        if (argc < 2) { print("Uso: rm <archivo|carpeta vacía>", C_ERR); return; }
        String pth = resolve(argv[1]);
        File f = SD.open(pth); bool dir = f && f.isDirectory(); if (f) f.close();
        bool ok = dir ? SD.rmdir(pth) : SD.remove(pth);
        print(ok ? "Eliminado" : (dir ? "No se pudo (¿no está vacía?)" : "No se pudo"), ok ? C_OK : C_ERR);
    } else if (cmd == "mv" || cmd == "ren") {
        if (!sd()) return;
        if (argc < 3) { print("Uso: mv <origen> <destino>", C_ERR); return; }
        print(SD.rename(resolve(argv[1]), resolve(argv[2])) ? "Listo" : "No se pudo", 0);
    } else if (cmd == "cp" || cmd == "copy") {
        if (!sd()) return;
        if (argc < 3) { print("Uso: cp <origen> <destino>", C_ERR); return; }
        File in = SD.open(resolve(argv[1]), FILE_READ);
        File out = in ? SD.open(resolve(argv[2]), FILE_WRITE) : File();
        if (!in || !out) { print("No se pudo", C_ERR); return; }
        uint8_t b[512]; size_t tot = 0; int n;
        while ((n = in.read(b, sizeof(b))) > 0) tot += out.write(b, n);
        in.close(); out.close();
        printf_(C_OK, "Copiados %u bytes", (unsigned)tot);
    } else if (cmd == "touch") {
        if (!sd()) return;
        if (argc < 2) { print("Uso: touch <archivo>", C_ERR); return; }
        File f = SD.open(resolve(argv[1]), FILE_APPEND); print(f ? "Listo" : "No se pudo", f ? C_OK : C_ERR); if (f) f.close();
    } else if (cmd == "echo") {
        // echo texto > archivo   /   echo texto >> archivo
        String txt; int i = 1; const char* redir = nullptr; bool append = false;
        for (; i < argc; ++i) {
            if (!strcmp(argv[i], ">") || !strcmp(argv[i], ">>")) { append = argv[i][1] == '>'; redir = i + 1 < argc ? argv[i + 1] : nullptr; break; }
            if (txt.length()) txt += " ";
            txt += argv[i];
        }
        if (!redir) { print(txt.c_str()); return; }
        if (!sd()) return;
        File f = SD.open(resolve(redir), append ? FILE_APPEND : FILE_WRITE);
        if (!f) { print("No se pudo escribir", C_ERR); return; }
        f.print(txt); f.print("\n"); f.close();
    } else if (cmd == "df") {
        if (!sd()) return;
        printf_(0, "microSD: %.1f MB usados de %.1f MB", SD.usedBytes() / 1048576.0, SD.totalBytes() / 1048576.0);
    } else if (cmd == "edit" || cmd == "notas") {
        if (argc > 1) {
            NotepadApp::openFile(resolve(argv[1]).c_str());
        }
        if (const AppInfo* a = apps::find("notepad")) wm::open(*a);
    } else if (cmd == "apps") {
        for (int i = 0; i < apps::count(); ++i)
            printf_(apps::at(i).create ? 0 : theme::GRAY, "%-10s %s", apps::at(i).id, apps::at(i).title);
    } else if (cmd == "abrir" || cmd == "open") {
        const AppInfo* a = argc > 1 ? apps::find(argv[1]) : nullptr;
        if (!a) { print("App desconocida (ver 'apps')", C_ERR); return; }
        if (!a->create) { print("Esa app todavía no está disponible", C_ERR); return; }
        wm::open(*a);
    } else if (cmd == "reiniciar" || cmd == "reboot") {
        print("Reiniciando...", theme::ORANGE);
        delay(300);
        hal::reboot();
    } else if (cmd == "wifi") {
        const char* st[] = {"apagado", "conectando", "conectado", "falló"};
        printf_(0, "WiFi %s  red: %s", st[(int)net::state()], net::ssid());
        if (net::connected()) { char ip[20]; net::ipString(ip, sizeof(ip)); printf_(0, "IP %s  señal %d dBm", ip, net::rssi()); }
        else if (net::state() == net::State::Failed) print(net::failReason(), C_ERR);
    } else if (cmd == "ip") {
        if (!net::connected()) { print("Sin conexión", C_ERR); return; }
        char ip[20]; net::ipString(ip, sizeof(ip)); print(ip);
    } else if (cmd == "redes" || cmd == "scan") {
        net::startScan();
        _scanWait = true;
        print("Buscando redes...", theme::GRAY);
    } else if (cmd == "brillo") {
        if (argc < 2) { printf_(0, "Brillo: %u", hal::brightness()); return; }
        hal::setBrightness((uint8_t)constrain(atoi(argv[1]), 5, 255));
    } else if (cmd == "vol") {
        if (argc < 2) { printf_(0, "Volumen: %u", hal::volume()); return; }
        hal::setVolume((uint8_t)constrain(atoi(argv[1]), 0, 255));
        hal::beep(1500, 60);
    } else {
        printf_(C_ERR, "'%s' no existe. Escribe 'ayuda'.", argv[0]);
    }
}

void TerminalApp::onKey(const KeyEvent& e) {
    _cursorOn = true; _blink = millis();
    requestRedraw();
    if (e.key == Key::Char && e.has(mods::Ctrl)) {
        if (e.ch == ';') { int vis = 10; if (_back + vis < _count) ++_back; }
        else if (e.ch == '.') { if (_back) --_back; }
        else if (tolower((unsigned char)e.ch) == 'l') { _count = 0; _head = 0; }
        return;
    }
    if (e.key == Key::Up || e.key == Key::Down) {
        if (!_histN) return;
        if (e.key == Key::Up) _histPos = _histPos < 0 ? _histN - 1 : (_histPos ? _histPos - 1 : 0);
        else _histPos = _histPos < 0 ? -1 : (_histPos + 1 < _histN ? _histPos + 1 : -1);
        _edit.set(_histPos >= 0 ? _hist[_histPos] : "");
        return;
    }
    if (e.key == Key::Tab) {
        // Completar el último argumento con un nombre de la carpeta actual.
        if (!hal::sdMount()) return;
        String t = _edit.text();
        int sp = t.lastIndexOf(' ');
        String pre = t.substring(sp + 1);
        String dirPart = pre.lastIndexOf('/') >= 0 ? pre.substring(0, pre.lastIndexOf('/') + 1) : "";
        String stem = pre.substring(dirPart.length());
        File d = SD.open(resolve(dirPart.length() ? dirPart : "."));
        String match; int count = 0;
        while (d && d.isDirectory()) {
            File f = d.openNextFile(); if (!f) break;
            String nm = f.name(); int s = nm.lastIndexOf('/'); if (s >= 0) nm = nm.substring(s + 1);
            if (nm.startsWith(stem)) { match = nm + (f.isDirectory() ? "/" : ""); ++count; }
            f.close();
        }
        if (d) d.close();
        if (count == 1) _edit.set((t.substring(0, sp + 1) + dirPart + match).c_str());
        return;
    }
    if (e.key == Key::Esc && !_edit.length()) { requestClose(); return; }
    LineEdit::Result r = _edit.onKey(e);
    if (r == LineEdit::Result::Cancel) { _edit.clear(); return; }
    if (r != LineEdit::Result::Enter) return;
    if (_edit.length()) {
        if (_histN == HISTORY) { memmove(_hist, _hist + 1, sizeof(_hist[0]) * (HISTORY - 1)); --_histN; }
        strncpy(_hist[_histN++], _edit.text(), LineEdit::CAP - 1);
    }
    _histPos = -1;
    char cmd[LineEdit::CAP];
    strncpy(cmd, _edit.text(), sizeof(cmd)); cmd[sizeof(cmd) - 1] = 0;
    _edit.clear();
    run(cmd);
}

void TerminalApp::onTick(uint32_t now) {
    if (now - _blink > 500) { _blink = now; _cursorOn = !_cursorOn; requestRedraw(); }
    if (_scanWait && !net::scanning()) {
        _scanWait = false;
        int n = net::scanCount();
        if (n < 0 || net::scanError()) { print("Error al buscar redes", C_ERR); return; }
        if (n == 0) print("No se encontraron redes", theme::GRAY);
        for (int i = 0; i < n && i < 20; ++i)
            printf_(0, "%4d %s %s", net::scanRssi(i), net::scanOpen(i) ? " " : "*", net::scanSsid(i));
    }
}

void TerminalApp::onDraw(LovyanGFX& g, const Rect& a) {
    g.fillRect(a.x, a.y, a.w, a.h, theme::BLACK);
    const int rows = (a.h - 2) / LINE_H - 1;            // la última fila es la entrada
    g.setTextDatum(lgfx::textdatum_t::top_left);
    int shown = _count < rows ? _count : rows;
    for (int r = 0; r < shown; ++r) {
        int idx = _count - _back - shown + r;
        if (idx < 0) continue;
        int li = (_head - _count + idx + LINES * 2) % LINES;
        g.setTextColor(_color[li]);
        ui::drawText(g, _lines[li], a.x + 2, a.y + 1 + r * LINE_H);
    }
    // Línea de entrada
    int y = a.y + 1 + rows * LINE_H;
    if (_back) {
        g.setTextColor(theme::GRAY);
        ui::drawText(g, "-- desplazado: Ctrl+. para bajar --", a.x + 2, y);
        return;
    }
    char prompt[24];
    String c = _cwd.length() > 12 ? ".." + _cwd.substring(_cwd.length() - 10) : _cwd;
    snprintf(prompt, sizeof(prompt), "%s>", c.c_str());
    g.setTextColor(theme::ORANGE);
    ui::drawText(g, prompt, a.x + 2, y);
    int px = a.x + 2 + ui::textWidth(prompt) + 3;
    _edit.draw(g, px, y + 4, a.x + a.w - px - 2, C_OK, C_OK, _cursorOn);
}

App* createTerminalApp() { return new TerminalApp(); }
