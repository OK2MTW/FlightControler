# Kalibrace

Všechny kalibrace jsou v záložce **Kalibrace**. Ukládají se odděleně od
ostatního nastavení a přežijí i aktualizaci firmware.

| Kalibrace | Kdy | Bez ní |
|---|---|---|
| Selfcheck | na letišti před létáním, model vodorovně | **nejde ARM**, nefunguje failsafe ani výškový strop, stabilizace nezná vodorovnou polohu |
| Kalibrace gimbalů | jednou, po zapojení / změně vysílače (po změně trimu stačí [Uložit středy](#středy-neutrály)) | **nejde ARM** (chybí neutrály), výstup se omezí na plný rozsah ±100 % |
| Akcelerometr (6 poloh) | jednou, s modulem zabudovaným v modelu | **nejde ARM**, úhly jsou méně přesné, nejde záložka Orientace |
| Kompas | jednou, volitelně | kurz v telemetrii se neposílá (stabilizace kompas nepoužívá) |

Dokud něco z toho chybí, telemetrie FM ukazuje `NO SC`, LED pomalu
bliká modře a v záložce Stav je v bloku *Motor* napsané, co chybí.

Po aktualizaci z FW 1.2.x na 1.3.x kalibrace zůstane, chybí jen
neutrály: projděte znovu kalibraci gimbalů a pak selfcheck.

<img src="img/kalibrace.png" alt="Kalibrace" width="260">

## Selfcheck (vyrovnání nulových referencí)

Uloží referenční vodorovnou polohu modelu, nulový drift gyra a nulovou
výšku pro výškový strop. Zároveň zkontroluje, že puštěné kniply sedí
s neutrály z kalibrace gimbalů (±5 %).

1. Postavte model **vodorovně** (v letové poloze) a nechte ho v klidu.
2. Plyn na minimum (−100), přepínač ARM dole (DISARM), kniply puštěné.
3. V aplikaci klepněte na *Spustit selfcheck*. Od FW 1.4.0 se selfcheck
   spouští jen z aplikace, CH9 je [Auto Trim](Stabilizace-a-rezimy#auto-trim-ch9-od-fw-140).
4. ~5 s nehýbat. Když se plyn pohne z minima nebo se pohne knipl,
   selfcheck se přeruší a aplikace napíše proč. Když nesedí neutrál
   (třeba po změně trimu), kalibrujte znovu gimbaly.
5. ESC na GP4 s DShotem třikrát pípne, jinak výsledek ukáže LED
   a aplikace.

<img src="img/kalibrace-selfcheck-bezi.png" alt="Selfcheck běží" width="260">

## Kalibrace gimbalů (krajní polohy a neutrály)

Naučí modul skutečný rozsah každé páky vysílače a její **neutrál**
(střed včetně trimu). Korekce stabilizace pak nikdy nepřekročí
výchylku, kterou dáváte sami, a při ztrátě signálu jdou kormidla na
vaše neutrály, ne na matematický střed.

1. DISARM, plyn na minimum, *Spustit kalibraci gimbalů*.
2. Postupně pro Aileron L, Aileron R, Elevator, Rudder: vychylte **jen
   tu jednu** páku do obou krajních poloh, kolikrát chcete, pak ji
   **pusťte** a potvrďte *Uložit a další osa*. Poloha v okamžiku
   potvrzení je neutrál (aplikace ji ukazuje v řádku *Teď*).
3. Každá osa se ukládá hned. Model bez křidélek kroky Aileron přeskočí.
   Když páka nebyla vychýlená do krajů nebo nebyla puštěná, osa se
   neuloží a průvodce na ní zůstane.
4. Po poslední ose jsou středy uložené i ověřené (od FW 1.3.2), samostatné
   *Uložit středy* už není potřeba. Selfcheck musí být hotový, jinak
   nejde ARM.

Během průvodce modul nic neposílá na serva ani ESC, takže pohyb plynové
páky při kalibraci směrovky nevadí.

<img src="img/kalibrace-gimbal.png" alt="Kalibrace gimbalů" width="260">

## Středy (neutrály)

**Netestováno** na HW. Když se změní jen trim, není potřeba celá
kalibrace gimbalů. V bloku **Středy (neutrály)** je živě vidět, o kolik
se puštěné kniply liší od uložených středů (zelená do ±5 %).

- **Ověřit středy** – porovná puštěné kniply s uloženými středy. Když
  sedí, jde ARM (je-li hotový selfcheck), jinak aplikace napíše, která
  osa nesedí.
- **Uložit středy** – uloží současné polohy puštěných kniplů jako nové
  středy (krajní polohy zůstanou) a rovnou je bere jako ověřené.

Obojí jen v DISARM, se signálem z vysílače a plynem na minimu.

<img src="img/kalibrace-stredy.png" alt="Středy (neutrály)" width="260">

## 6bodová kalibrace akcelerometru

Kalibruje se **celý model** se zabudovaným modulem. Průvodce ukazuje
obrázek letadla v 6 polohách: vodorovně, na zádech, příď nahoru, příď
dolů, levé křídlo nahoru, pravé křídlo nahoru.

1. *Spustit kalibraci* a položte model do polohy z obrázku.
2. Zelený pruh *Poloha odpovídá* = můžete měřit. Model musí být v klidu.
3. *Změřit tuto polohu (2 s)*. Opakujte pro všech 6 poloh.
4. Modul spočítá výsledek a zkontroluje ho. Špatná kalibrace se neuloží,
   platí ta předchozí.

Na natočení modulu v modelu nezáleží – modul pozná, která osa míří
svisle. Měření se odmítne, když se model hýbe, je moc nakloněný nebo
neodpovídá poloze z obrázku.

| Začátek | Krok 3 – příď nahoru |
|---|---|
| <img src="img/kalibrace-accel-start.png" alt="kalibrace accel start" width="260"> | <img src="img/kalibrace-accel-krok3.png" alt="kalibrace accel krok3" width="260"> |

## Kompas

Kompas je **jen informace** do telemetrie (kurz). Stabilizace ho
nepoužívá, je citlivý na rušení od motoru.

1. *Spustit kalibraci* a ~20 s otáčejte modelem ve všech směrech
   (osmička).
2. Když se neotočí dost, kalibrace se neuloží.
3. Směr kompasu vůči senzoru zkontrolujte v záložce Orientace.

<img src="img/kalibrace-kompas.png" alt="Kalibrace kompasu" width="260">

## Nulování výšky

Výška se nuluje při zapnutí, při každém **ARM** a při selfchecku
(od FW 1.4.0) – je to výška nad místem ARM, podle ní pracuje výškový
strop i Auto Trim. Tlačítko ji vynuluje kdykoli ručně. Dřív se po
zapnutí brala nula ze selfchecku a výška pak kvůli změně počasí
ukazovala i desítky metrů na zemi.

Pod místem ARM (svah, kopec) je výška záporná. Ztrátu signálu,
Záchranu ani failsafe to neovlivní, výškový strop hlídá jen výšku
nad maximem. Pozor: ARM ve vzduchu (po DISARM za letu) výšku vynuluje
v té výšce.

<img src="img/kalibrace-vyska.png" alt="Nulování výšky" width="260">
