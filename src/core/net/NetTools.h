/*
 * CardSisOs — Shell estilo Windows para M5Stack Cardputer
 * © 2026 Soluciones Saucedo · solucionessaucedo.com
 *
 * core/net/NetTools.h — Herramientas de diagnóstico de red que corren en
 * segundo plano: ping continuo, búsqueda de equipos en la red local y
 * prueba de velocidad de descarga. Las apps sólo leen el estado.
 */
#pragma once
#include <stdint.h>

namespace nettools {

// --- Ping --------------------------------------------------------------------
struct PingStats {
    char     host[48];
    uint32_t ip;             // 0 mientras se resuelve el nombre
    bool     running;
    bool     resolveFailed;
    int      sent, recv;
    int      lastMs;         // -1 = sin respuesta
    int      minMs, maxMs;
    float    avgMs;
};
bool  pingStart(const char* host);           // nombre o IP; intervalo de 1 s
void  pingStop();
const PingStats& ping();
// Últimos tiempos de respuesta (ms, -1 = perdido), del más viejo al más nuevo.
int   pingHistory(int16_t* out, int max);

// --- Equipos en la red local -------------------------------------------------
struct Device {
    uint32_t ip;             // orden de red (como IPAddress)
    uint8_t  mac[6];
    bool     hasMac;
    int16_t  rttMs;          // -1 = no respondió al ping (sí al ARP)
};
bool  sweepStart();                         // revisa la /24 de este equipo
void  sweepStop();
bool  sweeping();
int   sweepProgress();                      // 0..254
int   deviceCount();
const Device& device(int i);

// --- Puertos abiertos de un equipo (auditoría de tu red) -------------------------
struct OpenPort { uint16_t port; const char* name; bool risky; char banner[40]; };
bool  portScanStart(uint32_t ip);           // ~35 puertos comunes (TCP)
bool  portScanning();
int   portScanProgress();                   // puertos revisados
int   portScanTotal();
uint32_t portScanIp();
int   openPortCount();
const OpenPort& openPort(int i);

// Resumen de auditoría de TU red (puertos del módem, WiFi débil cerca).
struct AuditItem { char text[56]; uint8_t level; };   // 0 info, 1 aviso, 2 riesgo
int   auditBuild(AuditItem* out, int max, int routerOpenPorts, const bool* portRisky);

// --- Velocidad ---------------------------------------------------------------
enum class SpeedState : uint8_t { Idle, Running, Done, Failed };
bool  speedStart();
SpeedState speedState();
float speedMbps();                          // en curso o final
uint32_t speedBytes();
const char* speedError();

void  stopAll();
void  ipToStr(uint32_t ip, char* out, int n);

}  // namespace nettools
