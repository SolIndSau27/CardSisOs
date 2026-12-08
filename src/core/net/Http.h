/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/Http.h — Descargas HTTP/HTTPS pequeñas a memoria.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace http {

// Descarga url en buf (hasta max-1 bytes, termina en 0). Bloquea hasta
// terminar: llamarla desde una tarea aparte si se quiere que la interfaz
// siga respondiendo. Devuelve el código HTTP (200 = bien) o negativo si
// falló; en err queda un mensaje legible.
int get(const char* url, char* buf, size_t max, size_t* len, char* err, size_t errLen);

// Igual que get(), pero en segundo plano. Sólo una descarga a la vez.
bool        startAsync(const char* url, size_t max);
bool        busy();
bool        done();               // terminó (bien o mal) y hay resultado
int         resultCode();
const char* resultError();
char*       takeResult(size_t* len);   // el que la toma la libera con free()

}  // namespace http
