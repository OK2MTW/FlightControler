# Před prvním letem

Stabilizátor zatím **nelétal** – tento seznam je proto o to důležitější.
Všechno dělejte **bez vrtule**.

## Jednou po stavbě

- [ ] Senzor GY-86 pevně v modelu, vodiče I2C krátké a dál od motoru.
- [ ] V záložce **Monitor** reagují správné kanály na správné páky.
- [ ] Kalibrace gimbalů (s neutrály), 6bodová kalibrace akcelerometru,
      selfcheck.
- [ ] V záložce **Orientace** se destička naklání stejně jako model.
- [ ] S přepínačem CH8 (Záchrana) nahoře: **směr korekce** na všech
      plochách (návod v [Stabilizace a režimy](Stabilizace-a-rezimy#směr-korekce--zkontrolovat-před-letem)).
- [ ] Záchrana (CH8) v ARM s plynem nahoře: model nakloněný → **motor
      vypnutý**; model vodorovně v klidu → po 1 s motor jen do 40 %
      výkonu (Monitor → *Stabilizace živě*). Kniply nemají vliv; po
      přepnutí zpět řízení i plyn fungují.
- [ ] Režim *Vyrovnání*: s puštěnými kniply srovnává náklon, s plně
      vychýleným kniplem křidélek stabilizace nezasahuje (Monitor →
      *Stabilizace živě*).
- [ ] Přepínač **ARM** (výchozí CH5): motor se roztočí jen po ARM
      s plynem na minimu; přepínač nahoře už při zapnutí motor
      neodjistí. V DISARM plyn nereaguje.
- [ ] Vypnutí vysílače → kniply na neutrály, stabilizace reaguje na
      náklon i v režimu *Vypnuto*, **motor se hned vypne**. S řízeným
      sestupem navíc směrovka vychýlí.
- [ ] Gesto „gimbaly na minimum“ zapne WiFi znovu.

## Na letišti před každým létáním

- [ ] Model vodorovně, plyn na minimu, kniply puštěné, DISARM,
      **selfcheck** (CH9). Telemetrie FM musí ukázat `DIS …` (např. `DIS STAB`), ne `NO SC`.
- [ ] ARM až těsně před startem.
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
