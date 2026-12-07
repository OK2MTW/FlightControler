# Stabilizace a režimy

## Režimy z vysílače

| Kanál | Funkce |
|---|---|
| **CH7** (3 polohy) | režim letu – výchozí: −100 *Vypnuto*, 0 *Vyrovnání + směr*, +100 *Vyrovnání* (lze přeřadit v Konfiguraci; do FW 1.3.2 se jmenovaly *Plná stabilizace* a *Výška a náklon*) |
| **CH8** (2 polohy) | **Záchrana** – nahoře přebije CH7 nejtvrdší stabilizací, např. z vývrtky (zatím kniply pilota fungují dál) |
| **CH9** (2 polohy) | spuštění selfchecku (jen s plynem na minimu, v DISARM) |
| **CH5** (2 polohy) | **ARM / DISARM** motoru (od FW 1.3.0, kanál lze změnit v Konfiguraci) |

## ARM / DISARM (od FW 1.3.0)

**Netestováno** na HW (FW 1.3.0). Motor běží jen v **ARM**. Přepínač ARM je ve výchozím stavu na CH5 –
v ELRS je to kanál AUX1, který ELRS posílá v každém paketu a sám ho
bere jako 2polohový přepínač ARM (~1000 µs DISARM, ~2000 µs ARM; zdroj:
[ExpressLRS – Switch Configs](https://www.expresslrs.org/software/switch-config/)).

- **ARM** se zapne jen přepnutím přepínače zdola nahoru a jen když:
  jsou hotové kalibrace (akcelerometr, gimbaly s neutrály, selfcheck),
  je signál a plyn je na minimu.
- Přepínač nahoře už při zapnutí modulu motor **neodjistí** – přepněte
  dolů a znovu nahoru.
- **DISARM** (přepínač dole): motor stojí, serva a stabilizace fungují
  normálně (kontrola na zemi).
- Ztráta signálu ARM nezruší – po návratu signálu ve vzduchu má pilot
  plyn hned. Bez signálu je motor vypnutý vždy.
- Proč nejde ARM, ukazuje aplikace (Stav → *Motor*). Volitelně
  (Kalibrace → *Selfcheck po každém zapnutí*) jde ARM až po selfchecku
  v tomto zapnutí.

Telemetrie FM ve vysílači: `NO SC` (chybí kalibrace, nejde ARM),
`ARM MAN` (Vypnuto) / `ARM STAB` (Vyrovnání) / `ARM HDG` (Vyrovnání + směr) / `ARM RESCUE` (Záchrana),
v DISARM stejně s `DIS` místo `ARM` (`DIS STAB` …, od FW 1.3.4, dřív jen `DISARM`), dále
`NO LINK`, `FAILSAFE`, `ALT LIMIT`, `SELFCHECK`.

| Režim | Křidélka + výškovka | Směrovka |
|---|---|---|
| Vypnuto | pilot (beze změny) | pilot |
| Vyrovnání + směr | pilot + korekce | pilot + tlumení vybočení (držení směru zatím ne) |
| Vyrovnání | pilot + korekce | pilot |

Korekce se **přičítá** k povelu pilota. Pilot ji výchylkou páky
přetlačí, ale při velké korekci mu nemusí zbýt rozsah (proto existuje
*Max. korekce*). Výsledek je omezený naučenými koncovými výchylkami.

## Co znamenají gainy

Gain se nastavuje v procentech 10–100 % (od FW 1.3.0 minimum 10 % –
stabilizace se vypíná režimem CH7, ne gainem). Neříká, kolik výchylky
stabilizace použije, ale **při jak velké odchylce dá plnou výchylku**:

| Gain | Křidélka / výškovka: plná výchylka při odchylce | Směrovka: plná výchylka při vybočení | Použití |
|---|---|---|---|
| 100 % | 15° | 50 °/s | nejtvrdší, Záchrana CH8 |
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
  proti kniplu (výchozí 100 % = bez omezení). Záchrana CH8 omezení
  ignoruje.
- **Model má ailerony** – vypnout u modelů jen se směrovkou a výškovkou.
  Náklon se pak vyrovnává směrovkou přes *Gain roll→rudder*.

## Směr korekce – zkontrolovat před letem!

V bloku **Reakce kanálů** se pro každé servo nastavuje inverze korekce.
Špatný směr znamená, že stabilizace náklon místo vyrovnání zhorší.

Kontrola na zemi (režim *Vyrovnání + směr*, bez vrtule):

1. Nakloňte model doprava (pravé křídlo dolů) → pravé křidélko musí jít
   **dolů**, levé **nahoru** (vyrovnávají náklon).
2. Zvedněte příď → výškovka musí jít **dolů** (tlačí příď zpět).
3. Rychle otočte modelem doprava kolem svislé osy → směrovka musí jít
   **doleva** (proti otáčení).

Když jde výchylka opačně, zapněte inverzi pro dané servo a uložte.

<img src="img/stabilizace-reakce.png" alt="Reakce kanálů" width="260">

## Ladění v letu

1. Začněte s výchozími 40 % a ve vzduchu přepínejte mezi *Vypnuto*
   a *Vyrovnání + směr*.
2. Když model po vyrušení kmitá (rychlé houpání), gain snižte. Když je
   líný a nevyrovnává, zvyšte.
3. Postupujte po malých krocích (5–10 %) a změny dělejte na zemi.

Technické detaily (vzorce, konstanty):
[docs/algorithm.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/algorithm.md),
[docs/parameters.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/parameters.md).
