# Failsafe a výškový strop

Obě funkce běží bez ohledu na režim CH7. Potřebují platný
[selfcheck](Kalibrace#selfcheck-vyrovnání-nulových-referencí) a dají se
v aplikaci vypnout.

## Failsafe – ztráta signálu

Když modul přestane dostávat platné rámce od přijímače:

- **Plyn:** nad 40 % se sníží na 40 %, nižší zůstane. Nejpozději po
  10 s se motor vypne.
- **Řízení:** cílový úhel −3° (příď mírně dolů) a směrovka 20 % →
  klouzavý sestup v kruzích.
- Trvá do obnovení signálu nebo přistání.

Když je failsafe vypnutý nebo chybí selfcheck, modul při ztrátě signálu
okamžitě vypne motor a serva nechá v poslední poloze. Na failsafe Matek
převodníku se spoléhat nedá – modul mu posílá rámce dál.

| Nastavení | Stav při failsafe |
|---|---|
| <img src="img/failsafe.png" alt="failsafe" width="260"> | <img src="img/stav-failsafe.png" alt="stav failsafe" width="260"> |

Modul pozná ztrátu signálu podle toho, že přestanou chodit rámce
(CRSF), nebo podle příznaku failsafe v rámci (SBUS). **Ověřte to na
zemi bez vrtule:** vypněte vysílač a v záložce Stav musí naskočit
failsafe (s platným selfcheckem) nebo „bez spojení“. Kdyby přijímač při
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
