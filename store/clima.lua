-- titulo: Clima
-- etiqueta: Clima
-- icono: clima
-- Clima actual en Chihuahua (Open-Meteo, sin cuenta). Enter: actualizar.
-- Cambia LAT y LON por las de tu ciudad.

local LAT, LON, CIUDAD = 28.63, -106.08, "Chihuahua"
local info, err, updated

local CODES = {
  [0] = "Despejado", [1] = "Casi despejado", [2] = "Parcialmente nublado", [3] = "Nublado",
  [45] = "Niebla", [48] = "Niebla", [51] = "Llovizna", [53] = "Llovizna", [55] = "Llovizna",
  [61] = "Lluvia ligera", [63] = "Lluvia", [65] = "Lluvia fuerte", [71] = "Nieve", [73] = "Nieve",
  [75] = "Nieve fuerte", [80] = "Chubascos", [81] = "Chubascos", [82] = "Chubascos fuertes",
  [95] = "Tormenta", [96] = "Tormenta con granizo", [99] = "Tormenta con granizo",
}

local function num(body, keyName)
  return tonumber(body:match('"' .. keyName .. '":%s*(-?[%d%.]+)'))
end

local function refresh()
  if not sys.wifi() then err = "Sin WiFi" return end
  local url = string.format("https://api.open-meteo.com/v1/forecast?latitude=%.2f&longitude=%.2f" ..
    "&current=temperature_2m,relative_humidity_2m,apparent_temperature,weather_code,wind_speed_10m" ..
    "&daily=temperature_2m_max,temperature_2m_min&timezone=auto&forecast_days=1", LAT, LON)
  local body, e = http.get(url)
  if not body then err = e return end
  local cur = body:match('"current":%s*(%b{})') or ""
  info = {
    t = num(cur, "temperature_2m"), st = num(cur, "apparent_temperature"),
    h = num(cur, "relative_humidity_2m"), w = num(cur, "wind_speed_10m"),
    code = num(cur, "weather_code"),
    max = tonumber(body:match('"temperature_2m_max":%s*%[%s*(-?[%d%.]+)')),
    min = tonumber(body:match('"temperature_2m_min":%s*%[%s*(-?[%d%.]+)')),
  }
  err, updated = nil, sys.time()
end

function init() refresh() end

function key(k)
  if k == "esc" then sys.exit() elseif k == "enter" then refresh() end
end

local function sun(x, y)
  gfx.fcircle(x, y, 12, gfx.AMARILLO)
end

local function cloud(x, y)
  gfx.fcircle(x - 8, y + 4, 8, gfx.BLANCO)
  gfx.fcircle(x + 2, y, 10, gfx.BLANCO)
  gfx.fcircle(x + 12, y + 5, 7, gfx.BLANCO)
  gfx.fill(x - 8, y + 5, 20, 7, gfx.BLANCO)
end

function draw()
  gfx.clear(gfx.rgb(24, 52, 96))
  gfx.text(CIUDAD, 8, 6, gfx.BLANCO, "l", 2)
  if err then
    gfx.text("No se pudo obtener el clima:", 8, 34, gfx.AMARILLO)
    gfx.text(err, 8, 46, gfx.BLANCO)
    gfx.text("Enter: reintentar", 8, gfx.h - 12, gfx.GRIS)
    return
  end
  if not info or not info.t then gfx.text("Cargando…", 8, 34, gfx.BLANCO) return end
  local c = info.code or 0
  if c <= 1 then sun(gfx.w - 34, 34)
  elseif c <= 3 then sun(gfx.w - 28, 28) cloud(gfx.w - 38, 38)
  else cloud(gfx.w - 34, 32) for i = 0, 3 do gfx.line(gfx.w - 46 + i * 7, 48, gfx.w - 49 + i * 7, 56, gfx.AZUL) end end
  gfx.text(string.format("%.0f°", info.t), 8, 26, gfx.BLANCO, "l", 4)
  gfx.text(CODES[c] or ("Código " .. c), 8, 60, gfx.rgb(200, 220, 255))
  gfx.text(string.format("Sensación %.0f°  Humedad %d%%", info.st or 0, info.h or 0), 8, 72, gfx.GRIS)
  gfx.text(string.format("Viento %.0f km/h  Máx %.0f°  Mín %.0f°", info.w or 0, info.max or 0, info.min or 0), 8, 82, gfx.GRIS)
  gfx.text("Actualizado " .. (updated or "") .. "  ·  Enter: actualizar", 8, gfx.h - 11, gfx.rgb(140, 160, 200))
end
