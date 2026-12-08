# Failsafe a výškový strop

Obě funkce běží bez ohledu na režim CH7. Řízený sestup a výškový strop
potřebují platný
[selfcheck](Kalibrace#selfcheck-vyrovnání-nulových-referencí) a dají se
v aplikaci vypnout. Základní stabilizace při ztrátě signálu platí vždy.

## Ztráta signálu

Když modul přestane dostávat platné rámce od přijímače, **vždy**
stabilizuje (od FW 1.2.0):

- kniply se nastaví na vlastní neutrály (střed s trimem z
  [kalibrace gimbalů](Kalibrace#kalibrace-gimbalů-krajní-polohy-a-neutrály))
  – nezáleží na tom, co pilot v okamžiku ztráty držel;
- zapne se stabilizace jako v režimu *Vyrovnání + směr* bez ohledu na
  přepínač režimu CH7 a Záchranu CH8; gainy se zvednou aspoň na 30 % (od FW 1.3.0, jde
  vypnout, jen s kalibrací akcelerometru);
- **motor se hned vypne**. Stav ARM se drží – po návratu signálu má
  pilot plyn hned.

Tohle nejde vypnout. Bez selfchecku se model vyrovnává podle kalibrace
akcelerometru. Na failsafe Matek převodníku se spoléhat nedá – modul
mu posílá rámce dál.

### Failsafe – řízený sestup

Volitelně (v aplikaci **Failsafe → Řízený sestup**, vyžaduje selfcheck)
modul navíc řídí let:

- **Motor je vypnutý** (od FW 1.3.0). FW 1.2.0 tu chybně nechával až
  40 % plynu po dobu až 10 s – model bez signálu nesmí letět dál (mezi
  lidi, do zástavby, nad letiště). Aktualizujte na 1.3.0.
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
měřená barometrem od místa ARM (od FW 1.4.0 se výška nuluje při každém
ARM; dřív od reference ze selfchecku, takže změna počasí posunula
strop o desítky metrů).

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
