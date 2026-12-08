<!-- © 2026 Soluciones Saucedo · solucionessaucedo.com -->

# data/

Assets de CardSisOs que no van compilados dentro del firmware.

En la versión 1 el logo y los íconos se dibujan con primitivas en el código
(`src/ui/Logo.cpp`, `src/ui/Icons.cpp`), así que esta carpeta está vacía a propósito.

Usos previstos:

- `sd/`: estructura inicial para copiar a la raíz de la microSD
  (`/CardSisOs/notas`, `/CardSisOs/config`, etc.). Se agrega en la Fase 3.
- Íconos o fondos opcionales en formato BMP/PNG para cargar desde la microSD
  sin recompilar.
