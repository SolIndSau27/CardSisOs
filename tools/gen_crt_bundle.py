#!/usr/bin/env python3
# © 2026 Soluciones Saucedo — CardSisOs
#
# Genera data/x509_crt_bundle.bin: certificados raíz para HTTPS (descargas de
# actualizaciones), en el formato que lee esp_crt_bundle de WiFiClientSecure:
#
#   [u16 cantidad] y por cada certificado, ordenados por "subject" (DER):
#   [u16 largo_nombre][u16 largo_llave][subject DER][llave pública DER]
#
# Uso: python3 tools/gen_crt_bundle.py [archivo.pem]
#      (por omisión, el almacén de CA del sistema, que es el de Mozilla)
import struct, sys, pathlib
from cryptography import x509
from cryptography.hazmat.primitives import serialization

src = sys.argv[1] if len(sys.argv) > 1 else "/etc/ssl/certs/ca-certificates.crt"
certs = x509.load_pem_x509_certificates(pathlib.Path(src).read_bytes())

entries = {}
for c in certs:
    name = c.subject.public_bytes()
    key = c.public_key().public_bytes(serialization.Encoding.DER,
                                      serialization.PublicFormat.SubjectPublicKeyInfo)
    entries[name] = key            # nombres repetidos: se queda el último

out = bytearray(struct.pack(">H", len(entries)))
for name in sorted(entries):
    key = entries[name]
    out += struct.pack(">HH", len(name), len(key)) + name + key

dst = pathlib.Path(__file__).resolve().parent.parent / "data" / "x509_crt_bundle.bin"
dst.write_bytes(out)
print(f"{len(entries)} certificados, {len(out)} bytes -> {dst}")
