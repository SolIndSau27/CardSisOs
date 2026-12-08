<!-- © 2026 Soluciones Saucedo · solucionessaucedo.com -->

# CardSisOs

**Shell estilo Windows para M5Stack Cardputer**
by **Soluciones Saucedo**: [solucionessaucedo.com](https://solucionessaucedo.com) · 614 712 8301 · ventas@solucionessaucedo.com

![Arranque](docs/img/splash_1600.png)
![Inicio](docs/img/desktop.png)
![Menú Inicio](docs/img/start_menu.png)
![Acordeón](docs/img/accordion.png)
![Calculadora](docs/img/calculator.png)
![Canales WiFi](docs/img/net_canal.png)
![Puertos abiertos](docs/img/net_puertos.png)
![Auditoría de red](docs/img/net_audit.png)

---

## Hardware soportado

| Modelo | Teclado | Audio | Estado |
|---|---|---|---|
| **Cardputer ADV (v1.1)** | TCA8418 (I2C) | Códec ES8311 | Objetivo principal |
| Cardputer original | Matriz GPIO (74HC138) | NS4168 | Compatible (mismo firmware) |

El modelo se detecta solo al arrancar. Todo lo que depende del modelo vive en
`src/core/hal/`; el resto del sistema no sabe qué Cardputer está usando.

## Estado del proyecto

- [x] **Fase 1**: estructura, HAL, splash animado, escritorio, barra de tareas
- [x] **Fase 2**: gestor de ventanas, menú Inicio con búsqueda, Alt+Tab, 3 estilos de interfaz, app Acerca de, modo dev
- [ ] **Fase 3** (en curso): ~~Configuración + WiFi~~ ✓, ~~actualización por WiFi~~ ✓, ~~menú con carpetas~~ ✓, ~~Acordeón~~ ✓, ~~Archivos~~ ✓, ~~Notas~~ ✓, ~~Terminal~~ ✓, ~~Calculadora~~ ✓, ~~Tareas~~ ✓
- [ ] **Fase 4**: instalar apps desde un link (descarga por WiFi a la microSD), dos tipos:
  - **Apps en script** (Lua): abren como ventanas de CardSisOs y usan su API (dibujo, teclado, WiFi, archivos)
  - **Firmwares `.bin`**: se instalan en una partición aparte y corren en lugar del sistema; al reiniciar con una tecla se vuelve a CardSisOs
- [x] Redes e industrial: Monitor de red (redes, canales, señal, ping, equipos, puertos, velocidad), Monitor serial, Modbus RTU/TCP, Sensores Grove

## Teclado

| Acción | Teclas |
|---|---|
| Flechas | `Fn` + `;` `.` `,` `/`  (en menús también sin `Fn`) |
| Abrir | `Enter` (en el inicio abre el menú; escribir una letra lo abre buscando) |
| Menú Inicio | `Opt` (tocar y soltar) · `Fn` + `Espacio` · botón lateral `G0` |
| Esc | `Fn` + `` ` `` |
| Suprimir | `Fn` + `Backspace` |
| Cambiar ventana | `Alt` + `Tab` (soltar `Alt` para confirmar) |
| Cerrar ventana | `Ctrl` + `W` |
| Minimizar | `Ctrl` + `M` |
| Mostrar escritorio | `Ctrl` + `D` |

## Apps

| App | Uso |
|---|---|
| **Explorador de archivos** | microSD. `Enter` abre (los de texto en Notas), `Backspace` sube, `Ctrl`+`N` carpeta, `Ctrl`+`T` archivo, `Ctrl`+`R` renombrar, `Ctrl`+`C`/`V` copiar y pegar, `Fn`+`Backspace` borrar |
| **Bloc de notas** | `Fn`+flechas mueven el cursor, `Ctrl`+`S` guarda (en `/notas`), `Ctrl`+`G` guardar como, `Ctrl`+`N` nuevo, `Ctrl`+`O` abre el Explorador |
| **Terminal** | `ayuda` lista los comandos: `ls cd cat mkdir rm mv cp touch echo df mem bat wifi ip redes apps abrir brillo vol reiniciar`. `Tab` completa nombres, `Fn`+`;`/`.` historial |
| **Calculadora** | Escribe y `Enter`: `2+3*4`, `(1+2)^2`, `raiz(2)`, `sen(30)`, `15%*200`, `ans/2`, `pi`. Ángulos en grados |
| **Monitor de red** (Redes) | Pestañas con `Tab`: **Redes** (intensidad, canal, seguridad; `Enter` detalles), **Canal** (ocupación de los canales 1-13), **Señal** (gráfica de tu conexión, IP y módem), **Ping** (equipo o dominio + `Enter`), **Equipos** (`Enter` busca los equipos de tu red; `P` revisa sus puertos abiertos y marca en rojo los riesgosos), **Vel.** (prueba de velocidad de descarga) y **Audit** (resumen de seguridad). En puertos identifica el servicio (banner, como `nmap -sV`). Audita sólo redes tuyas o con permiso |
| **Monitor serial** (Industrial) | UART por el Grove (RX = G1, TX = G2) o por USB. Escribe y `Enter` envía. `Ctrl`+`B` baudios, `Ctrl`+`E` fin de línea, `Ctrl`+`H` hex, `Ctrl`+`K` pausa, `Ctrl`+`L` limpiar, `Ctrl`+`P` Grove/USB, `Ctrl`+`X` intercambia RX/TX |
| **Modbus RTU/TCP** (Industrial) | Maestro Modbus. RTU por el Grove con un adaptador RS-485, o TCP por WiFi. `Fn`+`;`/`.` eligen el campo, `Fn`+`,`/`/` cambian el valor (o escribe el número), `Enter` envía, `P` sondeo cada segundo, `H` hexadecimal. Funciones 01, 02, 03, 04, 05 y 06 |
| **Sensores Grove** (Industrial) | **I2C**: busca dispositivos y lee SHT3x/SHT4x (ENV III/IV), BMP280/BME280 y BH1750. **Analógico**: voltaje en G1 y G2. **IMU**: acelerómetro y giroscopio del ADV. `Tab` cambia, `R` vuelve a buscar |
| **Administrador de tareas** | Pestaña Apps (`Enter` ir, `X` finalizar) y Rendimiento (memoria, WiFi, batería). `Tab` cambia de pestaña |

## Acordeón (Juegos y música)

Acordeón diatónico de botones, bisonoro como uno de verdad (cada botón da una nota
al cerrar el fuelle y otra al abrir), en los 12 tonos y con 6 sonidos sintetizados.

| | Teclas |
|---|---|
| Hilera 1 (p. ej. Sol) | `P` … `Q` (el botón 1, el más grave, es el de la derecha, como en uno real) |
| Hilera 2 (p. ej. Do) | `'` … `A` |
| Hilera 3 (p. ej. Fa) | `/` … `Z` |
| Bajos (bajo y acorde de I, IV, V, ♭VII, vi, II) | `1` … `=` |
| Abrir el fuelle | mantener `Espacio` (suelto = cerrar) |
| Cambiar tono (GCF, FB♭E♭, EAD, ADG…) | `Tab` (`Shift`+`Tab` regresa) |
| Cambiar sonido | `Fn` + `,` / `/` |
| Octava | `Fn` + `;` / `.` |

Los sonidos se generan con tablas de onda: el "musette" (voces desafinadas que
baten) va dentro de la misma tabla, así cada nota ocupa un solo canal de audio.

## Cómo compilar y flashear (sin permisos de administrador)

Todo se instala a nivel de usuario.

### Opción A: VS Code + PlatformIO (recomendada)

1. Instala [VS Code](https://code.visualstudio.com/) con el instalador **"User Installer"** (no pide administrador).
2. En VS Code abre Extensiones (`Ctrl+Shift+X`), busca **PlatformIO IDE** e instálala.
   La primera vez descarga sus herramientas en tu carpeta de usuario (`~/.platformio`).
3. `Archivo → Abrir carpeta…` y elige la carpeta de este repositorio.
4. Conecta el Cardputer por USB-C.
5. En la barra inferior de PlatformIO pulsa **✓ Build** y después **→ Upload**.
   La primera compilación descarga el toolchain del ESP32-S3 (unos minutos).

### Opción B: línea de comandos

```bash
python -m pip install --user platformio
pio run                 # compilar
pio run -t upload       # flashear
pio run -e cardputer-dev -t upload   # modo desarrollador (logs + FPS/memoria en pantalla)
pio device monitor      # ver mensajes por USB (115200)
```

### Si la PC no detecta el Cardputer

Windows 10/11, macOS y Linux usan su controlador USB-CDC integrado; no hace falta
instalar nada. Si la subida falla:

1. Apaga el Cardputer.
2. Mantén presionado el botón **G0** (lateral) y conecta el cable USB.
3. Suelta G0 y vuelve a pulsar **Upload**.
4. Al terminar, presiona el botón de reset (o desconecta y conecta).

En Linux, si aparece "permission denied" en `/dev/ttyACM0`, tu usuario debe estar
en el grupo `dialout` (eso sí requiere que alguien con admin lo agregue una vez).

## Actualizaciones por WiFi

1. En el Cardputer: **Inicio › Configuración › WiFi**, elige tu red y escribe la contraseña.
2. Al conectarse, CardSisOs revisa si hay versión nueva y muestra un aviso.
3. **Configuración › Actualizaciones › Enter** descarga e instala; luego **Enter** reinicia.

La versión nueva se escribe en la otra partición de app mientras la actual sigue
funcionando. Si la nueva no llega al escritorio, el equipo regresa solo a la anterior.

### Publicar una versión (desarrolladores)

1. Sube `CARDSISOS_VERSION` (y escribe la nota en `CARDSISOS_NOTES`) en `src/core/Version.h` y haz push (a la rama de desarrollo o a `main`).
2. Si esa versión no está publicada todavía, GitHub Actions la compila y la publica sola en
   [cardsisos-releases](https://github.com/SolIndSau27/cardsisos-releases)
   (`firmware.bin`, `manifest.json` y la imagen completa para instalar por USB).

Configuración inicial (una sola vez):
- `cardsisos-releases` debe ser **público** (el Cardputer descarga sin contraseña).
- Secreto `RELEASES_TOKEN` en este repositorio: token con permiso
  *Contents: Read and write* sobre `cardsisos-releases`.

## Estructura

```
src/
  main.cpp            Punto de entrada (sólo llama al kernel)
  core/
    Kernel.*          Arranque, bucle principal, eventos, doble buffer
    Settings.*        Configuración persistente (NVS)
    Clock.*           Hora y zona horaria America/Chihuahua
    Theme.h           Paleta Soluciones Saucedo y medidas
    Version.h         Versión y datos de la marca
    hal/              Capa de hardware (único código que conoce el modelo)
      Hal.*           Pantalla, audio, batería, microSD, sistema
      Input.*         Teclado físico -> KeyEvent (flechas, Inicio, Alt+Tab…)
      KeyEvent.h      Evento de teclado que reciben las apps
  audio/Synth.*       Sintetizador por tablas de onda y asignador de 8 voces
  ui/                 Widgets: Logo, Splash, Desktop, Taskbar, Toast, Icons, Text
  apps/
    App.h             Interfaz común: onOpen / onKey / onDraw / onTick / onClose
    AppRegistry.*     Catálogo de apps y carpetas (agregar una app = agregar una fila)
    Accordion/        Acordeón de botones
data/                 Assets para la microSD / LittleFS
tools/preview/        Renderizador de capturas en PC (usa el mismo código de UI)
docs/img/             Capturas
```

### Agregar una app

1. Crea `src/apps/MiApp/MiApp.h/.cpp` con una clase que herede de `App`.
2. Implementa `onKey()` y `onDraw()`.
3. Agrega una fila en `src/apps/AppRegistry.cpp`.

## Decisiones técnicas

- **Doble buffer**: un sprite de 240×135×16 bits (~64 KB de RAM interna) se dibuja
  completo y se envía a la pantalla de una vez. No hay parpadeo y sólo se
  redibuja cuando algo cambia.
- **Texto en español sin fuentes pesadas**: la fuente Font0 (6×8) trae CP437, que
  incluye á é í ó ú ñ ü ¿ ¡. `ui/Text.cpp` convierte de UTF-8 a CP437.
- **Logo e íconos con primitivas**: se dibujan con arcos y rectángulos; no ocupan
  flash como imágenes y escalan a cualquier tamaño.
- **Particiones**: `default_8MB.csv` (2 × 3.3 MB de app para OTA + 1.5 MB de datos).

## Capturas sin hardware

```bash
pio run                       # una vez, para descargar M5GFX
tools/preview/build.sh        # genera PNG en tools/preview/out/
```

---

© 2026 Soluciones Saucedo. Todos los derechos reservados.
