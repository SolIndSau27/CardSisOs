/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/Updater.h — Actualización del sistema por WiFi (OTA).
 *
 * 1. Descarga manifest.json de la última versión publicada en GitHub:
 *      { "version": "0.3.0", "url": "https://…/firmware.bin",
 *        "size": 712345, "md5": "…", "notes": "…" }
 * 2. Si es más nueva que la instalada, el usuario decide si instalar.
 * 3. El .bin se escribe en la otra partición de app (ota_0 / ota_1) mientras
 *    el sistema actual sigue funcionando; luego se reinicia.
 * 4. Si la versión nueva no llega a arrancar bien, el bootloader regresa
 *    solo a la anterior (rollback). Ver confirmBootOk().
 *
 * La red se usa desde una tarea aparte para no congelar la interfaz.
 */
#pragma once
#include <stdint.h>

namespace updater {

// Dirección fija del archivo de versión (repositorio público de publicaciones).
constexpr const char* MANIFEST_URL =
    "https://github.com/SolIndSau27/cardsisos-releases/releases/latest/download/manifest.json";

enum class State : uint8_t {
    Idle,          // sin revisar
    Checking,
    UpToDate,
    Available,     // hay versión nueva: latestVersion(), notes()
    Downloading,   // progress() 0..100
    ReadyToReboot,
    Error,         // error()
};

void  checkAsync();                // revisa en segundo plano
void  installAsync();              // descarga e instala la versión disponible
State state();
int   progress();
const char* latestVersion();
const char* notes();
const char* error();

// Llamar cuando el sistema arrancó bien (escritorio listo). Mientras no se
// llame, un reinicio vuelve a la versión anterior.
void  confirmBootOk();
bool  rolledBack();                // true si este arranque viene de un rollback

// Compara "a.b.c": <0, 0, >0
int   compareVersions(const char* a, const char* b);

}  // namespace updater
