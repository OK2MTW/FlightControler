-- FlightControler: stav stabilizátoru na displeji vysílače
-- Telemetry skript pro ČB rádia 128x64, EdgeTX 2.10+ (Lua 5.2 i 5.3).
-- Otestováno: RadioMaster Pocket ELRS, EdgeTX 2.10.5 (2026-12-07).
-- SD karta: /SCRIPTS/TELEMETRY/fcstat.lua, v modelu Telemetrie -> Obrazovky
-- -> typ Skript -> fcstat.
--
-- Zdroje dat:
--   FM    - text z modulu (CRSF 0x21): NO SC, ARM/DIS + MAN/STAB/HDG/RESCUE
--           (ARM/DISARM a režim podle mapování CH7 v modulu), od FW 1.4.0
--           i TRIM / TRIM OK / TRIM PART / TRIM ERR (Auto Trim), NO LINK,
--           FAILSAFE, ALT LIMIT, SELFCHECK. Režim při DISARM posílá FW 1.3.4+,
--           starší FW posílá jen "DISARM" (režim pak "?").
--   RxBt  - napětí baterie (z Mateku, jinak z děliče na GP0 modulu)
--   1RSS  - síla signálu přijímače [dBm], RQly - kvalita spojení [%]
-- Senzory musí být v modelu objevené (Telemetrie -> Objevit senzory).
--
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Texty režimů podle kódu z FM (pořadí poloh CH7 určuje modul)
-- Auto Trim (FW 1.4.0+, CH9): běh a 3 s po konci výsledek
local MODES = { MAN = "VYPNUTO", STAB = "VYROVNANI", HDG = "VYROVN+SMER",
  RESCUE = "ZACHRANA", TRIM = "AUTO TRIM", ["TRIM OK"] = "TRIM HOTOVO",
  ["TRIM PART"] = "TRIM CASTECNE", ["TRIM ERR"] = "TRIM CHYBA" }

local W = LCD_W
local ids = {}            -- id zdrojů (getFieldInfo), nil = zatím není
local NAMES = { "FM", "RxBt", "1RSS", "RQly" }
local nextLookup = 0

-- Najde id zdrojů; chybějící senzory zkouší znovu každé 2 s
-- (objeví se až po prvním příjmu telemetrie).
local function lookup()
  local now = getTime()
  if now < nextLookup then return end
  nextLookup = now + 200
  for i = 1, #NAMES do
    if ids[i] == nil then
      local fi = getFieldInfo(NAMES[i])
      if fi then ids[i] = fi.id end
    end
  end
end

local function val(i)
  if ids[i] == nil then return nil end
  return getValue(ids[i])
end

-- Rozloží FM na stav a režim: "ARM STAB" -> "ARM", "STAB"
local function splitFm(fm)
  local p = string.sub(fm, 1, 4)
  if p == "ARM " or p == "DIS " then
    return string.sub(fm, 1, 3), string.sub(fm, 5)
  end
  return fm, nil
end

-- Text režimu pro řádek "Rezim"; druhá hodnota = inverzně (Záchrana,
-- Auto Trim a jeho výsledek)
local function modeText(code, fm)
  if code then
    return MODES[code] or code, code == "RESCUE" or string.sub(code, 1, 4) == "TRIM"
  end
  if fm == "FAILSAFE" or fm == "NO LINK" or fm == "ALT LIMIT"
      or fm == "SELFCHECK" then
    return "--", false
  end
  return "?", false
end

local function init()
  nextLookup = 0
  lookup()
end

local function run(event)
  lookup()
  lcd.clear()

  local lq = val(4) or 0
  local telem = lq > 0

  -- 1) stav z modulu (velké písmo); ARM = inverzní pruh přes celou šířku
  local fm = val(1)
  if type(fm) ~= "string" or not telem then fm = nil end
  local st, code = nil, nil
  if fm then st, code = splitFm(fm) end
  if not telem then
    lcd.drawText(2, 1, "BEZ TELEM", DBLSIZE + BLINK)
  elseif ids[1] == nil then
    -- telemetrie jde, ale senzor FM v modelu chybí (není objevený)
    lcd.drawText(2, 1, "FM ?", DBLSIZE + BLINK)
    lcd.drawText(W - 1, 1, "Objevit", SMLSIZE + RIGHT)
    lcd.drawText(W - 1, 9, "senzory", SMLSIZE + RIGHT)
  elseif fm == nil then
    lcd.drawText(2, 1, "FM --", DBLSIZE)
  elseif st == "ARM" then
    lcd.drawFilledRectangle(0, 0, W, 18)
    lcd.drawText(3, 1, "ARM", DBLSIZE + INVERS)
    lcd.drawText(W - 2, 6, "MOTOR", SMLSIZE + INVERS + RIGHT)
  elseif fm == "FAILSAFE" or fm == "NO LINK" or fm == "ALT LIMIT" then
    lcd.drawText(2, 1, fm, DBLSIZE + BLINK)
  elseif st == "DIS" then
    lcd.drawText(2, 1, "DISARM", DBLSIZE)
  else
    lcd.drawText(2, 1, fm, DBLSIZE)
  end

  -- 2) režim stabilizace z modulu (FM)
  local mode, emerg = "--", false
  if fm then mode, emerg = modeText(code, fm) end
  lcd.drawText(0, 21, "Rezim", SMLSIZE)
  lcd.drawText(28, 20, mode, emerg and INVERS or 0)

  lcd.drawLine(0, 29, W - 1, 29, SOLID, FORCE)
  lcd.drawLine(62, 30, 62, LCD_H - 1, SOLID, FORCE)

  -- 3) baterie (levý sloupec)
  lcd.drawText(0, 32, "Baterie", SMLSIZE)
  local v = val(2)
  if telem and v and v > 0 then
    lcd.drawText(0, 42, string.format("%.1fV", v), MIDSIZE)
  else
    lcd.drawText(0, 42, "--.-V", MIDSIZE)
  end

  -- 4) signál přijímače (pravý sloupec): RSSI, LQ a pruh LQ
  local x = 66
  lcd.drawText(x, 32, "RSSI", SMLSIZE)
  lcd.drawText(x, 42, "LQ", SMLSIZE)
  local rssi = val(3)
  if telem and rssi and rssi ~= 0 then
    if rssi > 0 then rssi = -rssi end   -- EdgeTX/ELRS: dBm, vždy záporné
    lcd.drawText(W - 1, 31, rssi .. "dBm", RIGHT)
    lcd.drawText(W - 1, 41, lq .. "%", RIGHT + (lq < 50 and BLINK or 0))
  else
    lcd.drawText(W - 1, 31, "--", RIGHT)
    lcd.drawText(W - 1, 41, "--", RIGHT)
  end
  local bw = W - 1 - x
  lcd.drawRectangle(x, 52, bw, 9)
  if telem then
    local f = math.floor((bw - 2) * math.min(lq, 100) / 100)
    if f > 0 then lcd.drawFilledRectangle(x + 1, 53, f, 7) end
  end
end

return { init = init, run = run }
