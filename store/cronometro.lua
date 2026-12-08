-- titulo: Cronómetro
-- etiqueta: Cronómetro
-- icono: reloj
-- Enter: iniciar/pausar · V: vuelta · R: reiniciar · Esc: salir

local running, start, acc, laps = false, 0, 0, {}

local function elapsed()
  if running then return acc + (sys.millis() - start) end
  return acc
end

local function fmt(ms)
  local cs = (ms // 10) % 100
  local s = (ms // 1000) % 60
  local m = ms // 60000
  return string.format("%02d:%02d.%02d", m, s, cs)
end

function key(k, ch)
  if k == "esc" then sys.exit()
  elseif k == "enter" or k == " " then
    if running then acc = acc + sys.millis() - start running = false
    else start = sys.millis() running = true end
    sys.beep(2200, 20)
  elseif ch == "v" or ch == "V" then
    if running then table.insert(laps, 1, elapsed()) if #laps > 5 then table.remove(laps) end end
  elseif ch == "r" or ch == "R" then
    running, acc, laps = false, 0, {}
  end
end

function tick() return running end

function draw()
  gfx.clear()
  local t = fmt(elapsed())
  gfx.frrect(8, 8, gfx.w - 16, 40, 8, gfx.PANEL)
  gfx.text(t, gfx.w // 2, 16, running and gfx.NARANJA or gfx.BLANCO, "c", 3)
  for i, l in ipairs(laps) do
    gfx.text(string.format("Vuelta %d", #laps - i + 1), 16, 52 + i * 9, gfx.GRIS)
    gfx.text(fmt(l), gfx.w - 16, 52 + i * 9, gfx.BLANCO, "r")
  end
  gfx.text("Enter: " .. (running and "pausar" or "iniciar") .. "  V: vuelta  R: reiniciar",
           gfx.w // 2, gfx.h - 10, gfx.GRIS, "c")
end
