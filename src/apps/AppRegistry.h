/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * apps/AppRegistry.h — Catálogo de aplicaciones instaladas.
 */
#pragma once
#include <stdint.h>
#include "App.h"
#include "ui/Icons.h"

// Cada categoría es una carpeta del menú Inicio.
enum class AppCategory : uint8_t { System, Apps, Network, Games, Industrial, User };
constexpr int APP_CATEGORIES = 6;
const char* categoryName(AppCategory c);

struct AppInfo {
    const char* id;           // identificador corto, p. ej. "notepad"
    const char* title;        // título de ventana / menú Inicio
    const char* label;        // etiqueta bajo el ícono (máx. ~9 caracteres)
    ui::Icon    icon;
    AppCategory category;
    bool        onDesktop;    // mostrar ícono en el escritorio
    App*      (*create)();    // fábrica; nullptr = aún no disponible
};

namespace apps {

int            count();
const AppInfo& at(int index);
const AppInfo* find(const char* id);

// Apps Lua instaladas en la microSD (/apps/*.lua): aparecen en "Mis apps".
void        scanUserApps();             // volver a leer la carpeta (al instalar/borrar)
int         userCount();
const AppInfo& userAt(int index);
const char* userPath(const AppInfo* info);   // ruta del .lua o nullptr si no es de usuario

}  // namespace apps
