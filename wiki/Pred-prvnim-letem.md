# Před prvním letem

Stabilizátor zatím **nelétal** – tento seznam je proto o to důležitější.
Všechno dělejte **bez vrtule**.

## Jednou po stavbě

- [ ] Senzor GY-86 pevně v modelu, vodiče I2C krátké a dál od motoru.
- [ ] V záložce **Monitor** reagují správné kanály na správné páky.
- [ ] Kalibrace gimbalů, 6bodová kalibrace akcelerometru.
- [ ] V záložce **Orientace** se destička naklání stejně jako model.
- [ ] Režim *Plná stabilizace*: **směr korekce** na všech plochách
      (návod v [Stabilizace a režimy](Stabilizace-a-rezimy#směr-korekce--zkontrolovat-před-letem)).
- [ ] Přepínač CH8 (nouzová stabilizace) dává tvrdou korekci správným
      směrem.
- [ ] Vypnutí vysílače → kniply na střed, stabilizace reaguje na
      náklon i v režimu *Vypnuto*. S řízeným sestupem: plyn se stáhne,
      motor se do 10 s vypne, směrovka vychýlí. Bez něj se motor
      vypne hned.
- [ ] Gesto „gimbaly na minimum“ zapne WiFi znovu.

## Na letišti před každým létáním

- [ ] Model vodorovně, plyn na minimu, **selfcheck** (CH9).
- [ ] Aplikace: spojení OK, IMU OK, baro OK, režim podle přepínače.
- [ ] Rychlá kontrola směru korekce (naklonit model).
- [ ] Přepínač **Nevypínat WiFi** vypnutý.
- [ ] První vzlet v režimu *Vypnuto*, stabilizaci zapínat až ve výšce.

## Co sledovat v prvních letech

- Kmitání po zapnutí stabilizace → snížit gain.
- Rušení senzorů od motoru na plný plyn (úhly „ujíždí“) → lepší vedení
  vodičů, uchycení senzoru.
- Chování failsafe a výškového stropu ověřovat opatrně, ve velké
  výšce a nad volným prostorem.

Výsledky prvních letů rádi uvítáme v issues na GitHubu.
