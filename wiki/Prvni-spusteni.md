# První spuštění

## 1. Nahrání firmware do modulu

Nový modul je prázdný, první nahrání jde jen přes USB:

- **Ze zdrojáků:** podle [Vlastní build a vývoj](Vlastni-build-a-vyvoj)
  (`tools\setup.ps1`, `tools\gen_certs.ps1`, `tools\build.ps1 -Upload`).
- Další verze už jdou přes WiFi, viz [Aktualizace firmware](Aktualizace-firmware).

Modul se do nahrávacího režimu přepne sám. Jen když po startu hned
spadne a USB port zmizí: podržet **BOOT**, připojit USB, pustit.

## 2. Připojení k WiFi modulu

Modul po zapnutí vytvoří vlastní WiFi síť, žádný router není potřeba.

| | |
|---|---|
| Síť | `FlightStabilizer-XXXX` (XXXX je jiné u každého kusu) |
| Heslo | `stabilizer123` |
| Adresa | **<https://192.168.4.1>** (záložní <http://192.168.4.1>) |

Telefon může hlásit „síť bez internetu“ – zvolte **zůstat připojen**.

WiFi se z bezpečnosti sama vypne 5 minut po poslední aktivitě v aplikaci
nebo když plyn překročí 15 %. Znovu se zapne restartem modulu nebo
**gestem gimbaly na minimum**: plyn, křidélka, výškovka i směrovka
současně do krajní polohy na minimum.

## 3. Certifikát pro HTTPS (jednou na zařízení)

Aby se dala aplikace nainstalovat a stahovat firmware, musí stránka běžet
přes HTTPS bez varování. Modul používá vlastní certifikační autoritu,
omezenou jen na adresu `192.168.4.1` – nedá se s ní podvrhnout žádný jiný
web.

1. Otevřete <http://192.168.4.1>, záložka **FC Info** → *Zabezpečené
   připojení* → **Stáhnout certifikát CA**.
2. Nainstalujte ho podle návodu pro svůj systém (je rozbalitelný přímo
   v aplikaci).
3. Otevřete <https://192.168.4.1> – zámek bez varování.

<img src="img/fcinfo-https.png" alt="Návod na certifikát v aplikaci" width="260">

## 4. Aplikace v telefonu

Web UI se dá nainstalovat jako aplikace s ikonou na ploše. Otevře se
i bez modulu a po připojení k WiFi modulu se sama spojí.

Android (Chrome):

1. HTTPS musí fungovat bez varování (krok 3).
2. **Dočasně vypněte mobilní data.** WiFi modulu nemá internet a Android
   by jinak posílal provoz přes mobilní síť – instalace pak selže.
3. FC Info → *Aplikace v telefonu* → **Instalovat aplikaci** (nebo menu
   ⋮ → Instalovat aplikaci).
4. Mobilní data zase zapněte.

<img src="img/fcinfo-aplikace.png" alt="Instalace aplikace" width="260">

## 5. Co dál

1. [Konfigurace](Prehled-aplikace#konfigurace) – protokol přijímače,
   výstup, mapování kanálů.
2. [Kalibrace](Kalibrace) – bez selfchecku nefunguje failsafe ani
   výškový strop a stabilizace nezná vodorovnou polohu modelu.
3. [Stabilizace a režimy](Stabilizace-a-rezimy).
