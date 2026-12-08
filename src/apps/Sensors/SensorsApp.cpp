/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/Sensors/SensorsApp.cpp
 *
 * Tab cambia de pestaña · R vuelve a buscar · Esc cierra.
 *  I2C:       busca dispositivos en el Grove y lee los conocidos:
 *             SHT3x/SHT4x (temp./humedad, ENV III/IV), BMP280/BME280
 *             (presión), BH1750 (luz).
 *  Analógico: voltaje en G1 y G2 (0 a 3.3 V) con gráfica.
 *  IMU:       acelerómetro y giroscopio (sólo Cardputer ADV).
 */
#include "SensorsApp.h"
#include "core/Theme.h"
#include "core/hal/Hal.h"
#include "ui/Text.h"
#include <Arduino.h>
#include <M5Unified.h>
#include <ctype.h>
#include <math.h>
#include <stdio.h>

App* createSensorsApp() { return new SensorsApp(); }

static constexpr uint32_t FREQ = 100000;
static constexpr int TAB_H = 12;
static const char* const kTabs[] = {"I2C", "Analógico", "IMU"};

static const char* knownName(uint8_t a) {
    switch (a) {
        case 0x23: return "BH1750 luz";
        case 0x29: return "VL53L0X distancia";
        case 0x38: return "AHT20 temp/humedad";
        case 0x3C: return "Pantalla OLED";
        case 0x40: return "INA219 / HDC1080";
        case 0x44: case 0x45: return "SHT3x/SHT4x temp/hum";
        case 0x48: return "ADS1115 ADC";
        case 0x52: return "Joystick";
        case 0x53: return "ADXL345 acelerómetro";
        case 0x57: return "MAX30102 / EEPROM";
        case 0x5A: return "MLX90614 / MPR121";
        case 0x60: return "Si1145 / MCP4725";
        case 0x68: return "MPU6050 / RTC DS3231";
        case 0x70: return "QMP6988 presión";
        case 0x76: case 0x77: return "BMP280/BME280";
        default:   return "";
    }
}

static uint8_t crc8(const uint8_t* d, int n) {        // Sensirion
    uint8_t c = 0xFF;
    for (int i = 0; i < n; ++i) { c ^= d[i]; for (int b = 0; b < 8; ++b) c = (c & 0x80) ? (c << 1) ^ 0x31 : c << 1; }
    return c;
}

void SensorsApp::onOpen()  { setTab(T_I2C); }

void SensorsApp::onClose() {
    if (_tab == T_I2C) M5.Ex_I2C.release();
    hal::groveRelease(this);
}

void SensorsApp::setTab(int t) {
    // Liberar lo que usaba la pestaña anterior.
    if (_tab == T_I2C && _busOk) { M5.Ex_I2C.release(); _busOk = false; }
    _tab = t;
    _err[0] = 0;
    _aN = 0;
    if (t == T_IMU) return;
    if (!hal::groveAcquire(this, "Sensores")) {
        snprintf(_err, sizeof(_err), "Grove en uso por %s", hal::groveOwnerName());
        return;
    }
    if (t == T_I2C) {
        _busOk = M5.Ex_I2C.begin();
        if (!_busOk) snprintf(_err, sizeof(_err), "No se pudo iniciar el I2C");
        else scanI2c();
    } else {
        const hal::BoardConfig& b = hal::board();
        pinMode(b.groveScl, INPUT);
        pinMode(b.groveSda, INPUT);
        analogSetAttenuation(ADC_11db);
    }
}

void SensorsApp::scanI2c() {
    _foundN = 0;
    _hasTH = _hasP = _hasLux = false;
    _bmpAddr = 0;
    if (!_busOk) return;
    for (uint8_t a = 0x08; a < 0x78 && _foundN < (int)sizeof(_found); ++a)
        if (M5.Ex_I2C.scanID(a, FREQ)) _found[_foundN++] = a;
    // BH1750: medición continua de alta resolución.
    for (int i = 0; i < _foundN; ++i) if (_found[i] == 0x23 && M5.Ex_I2C.start(0x23, false, FREQ)) {
        M5.Ex_I2C.write(0x10); M5.Ex_I2C.stop();
    }
    // BMP280/BME280: leer calibración y poner en modo normal.
    for (int i = 0; i < _foundN; ++i) {
        uint8_t a = _found[i];
        if (a != 0x76 && a != 0x77) continue;
        uint8_t id = M5.Ex_I2C.readRegister8(a, 0xD0, FREQ);
        if (id != 0x58 && id != 0x60) continue;
        uint8_t c[24];
        if (!M5.Ex_I2C.readRegister(a, 0x88, c, 24, FREQ)) continue;
        auto u16 = [&](int k) { return (uint16_t)(c[k] | (c[k + 1] << 8)); };
        _bmp.T1 = u16(0); _bmp.T2 = (int16_t)u16(2); _bmp.T3 = (int16_t)u16(4);
        _bmp.P1 = u16(6); _bmp.P2 = (int16_t)u16(8); _bmp.P3 = (int16_t)u16(10); _bmp.P4 = (int16_t)u16(12);
        _bmp.P5 = (int16_t)u16(14); _bmp.P6 = (int16_t)u16(16); _bmp.P7 = (int16_t)u16(18);
        _bmp.P8 = (int16_t)u16(20); _bmp.P9 = (int16_t)u16(22);
        _bmp.ok = true;
        M5.Ex_I2C.writeRegister8(a, 0xF5, 0xA0, FREQ);       // 1 s entre mediciones, sin filtro
        M5.Ex_I2C.writeRegister8(a, 0xF4, 0x27, FREQ);       // x1 temp, x1 presión, normal
        _bmpAddr = a;
        break;
    }
    readI2c();
}

bool SensorsApp::readSht(uint8_t addr, float& t, float& h) {
    uint8_t d[6];
    // SHT4x: un solo byte 0xFD.
    if (M5.Ex_I2C.start(addr, false, FREQ) && M5.Ex_I2C.write(0xFD) && M5.Ex_I2C.stop()) {
        delay(10);
        if (M5.Ex_I2C.start(addr, true, FREQ) && M5.Ex_I2C.read(d, 6, true) && M5.Ex_I2C.stop()
            && crc8(d, 2) == d[2] && crc8(d + 3, 2) == d[5]) {
            t = -45 + 175 * ((d[0] << 8) | d[1]) / 65535.0f;
            h = -6 + 125 * ((d[3] << 8) | d[4]) / 65535.0f;
            h = h < 0 ? 0 : h > 100 ? 100 : h;
            return true;
        }
        M5.Ex_I2C.stop();
    }
    // SHT3x: 0x2400 (alta repetibilidad, sin "clock stretching").
    if (M5.Ex_I2C.start(addr, false, FREQ) && M5.Ex_I2C.write(0x24) && M5.Ex_I2C.write(0x00) && M5.Ex_I2C.stop()) {
        delay(16);
        if (M5.Ex_I2C.start(addr, true, FREQ) && M5.Ex_I2C.read(d, 6, true) && M5.Ex_I2C.stop()
            && crc8(d, 2) == d[2] && crc8(d + 3, 2) == d[5]) {
            t = -45 + 175 * ((d[0] << 8) | d[1]) / 65535.0f;
            h = 100 * ((d[3] << 8) | d[4]) / 65535.0f;
            return true;
        }
        M5.Ex_I2C.stop();
    }
    return false;
}

bool SensorsApp::readBmp(uint8_t a, float& t, float& p) {
    uint8_t d[6];
    if (!_bmp.ok || !M5.Ex_I2C.readRegister(a, 0xF7, d, 6, FREQ)) return false;
    int32_t adcP = (d[0] << 12) | (d[1] << 4) | (d[2] >> 4);
    int32_t adcT = (d[3] << 12) | (d[4] << 4) | (d[5] >> 4);
    // Fórmulas de compensación de la hoja de datos de Bosch (punto flotante).
    double v1 = (adcT / 16384.0 - _bmp.T1 / 1024.0) * _bmp.T2;
    double v2 = (adcT / 131072.0 - _bmp.T1 / 8192.0) * (adcT / 131072.0 - _bmp.T1 / 8192.0) * _bmp.T3;
    double tFine = v1 + v2;
    t = (float)(tFine / 5120.0);
    v1 = tFine / 2.0 - 64000.0;
    v2 = v1 * v1 * _bmp.P6 / 32768.0;
    v2 = v2 + v1 * _bmp.P5 * 2.0;
    v2 = v2 / 4.0 + _bmp.P4 * 65536.0;
    v1 = (_bmp.P3 * v1 * v1 / 524288.0 + _bmp.P2 * v1) / 524288.0;
    v1 = (1.0 + v1 / 32768.0) * _bmp.P1;
    if (v1 == 0) return false;
    double pr = 1048576.0 - adcP;
    pr = (pr - v2 / 4096.0) * 6250.0 / v1;
    v1 = _bmp.P9 * pr * pr / 2147483648.0;
    v2 = pr * _bmp.P8 / 32768.0;
    pr = pr + (v1 + v2 + _bmp.P7) / 16.0;
    p = (float)(pr / 100.0);                                 // hPa
    return true;
}

void SensorsApp::readI2c() {
    if (!_busOk) return;
    for (int i = 0; i < _foundN; ++i) {
        uint8_t a = _found[i];
        if ((a == 0x44 || a == 0x45) && !_hasTH) _hasTH = readSht(a, _temp, _hum);
        else if ((a == 0x44 || a == 0x45)) readSht(a, _temp, _hum);
        if (a == 0x23) {
            uint8_t d[2];
            if (M5.Ex_I2C.start(0x23, true, FREQ) && M5.Ex_I2C.read(d, 2, true) && M5.Ex_I2C.stop()) {
                _lux = ((d[0] << 8) | d[1]) / 1.2f; _hasLux = true;
            } else M5.Ex_I2C.stop();
        }
    }
    if (_bmpAddr) _hasP = readBmp(_bmpAddr, _temp2, _press);
}

void SensorsApp::onTick(uint32_t now) {
    uint32_t period = _tab == T_I2C ? 1000 : 100;
    if (now - _last < period) return;
    _last = now;
    if (_tab == T_I2C && _busOk) readI2c();
    else if (_tab == T_ANALOG && !_err[0]) {
        const hal::BoardConfig& b = hal::board();
        if (_aN == HIST) { memmove(_a1, _a1 + 1, sizeof(uint16_t) * (HIST - 1)); memmove(_a2, _a2 + 1, sizeof(uint16_t) * (HIST - 1)); --_aN; }
        _a1[_aN] = (uint16_t)analogReadMilliVolts(b.groveScl);
        _a2[_aN] = (uint16_t)analogReadMilliVolts(b.groveSda);
        ++_aN;
    } else if (_tab == T_IMU && M5.Imu.isEnabled()) {
        M5.Imu.update();
        auto d = M5.Imu.getImuData();
        for (int i = 0; i < 3; ++i) { _acc[i] = d.accel.value[i]; _gyr[i] = d.gyro.value[i]; }
    }
    requestRedraw();
}

void SensorsApp::onKey(const KeyEvent& e) {
    requestRedraw();
    if (e.key == Key::Tab) { setTab((_tab + (e.has(mods::Shift) ? T_COUNT - 1 : 1)) % T_COUNT); return; }
    if (e.key == Key::Esc || e.navBack()) { requestClose(); return; }
    if (e.key == Key::Char && tolower((unsigned char)e.ch) == 'r') setTab(_tab);
}

void SensorsApp::onDraw(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    int x = a.x + 2;
    for (int t = 0; t < T_COUNT; ++t) {
        int w = ui::textWidth(kTabs[t]) + 12;
        bool on = t == _tab;
        g.fillRoundRect(x, a.y + 1, w, TAB_H + 2, 3, on ? theme::ORANGE : (classic ? theme::GRAY_LIGHT : theme::CHARCOAL_LIGHT));
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(on ? theme::WHITE : theme::windowFgDim());
        ui::drawText(g, kTabs[t], x + w / 2, a.y + 1 + TAB_H / 2 + 1);
        x += w + 3;
    }
    g.drawFastHLine(a.x, a.y + TAB_H + 2, a.w, theme::ORANGE);
    g.setTextDatum(lgfx::textdatum_t::middle_right);
    g.setTextColor(theme::windowFgDim());
    ui::drawText(g, "Tab · R", a.x + a.w - 3, a.y + 7);
    Rect b = a;
    b.y += TAB_H + 4; b.h -= TAB_H + 4;
    if (_err[0] && _tab != T_IMU) {
        g.setTextDatum(lgfx::textdatum_t::middle_center);
        g.setTextColor(theme::ERR_RED);
        ui::drawText(g, _err, b.x + b.w / 2, b.y + 20);
        g.setTextColor(theme::windowFgDim());
        ui::drawText(g, "Ciérrala y presiona R", b.x + b.w / 2, b.y + 34);
        return;
    }
    switch (_tab) {
        case T_I2C:    drawI2c(g, b); break;
        case T_ANALOG: drawAnalog(g, b); break;
        default:       drawImu(g, b); break;
    }
}

void SensorsApp::drawI2c(LovyanGFX& g, const Rect& a) {
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    char buf[48];
    // Lecturas grandes
    int y = a.y + 2;
    g.setTextDatum(lgfx::textdatum_t::top_left);
    int x = a.x + 3;
    auto big = [&](const char* val, const char* unit, const char* name, uint16_t col) {
        g.setTextColor(col); g.setTextSize(2); ui::drawText(g, val, x, y); g.setTextSize(1);
        int w = ui::textWidth(val) * 2;
        g.setTextColor(dim); ui::drawText(g, unit, x + w + 2, y + 7);
        ui::drawText(g, name, x, y + 17);
        x += (w + ui::textWidth(unit) + 10 > 72) ? w + ui::textWidth(unit) + 10 : 72;
    };
    bool any = false;
    if (_hasTH) { snprintf(buf, sizeof(buf), "%.1f", _temp); big(buf, "°C", "Temperatura", theme::ORANGE);
                  snprintf(buf, sizeof(buf), "%.0f", _hum);  big(buf, "%", "Humedad", theme::rgb(0x3A, 0x8D, 0xDE)); any = true; }
    if (_hasP)  { snprintf(buf, sizeof(buf), "%.0f", _press); big(buf, "hPa", "Presión", theme::OK_GREEN);
                  if (!_hasTH) { snprintf(buf, sizeof(buf), "%.1f", _temp2); big(buf, "°C", "Temperatura", theme::ORANGE); } any = true; }
    if (_hasLux && x < a.x + a.w - 60) { snprintf(buf, sizeof(buf), "%.0f", _lux); big(buf, "lx", "Luz", theme::WARN_YELLOW); any = true; }

    int ly = any ? a.y + 32 : a.y + 2;
    g.setTextColor(dim);
    if (!_foundN) {
        ui::drawText(g, "No hay dispositivos I2C en el Grove.", a.x + 3, ly);
        ui::drawText(g, "Conecta un sensor y presiona R.", a.x + 3, ly + 11);
        return;
    }
    snprintf(buf, sizeof(buf), "%d dispositivo%s:", _foundN, _foundN == 1 ? "" : "s");
    ui::drawText(g, buf, a.x + 3, ly);
    int rows = (a.y + a.h - ly - 10) / 10;
    for (int i = 0; i < _foundN && i < rows * 2; ++i) {
        int col = i / rows, r = i % rows;
        const char* n = knownName(_found[i]);
        snprintf(buf, sizeof(buf), "0x%02X %s", _found[i], n[0] ? n : "desconocido");
        g.setTextColor(n[0] ? fg : dim);
        ui::drawTextFit(g, buf, a.x + 3 + col * 118, ly + 11 + r * 10, 116);
    }
}

void SensorsApp::drawAnalog(LovyanGFX& g, const Rect& a) {
    const bool classic = theme::style() == theme::Style::Clasico;
    const uint16_t dim = theme::windowFgDim();
    const uint16_t c1 = theme::ORANGE, c2 = theme::rgb(0x3A, 0x8D, 0xDE);
    const int gx = a.x + 3, gy = a.y + 2, gw = 150, gh = a.h - 4;
    g.fillRect(gx, gy, gw, gh, classic ? theme::WHITE : theme::BLACK);
    for (int k = 1; k < 3; ++k) g.drawFastHLine(gx, gy + gh * k / 3, gw, classic ? theme::GRAY_LIGHT : theme::CHARCOAL_LIGHT);
    g.drawRect(gx, gy, gw, gh, theme::GRAY_DARK);
    for (int i = 1; i < _aN && i < gw - 2; ++i) {
        int k = _aN - i;
        int x1 = gx + gw - 2 - i;
        auto Y = [&](uint16_t mv) { int v = mv > 3300 ? 3300 : mv; return gy + gh - 2 - v * (gh - 3) / 3300; };
        g.drawLine(x1, Y(_a1[k - 1]), x1 + 1, Y(_a1[k]), c1);
        g.drawLine(x1, Y(_a2[k - 1]), x1 + 1, Y(_a2[k]), c2);
    }
    int x = a.x + 160;
    char buf[24];
    g.setTextDatum(lgfx::textdatum_t::top_left);
    for (int ch = 0; ch < 2; ++ch) {
        uint16_t v = _aN ? (ch ? _a2[_aN - 1] : _a1[_aN - 1]) : 0;
        int y = a.y + 2 + ch * 34;
        g.setTextColor(dim);
        ui::drawText(g, ch ? "G2" : "G1", x, y);
        g.setTextColor(ch ? c2 : c1);
        g.setTextSize(2);
        snprintf(buf, sizeof(buf), "%.2f", v / 1000.0f);
        ui::drawText(g, buf, x, y + 10);
        g.setTextSize(1);
        g.setTextColor(dim);
        ui::drawText(g, "V", x + ui::textWidth(buf) * 2 + 2, y + 17);
    }
    g.setTextColor(dim);
    ui::drawText(g, "Máx. 3.3 V", x, a.y + a.h - 10);
}

void SensorsApp::drawImu(LovyanGFX& g, const Rect& a) {
    const uint16_t fg = theme::windowFg(), dim = theme::windowFgDim();
    g.setTextDatum(lgfx::textdatum_t::top_left);
    if (!M5.Imu.isEnabled()) {
        g.setTextColor(dim);
        ui::drawText(g, "Este equipo no tiene IMU.", a.x + 4, a.y + 6);
        ui::drawText(g, "(El Cardputer ADV sí la trae.)", a.x + 4, a.y + 18);
        return;
    }
    char buf[32];
    const char* ax[] = {"X", "Y", "Z"};
    const uint16_t col[] = {theme::ERR_RED, theme::OK_GREEN, theme::rgb(0x3A, 0x8D, 0xDE)};
    g.setTextColor(fg);
    ui::drawText(g, "Aceleración (g)", a.x + 4, a.y + 2);
    ui::drawText(g, "Giro (°/s)", a.x + 124, a.y + 2);
    for (int i = 0; i < 3; ++i) {
        int y = a.y + 16 + i * 14;
        g.setTextColor(col[i]);
        ui::drawText(g, ax[i], a.x + 4, y);
        // Barra centrada: ±2 g
        int cx = a.x + 62, w = 50;
        g.drawRect(cx - w, y, w * 2, 8, theme::GRAY_DARK);
        int v = (int)(_acc[i] / 2.0f * w); v = v > w ? w : v < -w ? -w : v;
        if (v >= 0) g.fillRect(cx, y + 1, v, 6, col[i]); else g.fillRect(cx + v, y + 1, -v, 6, col[i]);
        g.setTextColor(fg);
        snprintf(buf, sizeof(buf), "%+.1f", _gyr[i]);
        ui::drawText(g, ax[i], a.x + 124, y);
        ui::drawText(g, buf, a.x + 136, y);
    }
    // Inclinación
    float pitch = atan2f(_acc[0], sqrtf(_acc[1] * _acc[1] + _acc[2] * _acc[2])) * 57.3f;
    float roll = atan2f(_acc[1], _acc[2]) * 57.3f;
    g.setTextColor(dim);
    snprintf(buf, sizeof(buf), "Inclinación %+.0f° / %+.0f°", pitch, roll);
    ui::drawText(g, buf, a.x + 4, a.y + 62);
}
