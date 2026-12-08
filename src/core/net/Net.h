/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/Net.h — WiFi: conexión con la red guardada, búsqueda de redes.
 *
 * Nada aquí bloquea el bucle principal: la conexión y el escaneo corren en
 * segundo plano y el kernel consulta el estado en cada ciclo.
 */
#pragma once
#include <stdint.h>

namespace net {

enum class State : uint8_t { Off, Connecting, Connected, Failed };

void  begin();                                   // conecta a la red guardada, si hay
void  update(uint32_t nowMs);                    // llamar en cada ciclo del kernel
State state();
bool  connected();

// true una sola vez, justo después de conectarse (para revisar actualizaciones).
bool  justConnected();

// Guarda la red en la configuración y se conecta.
void  connect(const char* ssid, const char* pass);
void  disconnect();

const char* ssid();                              // red actual o guardada
void  ipString(char* out, int n);
int   rssi();                                    // dBm, 0 si no hay conexión

// Escaneo de redes ----------------------------------------------------------------
void  startScan();
bool  scanning();
int   scanCount();                               // -1 mientras escanea
const char* scanSsid(int i);
int   scanRssi(int i);
bool  scanOpen(int i);                           // sin contraseña
int   scanChannel(int i);
const char* scanAuth(int i);                     // "WPA2", "Abierta", ...
void  scanBssid(int i, char* out, int n);        // MAC del punto de acceso
void  gatewayString(char* out, int n);           // puerta de enlace (módem)
uint32_t localIp();                              // en orden de red (como IPAddress)
uint32_t subnetMask();
int   channel();                                 // canal de la red conectada
int   scanError();                               // 0 = bien; <0 = falló el escaneo
int   logCount();                                // bitácora de diagnóstico
void  logGet(int i, char* out, int n);           // 0 = línea más antigua
const char* failReason();                        // motivo en español si no se pudo conectar
const char* scanDiag();                          // motivo del fallo (texto), "" si no hay

// Diagnóstico de una conexión fallida a host:443. Escribe en out qué paso
// falló (DNS, conexión o cifrado). Si falló el DNS, cambia a DNS públicos
// (1.1.1.1 y 8.8.8.8) y devuelve true para que se reintente.
bool  diagnose(const char* host, char* out, int n);
void  usePublicDns();

}  // namespace net
