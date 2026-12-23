# Stabilizace a režimy

## Režimy z vysílače

| Kanál | Funkce |
|---|---|
| **CH7** (3 polohy) | režim letu – výchozí: −100 *Vypnuto*, 0 *Vyrovnání + směr*, +100 *Vyrovnání* (lze přeřadit v Konfiguraci; do FW 1.3.2 se jmenovaly *Plná stabilizace* a *Výška a náklon*) |
| **CH8** (2 polohy) | **Záchrana** – nahoře přebije CH7: kniply ignoruje, nejtvrdší stabilizací srovná model; motor vypnutý, dokud se model srovnává, pak omezený (od FW 1.3.7) |
| **CH9** (2 polohy) | **Auto Trim** – za letu změří a uloží trim modelu (od FW 1.4.0, [viz níže](#auto-trim-ch9-od-fw-140); do FW 1.3.x spouštěl selfcheck, ten je teď jen v aplikaci) |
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
`NO LINK`, `FAILSAFE`, `ALT LIMIT`, `SELFCHECK`. Od FW 1.4.0 Auto Trim:
`ARM TRIM` (běží) a 3 s po konci `ARM TRIM OK`, `ARM TRIM PART` (částečně)
nebo `ARM TRIM ERR` (nespustil se / přerušen).

## Co dělají režimy (od FW 1.3.5)

**Netestováno v letu** – chování režimů z FW 1.3.5 je zatím ověřené
jen na zemi.

| Režim | Křidélka | Výškovka | Směrovka | Motor |
|---|---|---|---|---|
| Vypnuto | pilot | pilot | pilot | pilot |
| Vyrovnání | pilot + srovnání náklonu | pilot + tlumení poryvů, hlídá mez sklonu | pilot | pilot |
| Vyrovnání + směr | jako Vyrovnání + mírný náklon pro opravu směru | jako Vyrovnání | pilot + tlumení vybočení + držení směru | pilot |
| Záchrana (CH8) | drží vodorovnou polohu | drží příď mírně dolů (klouzání) | tlumení vybočení | **vypnutý**, po srovnání pilot nejvýš 40 % |

Korekce se **přičítá** k povelu pilota a výsledek je omezený naučenými
koncovými výchylkami.

### Vyrovnání a Vyrovnání + směr

- **Priorita pilota** – čím víc pohnete kniplem, tím méně stabilizace
  na dané ose zasahuje. Ve výchozím nastavení (50 %) při výchylce
  o polovinu rozsahu stabilizace nezasahuje vůbec, při čtvrtině
  polovičně. Pilot tak se stabilizací nebojuje.
- **Plynulý návrat** – dokud držíte křidélka, stabilizace nechá model
  v náklonu, do kterého jste ho dali. Po puštění kniplu ho plynule
  srovná do vodorovné polohy (výchozí za 3 s).
- **Výškovka úhel sklonu nedrží**, aby nebojovala s trimem rychlosti
  (hlavně u větroně). Jen tlumí poryvy (parametr *Kd*) a když model
  přejde mez sklonu (výchozí ±30°), vrací ho zpět. Mez platí i při
  vychýleném kniplu a od FW 1.8.0 za ní knipl postupně přestává
  působit. **Přemety a výkruty proto létejte v režimu Vypnuto.**
- Model bez křidélek srovnává náklon ve Vyrovnání směrovkou.

### Od hodu po přistání (od FW 1.8.0)

**Netestováno v letu**, ověřeno jen v simulaci. Oba režimy jsou udělané
tak, aby šly nechat zapnuté po celý let:

- **Start z ruky:** modul pozná hod s běžícím motorem a asi 5 s drží příď
  mírně nad vodorovnou. Knipl výškovky má přednost. Plyn modul nemění.
- **Držení směru** se zapne až ve vzduchu, takže se s modelem v ruce
  můžete po ARM otáčet.
- **Po akrobacii** se poloha srovná během několika sekund.
- **Vybírání střemhlavého letu** je šetrné ke křídlu, stojí ale o něco víc
  výšky.
- **Výpadek senzoru:** řízení převezmete vy (ve vysílači `ARM MAN`), po
  obnovení se stabilizace vrátí sama.
- **Přistání:** stabilizace drží křídla vodorovně až do dotyku, podrovnáte
  vy.

Modul neměří rychlost letu, takže **před pádem vás neochrání**. Bez motoru
netahejte výškovku naplno.

### Vyrovnání + směr: držení směru

Když jsou křidélka i směrovka v neutrálu a model se srovnal, modul si
zapamatuje směr a drží ho. Malou odchylku opravuje směrovkou, větší
i mírným náklonem (výchozí nejvýš 10°). Když zatáčíte, cíl se posouvá
s modelem. Směr se počítá z gyra (kompas ne), drží se **natočení
modelu, ne trať** – vítr model unáší a za delší dobu se směr může
mírně posunout. Směrovka tlumí jen změny otáčení, ustálenou zatáčku
nebrzdí.

### Záchrana (CH8)

Pro situaci, kdy pilot ztratí kontrolu nad modelem (orientace, vývrtka).
Záchrana ignoruje kniply (bere vlastní neutrály z kalibrace gimbalů),
stabilizuje naplno a drží model vodorovně s přídí mírně dolů, aby
klouzal a neztratil rychlost a vztlak (nastavení *Záchrana: sklon
přídě*, výchozí −3°). Po přepnutí CH8 zpět dostane pilot řízení i plyn
hned.

**Motor v Záchraně** (od FW 1.3.7):

- Dokud se model srovnává (velký náklon, příď za mezí sklonu, rychlé
  otáčení), je motor **vypnutý** – jako volnoběh při vybírání vývrtky;
  motor by zvedal příď a ve střemhlavém letu zbytečně zrychloval.
- Když je model 1 s srovnaný, jede motor **podle plynu pilota, nejvýš
  na 40 % výkonu** (nastavení *Záchrana: max. výkon motoru*, 0 % = motor
  vypnutý celou dobu). Modul plyn nikdy nepřidá, jen ho omezí.
- Když se model znovu vymkne, motor se zase vypne.
- Záchrana počítá s funkčním spojením – pilot ji kdykoli ukončí. **Při
  ztrátě signálu je motor vypnutý vždy**: model s motorem nesmí sám letět
  dál mezi lidi, do zástavby nebo nad letiště.

<img src="img/stabilizace-zachrana.png" alt="Nastavení Záchrany" width="260">

<img src="img/stabilizace-rezimy.png" alt="Chování režimů" width="260">

Na záložce **Monitor** v bloku *Stabilizace živě* je vidět prioritu
pilota, korekce a jestli se drží směr – hodí se pro kontrolu na zemi.

<img src="img/monitor-stabilizace.png" alt="Stabilizace živě" width="260">

## Auto Trim (CH9, od FW 1.4.0)

**Netestováno** – Auto Trim zatím nebyl vyzkoušený v letu.

Středy kniplů z kalibrace gimbalů jsou jen „předtrimování“ na zemi.
Auto Trim za letu změří, kolik výchylky ve skutečnosti chybí k rovnému
letu, a uloží to jako **korekci ke středům**. Korekce pak platí ve
**všech režimech**, včetně Vypnuto, Záchrany a ztráty signálu. Dřív
Záchrana a ztráta signálu létaly se středy z kalibrace bez pozdějšího
trimu z vysílače.

**Jak na to:**

1. Vystoupejte do bezpečné výšky, výchozí nejméně **30 m nad místem
   ARM** (nastavení *Auto Trim: min. výška*). Pod 25 m se Auto Trim
   přeruší.
2. Nastavte plyn, pusťte kniply a přepněte **CH9 nahoru**. Režim CH7
   nehraje roli.
3. Modul na pár sekund (obvykle 6–8 s, nejvýš 12 s) převezme kormidla
   jako Záchrana, ale **plyn zůstává vám**:
   - srovná model a drží sklon, který měl při zapnutí, a změří
     **křidélka** (každé servo zvlášť) a **výškovku**;
   - korekci hned použije a pak s drženým směrem změří **směrovku**.
4. FM ukáže `ARM TRIM`, pak `TRIM OK`. CH9 můžete vrátit dolů.
5. Korekce se do paměti uloží po **DISARM**. Když modul vypnete bez
   DISARM, korekce z tohoto letu se neuloží.

**Trimujte dvakrát:**

- **bez motoru** – plyn na nule, model klouže. **Nezbytné**: tento trim
  platí při ztrátě signálu a na začátku Záchrany, kdy je motor vypnutý.
- **s motorem** – v cestovním plynu (motor mění vztlak a tah).

Mezi oběma body se korekce dopočítá podle plynu. Dokud je změřený jen
jeden bod, platí pro všechen plyn – chybějící měření s motorem tedy
nevadí, použije se trim bez motoru. Větroň stačí trimovat bez motoru.

**Auto Trim se přeruší** pohybem kniplu, vypnutím CH9, Záchranou,
ztrátou signálu, DISARM, výškovým stropem, velkým náklonem nebo když
se model v poryvech neustálí. Korekce se pak nemění. Když se přeruší až
při směrovce, křidélka a výškovka zůstanou změřené (`TRIM PART`).
Jeden běh posune korekci nejvýš o 10 %, celkem smí být korekce
nejvýš ±20 % – když je trim mimo, Auto Trim zopakujte.

**Korekce se smaže** tlačítkem *Smazat Auto Trim* (jen DISARM),
kalibrací gimbalů, uložením středů a změnou kanálu, inverze nebo
koncových výchylek osy. Výchozí stav je bez korekce (0). Po změně trimu
ve vysílači středy znovu uložte (Kalibrace → Středy) a Auto Trim
zopakujte.

<img src="img/stabilizace-autotrim.png" alt="Auto Trim" width="260">

Výška pro Auto Trim se měří od místa ARM (nuluje se při každém ARM).
Pod místem ARM, třeba na svahu, je výška záporná a Auto Trim se
nespustí; ztrátu signálu, Záchranu ani failsafe záporná výška
neovlivní.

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
- **Chování režimů** (blok na stejné záložce) – priorita pilota, doba
  návratu, mez sklonu, největší náklon pro opravu směru a sklon přídě
  v Záchraně, viz výše.
- **Model má ailerony** – vypnout u modelů jen se směrovkou a výškovkou.
  Náklon se pak vyrovnává směrovkou přes *Gain roll→rudder*.

## Směr korekce – zkontrolovat před letem!

V bloku **Reakce kanálů** se pro každé servo nastavuje inverze korekce.
Špatný směr znamená, že stabilizace náklon místo vyrovnání zhorší.

Kontrola na zemi (bez vrtule, přepínač **CH8 Záchrana nahoře** – drží
náklon i sklon naplno; ve Vyrovnání výškovka úhel sklonu nedrží, takže
by se zvednutí přídě skoro neprojevilo):

1. Nakloňte model doprava (pravé křídlo dolů) → pravé křidélko musí jít
   **dolů**, levé **nahoru** (vyrovnávají náklon).
2. Zvedněte příď → výškovka musí jít **dolů** (tlačí příď zpět).
3. Rychle otočte modelem doprava kolem svislé osy → směrovka musí jít
   **doleva** (proti otáčení).

Když jde výchylka opačně, zapněte inverzi pro dané servo a uložte.

<img src="img/stabilizace-reakce.png" alt="Reakce kanálů" width="260">

## Ladění v letu

1. Začněte s výchozími 40 % a ve vzduchu přepínejte mezi *Vypnuto*
   a *Vyrovnání*, *Vyrovnání + směr* zkoušejte až potom.
2. Když model po vyrušení kmitá (rychlé houpání), gain snižte. Když je
   líný a nevyrovnává, zvyšte.
3. Postupujte po malých krocích (5–10 %) a změny dělejte na zemi.

Technické detaily (vzorce, konstanty):
[docs/algorithm.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/algorithm.md),
[docs/parameters.md](https://github.com/OK2MTW/FlightControler/blob/main/docs/parameters.md).
