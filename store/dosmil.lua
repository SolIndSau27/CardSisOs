-- titulo: 2048
-- etiqueta: 2048
-- icono: juego
-- Junta fichas iguales hasta llegar a 2048. Flechas para deslizar,
-- Enter para reiniciar.

local N = 4
local board, score, best, over

local COLORS = {
  [2] = {238, 228, 218}, [4] = {237, 224, 200}, [8] = {242, 177, 121},
  [16] = {245, 149, 99}, [32] = {246, 124, 95}, [64] = {246, 94, 59},
  [128] = {237, 207, 114}, [256] = {237, 204, 97}, [512] = {237, 200, 80},
  [1024] = {237, 197, 63}, [2048] = {242, 107, 29},
}

local function spawn()
  local free = {}
  for r = 1, N do for c = 1, N do if board[r][c] == 0 then free[#free + 1] = {r, c} end end end
  if #free == 0 then return end
  local p = free[math.random(#free)]
  board[p[1]][p[2]] = math.random() < 0.9 and 2 or 4
end

local function reset()
  board = {}
  for r = 1, N do board[r] = {0, 0, 0, 0} end
  score, over = 0, false
  spawn() spawn()
end

-- Desliza una fila hacia la izquierda; devuelve la fila nueva y si cambió.
local function slide(row)
  local out, merged, moved = {}, {}, false
  for _, v in ipairs(row) do
    if v ~= 0 then
      if #out > 0 and out[#out] == v and not merged[#out] then
        out[#out] = v * 2
        merged[#out] = true
        score = score + v * 2
      else
        out[#out + 1] = v
      end
    end
  end
  while #out < N do out[#out + 1] = 0 end
  for i = 1, N do if out[i] ~= row[i] then moved = true end end
  return out, moved
end

local function get(r, c, d)
  if d == "left" then return board[r][c]
  elseif d == "right" then return board[r][N + 1 - c]
  elseif d == "up" then return board[c][r]
  else return board[N + 1 - c][r] end
end

local function set(r, c, d, v)
  if d == "left" then board[r][c] = v
  elseif d == "right" then board[r][N + 1 - c] = v
  elseif d == "up" then board[c][r] = v
  else board[N + 1 - c][r] = v end
end

local function canMove()
  for r = 1, N do for c = 1, N do
    local v = board[r][c]
    if v == 0 then return true end
    if c < N and board[r][c + 1] == v then return true end
    if r < N and board[r + 1][c] == v then return true end
  end end
  return false
end

local function move(d)
  local any = false
  for r = 1, N do
    local row = {}
    for c = 1, N do row[c] = get(r, c, d) end
    local nr, moved = slide(row)
    if moved then any = true end
    for c = 1, N do set(r, c, d, nr[c]) end
  end
  if any then
    spawn()
    sys.beep(1800, 15)
    if score > best then best = score data.save(tostring(best)) end
    if not canMove() then over = true sys.beep(300, 300) end
  end
end

function init()
  best = tonumber(data.load() or "0") or 0
  reset()
end

function key(k)
  if k == "esc" then sys.exit() return end
  if k == "enter" then reset() return end
  if over then return end
  if k == "up" or k == "down" or k == "left" or k == "right" then move(k) end
end

function draw()
  gfx.clear(gfx.rgb(30, 28, 26))
  local S, G = 23, 2
  local size = N * S + (N + 1) * G
  local ox, oy = 8, (gfx.h - size) // 2
  gfx.frrect(ox, oy, size, size, 4, gfx.rgb(70, 64, 58))
  for r = 1, N do for c = 1, N do
    local v = board[r][c]
    local x, y = ox + G + (c - 1) * (S + G), oy + G + (r - 1) * (S + G)
    local col = COLORS[v] or {60, 58, 50}
    if v == 0 then col = {90, 84, 76} end
    gfx.frrect(x, y, S, S, 3, gfx.rgb(col[1], col[2], col[3]))
    if v > 0 then
      local t = tostring(v)
      gfx.text(t, x + S // 2, y + 8, v <= 4 and gfx.rgb(110, 100, 90) or gfx.BLANCO, "c")
    end
  end end
  local px = ox + size + 12
  gfx.text("2048", px, oy, gfx.NARANJA, "l", 2)
  gfx.text("Puntos", px, oy + 22, gfx.GRIS)
  gfx.text(tostring(score), px, oy + 32, gfx.BLANCO)
  gfx.text("Récord", px, oy + 46, gfx.GRIS)
  gfx.text(tostring(best), px, oy + 56, gfx.BLANCO)
  gfx.text("Enter: nuevo", px, oy + 74, gfx.GRIS)
  if over then
    gfx.frrect(ox + 8, oy + size // 2 - 12, size - 16, 24, 5, gfx.PANEL)
    gfx.text("Fin del juego", ox + size // 2, oy + size // 2 - 4, gfx.NARANJA, "c")
  end
end
