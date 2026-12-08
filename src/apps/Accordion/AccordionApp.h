/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Accordion/AccordionApp.h — Acordeón diatónico de botones (3 hileras,
 * 12 bajos) en los 12 tonos, con sonidos sintetizados.
 */
#pragma once
#include "apps/App.h"
#include "audio/Synth.h"

class AccordionApp : public App {
public:
    static App* create() { return new AccordionApp(); }

    void onOpen() override;
    void onKey(const KeyEvent& e) override;
    void onDraw(LovyanGFX& g, const Rect& area) override;
    void onTick(uint32_t nowMs) override;
    void onClose() override;

    bool wantsKeyUp() const override    { return true; }
    bool wantsKeyClick() const override { return false; }

private:
    static constexpr int ROWS = 3;
    static constexpr int MAX_BTN = 11;
    static constexpr int BASS_BTN = 12;

    int  melodyNote(int row, int btn, bool open) const;   // MIDI
    void bassNotes(int btn, int* out, int& n) const;       // MIDI de un botón de bajo
    void pressMelody(int row, int btn);
    void pressBass(int btn);
    void setBellows(bool open);
    void changeSound(int delta);
    void stopAll();

    synth::Voices _voices;
    uint8_t  _mel[synth::MEL_LEN];
    uint8_t  _bass[synth::BASS_LEN];
    bool     _held[ROWS][MAX_BTN] = {};
    bool     _bassHeld[BASS_BTN] = {};
    bool     _open = false;            // fuelle abriendo (Espacio sostenido)
    float    _bellows = 0.f;           // 0 = cerrado, 1 = abierto (animación)
    uint32_t _lastTick = 0;
};
