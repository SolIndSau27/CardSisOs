/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Notepad/NotepadApp.h — Editor de texto que guarda en la microSD.
 */
#pragma once
#include "apps/App.h"
#include "ui/LineEdit.h"

class NotepadApp : public App {
public:
    bool hasUnsavedWork() const override { return _modified; }
    static App* create() { return new NotepadApp(); }
    // Archivo a abrir (lo usa el Explorador antes de abrir o enfocar el Bloc).
    static void openFile(const char* path);

    void onOpen() override;
    void onClose() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;

    static constexpr size_t CAP = 16 * 1024;

private:
    enum class Mode : uint8_t { Edit, SaveAs, AskSave };

    bool   load(const char* path);
    bool   save(const char* path);
    void   newDoc();
    void   insert(char c);
    void   erase(size_t at);
    size_t lineStart(size_t pos) const;
    size_t lineEnd(size_t pos) const;
    int    lineOf(size_t pos) const;
    void   moveVert(int dir);
    void   ensureVisible();
    void   setStatus(const char* s);

    char*    _buf = nullptr;
    size_t   _len = 0, _cur = 0;
    int      _wantCol = -1;
    int      _top = 0;               // primera línea visible
    int      _hscroll = 0;           // primera columna visible
    bool     _modified = false;
    bool     _closeAfterSave = false;
    char     _path[96] = "";
    Mode     _mode = Mode::Edit;
    LineEdit _name;
    char     _status[48] = "";
    uint32_t _statusUntil = 0;
    uint32_t _blink = 0;
    bool     _cursorOn = true;
};
