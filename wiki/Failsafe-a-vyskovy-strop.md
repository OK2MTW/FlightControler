# Failsafe a výškový strop

Obě funkce běží bez ohledu na režim CH7. Řízený sestup a výškový strop
potřebují platný
[selfcheck](Kalibrace#selfcheck-vyrovnání-nulových-referencí) a dají se
v aplikaci vypnout. Základní stabilizace při ztrátě signálu platí vždy.

## Ztráta signálu

Když modul přestane dostávat platné rámce od přijímače, **vždy**
stabilizuje (od FW 1.2.0):

- kniply se nastaví na střed – nezáleží na tom, co pilot v okamžiku
  ztráty držel;
- zapne se plná stabilizace bez ohledu na přepínač režimu CH7 a nouzové
  stabilizace CH8 (platí běžné gainy);
- motor se hned vypne.

Tohle nejde vypnout. Bez selfchecku se model vyrovnává podle kalibrace
akcelerometru. Na failsafe Matek převodníku se spoléhat nedá – modul
mu posílá rámce dál.

### Failsafe – řízený sestup

Volitelně (v aplikaci **Failsafe → Řízený sestup**, vyžaduje selfcheck)
modul navíc řídí let:

- **Plyn:** nad 40 % se sníží na 40 %, nižší zůstane. Nejpozději po
  10 s se motor vypne.
- **Řízení:** cílový úhel −3° (příď mírně dolů) a směrovka 20 % →
  klouzavý sestup v kruzích.
- Trvá do obnovení signálu.

| Nastavení | Bez signálu – stabilizace | Řízený sestup |
|---|---|---|
| <img src="img/failsafe.png" alt="failsafe" width="260"> | <img src="img/stav-bez-signalu.png" alt="stav bez signalu" width="260"> | <img src="img/stav-failsafe.png" alt="stav failsafe" width="260"> |

### Detekce dosednutí

**Netestováno.** Zatím jen hlásí v aplikaci (Failsafe → Detekce
dosednutí, Stav → „Dosednuto“), nic neovládá. Při ztrátě signálu modul
sleduje, jestli je model v klidu (gyro, akcelerometr, poloha, výška se
nemění) a jestli má „důkaz země“: stabilizace koriguje a poloha se
nemění, před klidem byl náraz, nebo se model při řízeném sestupu
přestal točit. Bez důkazu stačí až 30 s klidu – větroň dokáže ve větru
skoro viset. Po ověření v letu se doplní akce (serva na střed, motor
zamčený, dokud pilot po návratu signálu nestáhne plyn).

Modul pozná ztrátu signálu podle toho, že přestanou chodit rámce
(CRSF), nebo podle příznaku failsafe v rámci (SBUS). **Ověřte to na
zemi bez vrtule:** vypněte vysílač a v záložce Stav musí naskočit
„Failsafe – sestup“ (s platným selfcheckem a zapnutým řízeným
sestupem) nebo „Bez signálu – stabilizace“. Kdyby přijímač při
ztrátě dál posílal nastavené hodnoty kanálů bez příznaku, modul by
ztrátu nepoznal – pak změňte nastavení failsafe přijímače.

## Výškový strop (geofence)

Maximální výška od místa startu (výchozí 200 m, rozsah 0–600 m),
měřená barometrem od reference ze selfchecku.

- **Měkký strop:** nad maximem modul sklápí příď dolů úměrně překročení
  a nedovolí dál stoupat – ani pilotovi, ani mírné termice.
- **Razantní sestup:** když model stoupá rychleji než 5 m/s a je nad
  stropem (silná termika), modul vypne motor a klesá v kruzích tak
  strmě, aby byl pod stropem do 10 s (max. 45°). Pod stropem vrátí
  řízení pilotovi.

| Nastavení | Stav při aktivním stropu |
|---|---|
| <img src="img/rizeni-vysky.png" alt="rizeni vysky" width="260"> | <img src="img/rizeni-vysky-aktivni.png" alt="rizeni vysky aktivni" width="260"> |

Poloměr kroužení (~40 m) je jen orientační – bez GPS ho modul neumí
změřit, záleží na rychlosti a modelu. Ověřte ho v letu.
