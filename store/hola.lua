-- titulo: Hola mundo
-- etiqueta: Hola
-- icono: app
-- Plantilla para crear tus propias apps. Copia este archivo, cámbialo y
-- ponlo en la carpeta /apps de la microSD (o súbelo a internet e
-- instálalo con Tienda › Enlace).

local x, y = gfx.w // 2, gfx.h // 2
local teclas = 0

function init()
  -- se llama una vez al abrir
end

function key(k, ch)
  -- k: "up" "down" "left" "right" "enter" "esc" "bs" "tab" o la letra
  if k == "esc" then sys.exit() return end
  if k == "up" then y = y - 4 elseif k == "down" then y = y + 4
  elseif k == "left" then x = x - 4 elseif k == "right" then x = x + 4 end
  teclas = teclas + 1
end

function tick(ms)
  -- ~20 veces por segundo; devuelve true para redibujar
  return false
end

function draw()
  gfx.clear()
  gfx.text("¡Hola desde Lua!", gfx.w // 2, 6, gfx.NARANJA, "c", 2)
  gfx.fcircle(x, y, 8, gfx.NARANJA)
  gfx.text("Flechas: mover  ·  Teclas: " .. teclas, gfx.w // 2, gfx.h - 10, gfx.GRIS, "c")
end
