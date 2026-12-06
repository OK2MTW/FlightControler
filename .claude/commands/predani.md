---
description: Konec session – aktualizuje docs/HANDOFF.md a připraví startovní prompt pro novou session
---

Připrav projekt na pokračování v nové session. Postupuj takto:

1. **Projdi, co se v této session udělalo:**
   - vycházej z konverzace;
   - spusť `git log --oneline` od commitu uvedeného v `docs/HANDOFF.md`
     jako „Poslední commit před handoffem“;
   - spusť `git status --short`.
2. **Aktualizuj `docs/HANDOFF.md`** a zachovej strukturu:
   - **Poslední aktualizace:** dnešní datum a hash posledního commitu.
   - **Stav projektu:** jen podstatné změny (co je nově hotové nebo
     ověřené na HW, nová měření).
   - **Na čem se pracuje / další krok:**
     - rozpracovaná práce včetně konkrétních souborů a míst;
     - co zbývá;
     - známé problémy;
     - nápady, které padly a nebyly dodělané.
   - **Otevřené body:** přidej nové, odeber vyřešené.
   - **Odloženo:** vše, co uživatel výslovně odložil, s odkazem na spec.
   - **Historie sessions:** přidej jeden řádek nahoru.
   - **Start další session:** vygeneruj **konkrétní startovní prompt**
     pro pokračování. Prompt je česky a soběstačný (nový Claude nevidí
     tuto konverzaci). Musí:
     - začínat „Přečti si CLAUDE.md a docs/HANDOFF.md.“;
     - říct, co přesně dělat dál.
3. **Stálá pravidla do `CLAUDE.md`:** pokud v session padlo nové stálé
   rozhodnutí nebo pravidlo (jak pracovat, co nevracet, nové nástroje),
   doplň ho tam. Dočasné věci do CLAUDE.md nepatří.
4. **Ostatní dokumentace:** pokud se změnilo chování FW nebo UI, zkontroluj,
   že to odpovídá `docs/README-status.md` a `docs/functional-spec.md`.
   Případně je oprav.
5. **Commit:**
   - commitni HANDOFF.md a případné další změny dokumentace;
   - zpráva se píše přes soubor (`git commit -F`), česky bez diakritiky,
     s řádkem Co-Authored-By;
   - pushni.
   - Necommitnutou rozpracovanou práci v kódu necommituj bez souhlasu.
     Jen ji popiš v HANDOFF.md a upozorni na ni.
6. **Závěrečná odpověď uživateli (česky):**
   - co je zapsané;
   - startovní prompt v bloku kódu, připravený ke zkopírování;
   - připomeň, že stačí i univerzální `/navaz`.

Poznámka uživatele k předání (může být prázdná): $ARGUMENTS
