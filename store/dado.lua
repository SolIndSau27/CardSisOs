-- titulo: Dados
-- etiqueta: Dados
-- icono: juego
-- Enter: lanzar · , / (izq. der.): cuántos dados (1 a 3) · Esc: salir

local count, values, rolling, rollEnd = 2, {1, 1, 1}, false, 0

local PIPS = {
  {{2, 2}}, {{1, 1}, {3, 3}}, {{1, 1}, {2, 2}, {3, 3}},
  {{1, 1}, {1, 3}, {3, 1}, {3, 3}}, {{1, 1}, {1, 3}, {2, 2}, {3, 1}, {3, 3}},
  {{1, 1}, {1, 2}, {1, 3}, {3, 1}, {3, 2}, {3, 3}},
}

function key(k)
  if k == "esc" then sys.exit()
  elseif k == "left" then count = math.max(1, count - 1)
  elseif k == "right" then count = math.min(3, count + 1)
  elseif k == "enter" or k == " " then rolling = true rollEnd = sys.millis() + 700 end
end

function tick(ms)
  if not rolling then return false end
  for i = 1, 3 do values[i] = math.random(1, 6) end
  if ms >= rollEnd then rolling = false sys.beep(1500, 40) end
  sys.beep(800 + math.random(400), 5)
  return true
end

local function die(x, y, v)
  local S = 44
  gfx.frrect(x + 2, y + 3, S, S, 8, gfx.NEGRO)
  gfx.frrect(x, y, S, S, 8, gfx.BLANCO)
  for _, p in ipairs(PIPS[v]) do
    gfx.fcircle(x + p[2] * 11, y + p[1] * 11, 4, v == 1 and gfx.ROJO or gfx.NEGRO)
  end
end

function draw()
  gfx.clear(gfx.rgb(20, 90, 50))
  local total, S, G = 0, 44, 14
  local w = count * S + (count - 1) * G
  local x0 = (gfx.w - w) // 2
  for i = 1, count do
    die(x0 + (i - 1) * (S + G), 18, values[i])
    total = total + values[i]
  end
  if not rolling then
    gfx.text("Total: " .. total, gfx.w // 2, 72, gfx.BLANCO, "c", 2)
  end
  gfx.text("Enter: lanzar   , /: dados (" .. count .. ")", gfx.w // 2, gfx.h - 10, gfx.rgb(200, 230, 200), "c")
end
