-- FlightControler: stav stabilizátoru na displeji vysílače
-- Telemetry skript pro ČB rádia 128x64, EdgeTX 2.10+ (Lua 5.2 i 5.3).
-- Otestováno: RadioMaster Pocket ELRS, EdgeTX 2.10.5 (2026-12-07).
-- SD karta: /SCRIPTS/TELEMETRY/fcstat.lua, v modelu Telemetrie -> Obrazovky
-- -> typ Skript -> fcstat.
--
-- Zdroje dat:
--   FM    - text z modulu (CRSF 0x21): NO SC, DISARM, ARM MAN/STAB/A+B,
--           NO LINK, FAILSAFE, ALT LIMIT, SELFCHECK
--   RxBt  - napětí baterie (z Mateku, jinak z děliče na GP0 modulu)
--   1RSS  - síla signálu přijímače [dBm], RQly - kvalita spojení [%]
--   CH7/CH8 - režim stabilizace podle přepínačů vysílače (jako v modulu)
-- Senzory musí být v modelu objevené (Telemetrie -> Objevit senzory).
--
-- SPDX-License-Identifier: GPL-3.0-or-later

-- Nastavení (musí odpovídat Konfiguraci modulu)
local CH_MODE = "ch7"   -- přepínač režimu (3 polohy)
local CH_EMERG = "ch8"  -- nouzová stabilizace (2 polohy)
-- režim pro polohu CH7 dole / uprostřed / nahoře (výchozí v modulu)
local MODE_LOW = "VYPNUTO"
local MODE_MID = "PLNA STAB"
local MODE_HIGH = "VYSKA+NAKLON"

local W = LCD_W
local ids = {}            -- id zdrojů (getFieldInfo), nil = zatím není
local NAMES = { "FM", "RxBt", "1RSS", "RQly", CH_MODE, CH_EMERG }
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

local function modeText()
  local e = val(6)
  if e and e > 0 then return "NOUZOVA STAB", true end
  local m = val(5)
  if m == nil then return "?", false end
  if m < -340 then return MODE_LOW, false end
  if m > 340 then return MODE_HIGH, false end
  return MODE_MID, false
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
  if not telem then
    lcd.drawText(2, 1, "BEZ TELEM", DBLSIZE + BLINK)
  elseif ids[1] == nil then
    -- telemetrie jde, ale senzor FM v modelu chybí (není objevený)
    lcd.drawText(2, 1, "FM ?", DBLSIZE + BLINK)
    lcd.drawText(W - 1, 1, "Objevit", SMLSIZE + RIGHT)
    lcd.drawText(W - 1, 9, "senzory", SMLSIZE + RIGHT)
  elseif fm == nil then
    lcd.drawText(2, 1, "FM --", DBLSIZE)
  elseif string.sub(fm, 1, 4) == "ARM " or fm == "ARM" then
    lcd.drawFilledRectangle(0, 0, W, 18)
    lcd.drawText(3, 1, "ARM", DBLSIZE + INVERS)
    lcd.drawText(W - 2, 6, "MOTOR", SMLSIZE + INVERS + RIGHT)
  elseif fm == "FAILSAFE" or fm == "NO LINK" or fm == "ALT LIMIT" then
    lcd.drawText(2, 1, fm, DBLSIZE + BLINK)
  else
    lcd.drawText(2, 1, fm, DBLSIZE)
  end

  -- 2) režim stabilizace z přepínačů
  local mode, emerg = modeText()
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
