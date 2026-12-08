/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Files/FilesApp.h — Explorador de archivos de la microSD.
 */
#pragma once
#include "apps/App.h"
#include "ui/LineEdit.h"
#include <WString.h>
#include <vector>

class FilesApp : public App {
public:
    static App* create() { return new FilesApp(); }
    void onOpen() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

private:
    enum class Mode : uint8_t { Browse, NewFolder, NewFile, Rename, ConfirmDelete };
    struct Entry { String name; bool dir; uint32_t size; };

    void   refresh();
    void   enter();
    void   goUp();
    String fullPath(const String& name) const;
    void   setStatus(const char* s);
    bool   copyFile(const String& from, const String& to);

    std::vector<Entry> _items;
    String   _cwd = "/";
    String   _clip;                  // archivo copiado (Ctrl+C)
    int      _sel = 0, _scroll = 0;
    bool     _sdOk = false;
    Mode     _mode = Mode::Browse;
    LineEdit _edit;
    char     _status[48] = "";
    uint32_t _statusUntil = 0;
    uint64_t _total = 0, _used = 0;
};
