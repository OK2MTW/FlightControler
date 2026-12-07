# Stabilizace a režimy

## Režimy z vysílače

| Kanál | Funkce |
|---|---|
| **CH7** (3 polohy) | režim letu – výchozí: −100 *Vypnuto*, 0 *Plná stabilizace*, +100 *Výška a náklon* (lze přeřadit v Konfiguraci) |
| **CH8** (2 polohy) | **nouzová stabilizace** – nahoře přebije CH7 nejtvrdší stabilizací, např. záchrana z vývrtky |
| **CH9** (2 polohy) | spuštění selfchecku (jen s plynem na minimu) |

| Režim | Křidélka + výškovka | Směrovka |
|---|---|---|
| Vypnuto | pilot (beze změny) | pilot |
| Plná stabilizace | pilot + korekce | pilot + tlumení vybočení |
| Výška a náklon | pilot + korekce | pilot |

Korekce se **přičítá** k povelu pilota. Pilot ji výchylkou páky
přetlačí, ale při velké korekci mu nemusí zbýt rozsah (proto existuje
*Max. korekce*). Výsledek je omezený naučenými koncovými výchylkami.

## Co znamenají gainy

Gain se nastavuje v procentech 0–100 %. Neříká, kolik výchylky
stabilizace použije, ale **při jak velké odchylce dá plnou výchylku**:

| Gain | Křidélka / výškovka: plná výchylka při odchylce | Směrovka: plná výchylka při vybočení | Použití |
|---|---|---|---|
| 100 % | 15° | 50 °/s | nejtvrdší, nouzový režim CH8 |
| 40 % (výchozí) | 37,5° | 125 °/s | běžné létání |
| 20 % | 75° | 250 °/s | jemné |

Pod každým posuvníkem aplikace píše, co aktuální hodnota znamená.

<img src="img/stabilizace.png" alt="Stabilizace" width="260">

Škála odpovídá zvyklostem stabilizačních přijímačů: například u FrSky
S8R je 100 % tvrdá stabilizace pro záchranu a pro běžné létání se
používá 20–50 %. Přesný fyzikální význam procent u S8R ale zveřejněný
není, srovnání je jen orientační.

### Další parametry

- **Kd (tlumení)** – brzdí rychlé otáčení a kmitání. Výchozí 10 % přidá
  4 % výchylky proti rotaci 100 °/s.
- **Max. korekce** – o kolik nejvýš smí stabilizace posunout kormidlo
  proti kniplu (výchozí 100 % = bez omezení). Nouzový režim CH8 omezení
  ignoruje.
- **Model má ailerony** – vypnout u modelů jen se směrovkou a výškovkou.
  Náklon se pak vyrovnává směrovkou přes *Gain roll→rudder*.

## Směr korekce – zkontrolovat před letem!

V bloku **Reakce kanálů** se pro každé servo nastavuje inverze korekce.
Špatný směr znamená, že stabilizace náklon místo vyrovnání zhorší.

Kontrola na zemi (režim *Plná stabilizace*, bez vrtule):

1. Nakloňte model doprava (pravé křídlo dolů) → pravé křidélko musí jít
   **dolů**, levé **nahoru** (vyrovnávají náklon).
2. Zvedněte příď → výškovka musí jít **dolů** (tlačí příď zpět).
3. Rychle otočte modelem doprava kolem svislé osy → směrovka musí jít
   **doleva** (proti otáčení).

Když jde výchylka opačně, zapněte inverzi pro dané servo a uložte.

<img src="img/stabilizace-reakce.png" alt="Reakce kanálů" width="260">

## Ladění v letu

1. Začněte s výchozími 40 % a ve vzduchu přepínejte mezi *Vypnuto*
   a *Plná stabilizace*.
2. Když model po vyrušení kmitá (rychlé houpání), gain snižte. Když je
   líný a nevyrovnává, zvyšte.
3. Postupujte po malých krocích (5–10 %) a změny dělejte na zemi.

Technické detaily (vzorce, konstanty):
[docs/algorithm.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/algorithm.md),
[docs/parameters.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/parameters.md).
