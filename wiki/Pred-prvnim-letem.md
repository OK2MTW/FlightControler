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
- [ ] *Vyrovnání + směr* v ARM, model v ruce, bez vrtule: po otočení
      s modelem o 90° zůstane směrovka ve středu (od FW 1.8.0).
- [ ] Přepínač **ARM** (výchozí CH5): motor se roztočí jen po ARM
      s plynem na minimu; přepínač nahoře už při zapnutí motor
      neodjistí. V DISARM plyn nereaguje.
- [ ] Vypnutí vysílače → kniply na neutrály, stabilizace reaguje na
      náklon i v režimu *Vypnuto*, **motor se hned vypne**. S řízeným
      sestupem navíc směrovka vychýlí.
- [ ] Gesto „gimbaly na minimum“ zapne WiFi znovu.

## Na letišti před každým létáním

- [ ] Model vodorovně, plyn na minimu, kniply puštěné, DISARM,
      **selfcheck** (v aplikaci, od FW 1.4.0 už ne CH9). Telemetrie FM musí ukázat `DIS …` (např. `DIS STAB`), ne `NO SC`.
- [ ] Po prvních letech s novým modelem: **Auto Trim** (CH9) ve výšce –
      nejdřív bez motoru, u motorového modelu i v cestovním plynu
      (Netestováno, viz [Stabilizace a režimy](Stabilizace-a-rezimy#auto-trim-ch9-od-fw-140)).
- [ ] ARM až těsně před startem.
- [ ] Aplikace: spojení OK, IMU OK, baro OK, režim podle přepínače.
- [ ] Rychlá kontrola směru korekce (naklonit model).
- [ ] Přepínač **Nevypínat WiFi** vypnutý.
- [ ] První vzlet v režimu *Vypnuto*, stabilizaci zapínat až ve výšce.
- [ ] Před ARM nechat model aspoň 10 s v klidu – modul si dolaďuje
      nulu gyra (od FW 1.7.0).

**FW starší než 1.8.0 nepoužívat pro start v režimu Vyrovnání + směr:**
modul si pamatoval směr už z ruky a po hodu dal plnou směrovku.

**FW starší než 1.7.0 nepoužívat pro start se stabilizací vůbec:** při hodu
a rozletu bral zrychlení vpřed jako zvednutou příď a tlačil výškovku
dolů. Od 1.7.0 se při zrychlení a v zatáčce řídí gyrem (Netestováno
v letu).

## Co sledovat v prvních letech

- Kmitání po zapnutí stabilizace → snížit gain.
- Rušení senzorů od motoru na plný plyn (úhly „ujíždí“) → lepší vedení
  vodičů, uchycení senzoru.
- Chování failsafe a výškového stropu ověřovat opatrně, ve velké
  výšce a nad volným prostorem.

Výsledky prvních letů rádi uvítáme v issues na GitHubu.
