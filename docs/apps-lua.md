# Apps en Lua para CardSisOs

Las apps son archivos `.lua` (Lua 5.4) que viven en la carpeta `/apps` de la
microSD y aparecen en **Inicio › Mis apps**. Se instalan de tres formas:

1. **Tienda › Catálogo**: apps publicadas por Soluciones Saucedo.
2. **Tienda › Enlace**: escribe la dirección `https://…/mi-app.lua`.
3. Copiando el archivo a `/apps` de la microSD desde la PC.

## Datos para el menú

Las primeras líneas del archivo pueden decir cómo se muestra:

```lua
-- titulo: Mi juego
-- etiqueta: Juego        (máx. 9 letras, va bajo el ícono)
-- icono: juego           (juego, reloj, clima, red, musica, nota, calculadora, sensor, app)
```

## Funciones que el sistema llama

| Función | Cuándo |
|---|---|
| `init()` | Una vez, al abrir la app |
| `draw()` | Cuando hay que dibujar (después de cada tecla o si `tick` devuelve `true`) |
| `key(k, ch)` | Al presionar una tecla. `k` es `"up" "down" "left" "right" "enter" "esc" "bs" "del" "tab"` o la letra; `ch` es el carácter real (`;` en la flecha arriba, por ejemplo) |
| `tick(ms)` | ~20 veces por segundo. Devuelve `true` para redibujar |

Ctrl+W siempre cierra la app.

## Dibujo (`gfx`)

Las coordenadas empiezan en la esquina superior izquierda del área de la
ventana; `gfx.w` y `gfx.h` dan su tamaño (240 × ~94).

```lua
gfx.clear([color])                      gfx.pixel(x, y, color)
gfx.line(x1, y1, x2, y2, color)         gfx.rect(x, y, w, h, color)
gfx.fill(x, y, w, h, color)             gfx.rrect(x, y, w, h, radio, color)
gfx.frrect(x, y, w, h, radio, color)    gfx.circle(x, y, r, color)
gfx.fcircle(x, y, r, color)             gfx.tri(x1, y1, x2, y2, x3, y3, color)
gfx.ftri(x1, y1, x2, y2, x3, y3, color)
gfx.text(texto, x, y, color, [alineación "l" "c" "r"], [tamaño 1-4])
gfx.textw(texto, [tamaño])  → ancho en pixeles
gfx.rgb(r, g, b)            → color
```

Colores: `gfx.NEGRO BLANCO NARANJA GRIS GRIS_OSCURO ROJO VERDE AMARILLO AZUL
FONDO TEXTO PANEL` (también en inglés: `BLACK WHITE ORANGE …`).

## Sistema (`sys`), datos (`data`) e internet (`http`)

```lua
sys.millis()            sys.redraw()          sys.exit()
sys.beep(frecuencia, ms)                      sys.notify("mensaje")
sys.battery() → 0..100  sys.wifi() → true/false  sys.time() → "14:05"
data.save(texto)        data.load() → texto o nil   (un archivo por app, máx. 16 KB)
http.get(url) → cuerpo  o  nil, error         (máx. 12 KB; bloquea mientras descarga)
```

Por seguridad no hay acceso a `io`, `os`, `require` ni a otros archivos. Cada
app tiene hasta 96 KB de memoria y cada llamada puede tardar hasta 0.4 s; si
se pasa, la app se detiene y muestra el error.

Ejemplo completo: `store/hola.lua`.
