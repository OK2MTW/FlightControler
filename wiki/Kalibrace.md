# Kalibrace

Všechny kalibrace jsou v záložce **Kalibrace**. Ukládají se odděleně od
ostatního nastavení a přežijí i aktualizaci firmware.

| Kalibrace | Kdy | Bez ní |
|---|---|---|
| Selfcheck | na letišti před létáním, model vodorovně | nefunguje failsafe ani výškový strop, stabilizace nezná vodorovnou polohu |
| Kalibrace gimbalů | jednou, po zapojení / změně vysílače | výstup se omezí na plný rozsah ±100 % |
| Akcelerometr (6 poloh) | jednou, s modulem zabudovaným v modelu | úhly jsou méně přesné, nejde záložka Orientace |
| Kompas | jednou, volitelně | kurz v telemetrii se neposílá (stabilizace kompas nepoužívá) |

<img src="img/kalibrace.png" alt="Kalibrace" width="260">

## Selfcheck (vyrovnání nulových referencí)

Uloží referenční vodorovnou polohu modelu, nulový drift gyra a nulovou
výšku pro výškový strop.

1. Postavte model **vodorovně** (v letové poloze) a nechte ho v klidu.
2. Plyn na minimum (−100).
3. Přepněte **CH9** nahoru, nebo v aplikaci *Spustit selfcheck ručně*.
4. ~5 s nehýbat. Když se plyn pohne z minima, selfcheck se přeruší.
5. ESC na GP4 s DShotem třikrát pípne, jinak výsledek ukáže LED
   a aplikace.

<img src="img/kalibrace-selfcheck-bezi.png" alt="Selfcheck běží" width="260">

## Kalibrace koncových výchylek gimbalů

Naučí modul skutečný rozsah každé páky vysílače. Korekce stabilizace
pak nikdy nepřekročí výchylku, kterou dáváte sami.

1. Plyn na minimum, *Spustit kalibraci gimbalů*.
2. Postupně pro Aileron L, Aileron R, Elevator, Rudder: vychylte **jen
   tu jednu** páku do obou krajních poloh, kolikrát chcete, a potvrďte
   *Uložit a další osa*.
3. Každá osa se ukládá hned. Model bez křidélek kroky Aileron přeskočí.

Během průvodce modul nic neposílá na serva ani ESC, takže pohyb plynové
páky při kalibraci směrovky nevadí.

<img src="img/kalibrace-gimbal.png" alt="Kalibrace gimbalů" width="260">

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

Zobrazená výška se nuluje při každém zapnutí. Tlačítko ji vynuluje
kdykoli ručně. Na výškový strop to nemá vliv, ten počítá od reference
ze selfchecku.

<img src="img/kalibrace-vyska.png" alt="Nulování výšky" width="260">
