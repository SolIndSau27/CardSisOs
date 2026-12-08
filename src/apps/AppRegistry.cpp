/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/AppRegistry.cpp — Registro de apps. Agregar una app = agregar una fila.
 *
 * En la Fase 1 las fábricas están en nullptr: el escritorio muestra los
 * íconos y avisa que la app llega en una fase posterior.
 */
#include "AppRegistry.h"
#include "About/AboutApp.h"
#include "Accordion/AccordionApp.h"
#include "Calculator/CalculatorApp.h"

// Fábricas de apps que usan la microSD o el sistema (sus cabeceras traen
// librerías de Arduino que el renderizador de PC no tiene).
App* createFilesApp();
App* createNotepadApp();
App* createTerminalApp();
App* createTaskManagerApp();
App* createNetMonitorApp();
App* createSerialMonitorApp();
App* createModbusApp();
App* createSensorsApp();
App* createStoreApp();
#include "Settings/SettingsApp.h"
#include <string.h>

using ui::Icon;

static const AppInfo kApps[] = {
    // id          título                     etiqueta     ícono               categoría               escritorio  fábrica
    { "files",     "Explorador de archivos",  "Archivos",  Icon::Files,        AppCategory::System,     true,  &createFilesApp },
    { "notepad",   "Bloc de notas",           "Notas",     Icon::Notepad,      AppCategory::Apps,       true,  &createNotepadApp },
    { "terminal",  "Terminal",                "Terminal",  Icon::Terminal,     AppCategory::System,     true,  &createTerminalApp },
    { "calc",      "Calculadora",             "Calcular",  Icon::Calculator,   AppCategory::Apps,       true,  &CalculatorApp::create },
    { "settings",  "Configuración",           "Config.",   Icon::Settings,     AppCategory::System,     true,  &SettingsApp::create },
    { "taskmgr",   "Administrador de tareas", "Tareas",    Icon::TaskManager,  AppCategory::System,     true,  &createTaskManagerApp },
    { "about",     "Acerca de",               "Acerca de", Icon::About,        AppCategory::System,     true,  &AboutApp::create },
    // Redes
    { "netmon",    "Monitor de red",          "Red",       Icon::Network,      AppCategory::Network,    false, &createNetMonitorApp },
    // Juegos y música
    { "accordion", "Acordeón",                "Acordeón",  Icon::Accordion,    AppCategory::Games,      false, &AccordionApp::create },
    // Automatización industrial (esqueleto para versiones futuras)
    { "serialmon", "Monitor serial",          "Serial",    Icon::SerialMonitor,AppCategory::Industrial, true,  &createSerialMonitorApp },
    { "modbus",    "Modbus RTU/TCP",          "Modbus",    Icon::Modbus,       AppCategory::Industrial, false, &createModbusApp },
    { "sensors",   "Sensores Grove",          "Sensores",  Icon::Sensor,       AppCategory::Industrial, false, &createSensorsApp },
    // Mis apps
    { "store",     "Tienda de apps",          "Tienda",    Icon::Store,        AppCategory::User,       true,  &createStoreApp },
};

const char* categoryName(AppCategory c) {
    switch (c) {
        case AppCategory::System:     return "Sistema";
        case AppCategory::Apps:       return "Aplicaciones";
        case AppCategory::Network:    return "Redes";
        case AppCategory::Games:      return "Juegos y música";
        case AppCategory::Industrial: return "Industrial";
        case AppCategory::User:       return "Mis apps";
    }
    return "";
}

namespace apps {

static constexpr int BUILTIN = (int)(sizeof(kApps) / sizeof(kApps[0]));

int count() { return BUILTIN + userCount(); }

const AppInfo& at(int i) { return i < BUILTIN ? kApps[i] : userAt(i - BUILTIN); }

const AppInfo* find(const char* id) {
    for (int i = 0; i < count(); ++i) if (strcmp(at(i).id, id) == 0) return &at(i);
    return nullptr;
}

}  // namespace apps
