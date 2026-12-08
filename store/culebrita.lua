-- titulo: Culebrita
-- etiqueta: Culebrita
-- icono: juego
-- El clásico juego de la víbora. Flechas (; . , /) para moverte,
-- Enter para empezar de nuevo, Esc para salir.

local C = 6                         -- tamaño de cada cuadro
local COLS = gfx.w // C
local ROWS = (gfx.h - 10) // C
local OY = 10                       -- espacio para el marcador

local snake, dir, nextDir, food, score, best, alive, stepMs, last

local function place()
  while true do
    local f = {x = math.random(0, COLS - 1), y = math.random(0, ROWS - 1)}
    local ok = true
    for _, s in ipairs(snake) do if s.x == f.x and s.y == f.y then ok = false break end end
    if ok then return f end
  end
end

local function reset()
  snake = {{x = 6, y = 6}, {x = 5, y = 6}, {x = 4, y = 6}}
  dir, nextDir = {x = 1, y = 0}, {x = 1, y = 0}
  food = place()
  score, alive, stepMs, last = 0, true, 140, sys.millis()
end

function init()
  best = tonumber(data.load() or "0") or 0
  reset()
end

function key(k)
  if k == "esc" then sys.exit() return end
  if not alive then if k == "enter" then reset() end return end
  if k == "up" and dir.y == 0 then nextDir = {x = 0, y = -1}
  elseif k == "down" and dir.y == 0 then nextDir = {x = 0, y = 1}
  elseif k == "left" and dir.x == 0 then nextDir = {x = -1, y = 0}
  elseif k == "right" and dir.x == 0 then nextDir = {x = 1, y = 0} end
end

function tick(ms)
  if not alive or ms - last < stepMs then return false end
  last = ms
  dir = nextDir
  local h = {x = (snake[1].x + dir.x) % COLS, y = (snake[1].y + dir.y) % ROWS}
  for i = 1, #snake - 1 do
    if snake[i].x == h.x and snake[i].y == h.y then
      alive = false
      sys.beep(300, 250)
      if score > best then best = score data.save(tostring(best)) end
      return true
    end
  end
  table.insert(snake, 1, h)
  if h.x == food.x and h.y == food.y then
    score = score + 1
    stepMs = math.max(60, stepMs - 4)
    food = place()
    sys.beep(2400, 25)
  else
    table.remove(snake)
  end
  return true
end

function draw()
  gfx.clear(gfx.rgb(16, 20, 16))
  gfx.text("Puntos: " .. score, 4, 1, gfx.BLANCO)
  gfx.text("Récord: " .. best, gfx.w - 4, 1, gfx.GRIS, "r")
  gfx.line(0, OY - 1, gfx.w, OY - 1, gfx.GRIS_OSCURO)
  gfx.frrect(food.x * C + 1, OY + food.y * C + 1, C - 1, C - 1, 2, gfx.ROJO)
  for i, s in ipairs(snake) do
    local c = i == 1 and gfx.NARANJA or gfx.VERDE
    gfx.fill(s.x * C, OY + s.y * C, C - 1, C - 1, c)
  end
  if not alive then
    gfx.frrect(gfx.w // 2 - 60, gfx.h // 2 - 16, 120, 34, 6, gfx.PANEL)
    gfx.text("¡Perdiste!", gfx.w // 2, gfx.h // 2 - 11, gfx.NARANJA, "c")
    gfx.text("Enter: otra vez", gfx.w // 2, gfx.h // 2 + 3, gfx.BLANCO, "c")
  end
end
