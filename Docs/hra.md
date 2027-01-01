# First Descent: co hra obsahuje

Přehled podle kódu, stav 2027-01-01. Čísla jsou v `src/config.h`, čísla světa a bossů ve `src/veridie.c`; když se liší, platí kód. Návod pro hráče je v `dist/README.txt`.

## Průběh hry

1. Titulní obrazovka, střídá se s tabulkou deseti nejlepších skóre.
2. Před první hrou po spuštění tři obrazovky příběhu (#14), při dalších hrách už ne.
3. Sektor: 1500 řádků tunelu, tři brány, na konci jeskyně s bossem. Mapa se tvoří ze semínka a je pokaždé jiná.
4. Po bossovi další sektor, těžší. Hra nemá konec, cílem je skóre. Prostředí tunelu se střídá: krystalová jeskyně, opuštěné doly, hnízdo Voidbornů, a znovu (sektory 1, 2, 3 a 4 = jeskyně, doly, hnízdo, jeskyně). Mění se jen dlaždice a barvy, mapa, vlny, bossové a hudba ne (#31). Po prvním bossovi každé hry jedna obrazovka příběhu.
5. Po ztrátě třetího života Game Over, a když skóre stačí, zápis jména do tabulky.

## Pravidla

| Věc | Jak to je |
|---|---|
| Životy | 3. Život stojí náraz do skály, zavřené brány nebo potvory, střela, plamen bosse a prázdná energie. |
| Energie | Plná vydrží asi 25 s, článek doplní čtvrtinu. Pod čtvrtinou zní alarm a mech střídavě rudne a kouří. |
| Články | Jdou sebrat, nebo zničit 6 zásahy za 200 bodů. Střely je berou jen v dolních dvou třetinách obrazovky, aby je hráč neničil omylem. Články z potvor bosse sestřelit nejdou. |
| Střelba | 3 stupně, zvyšuje je kapsle za celou sestřelenou formaci (aspoň 3 potvory). Třetí stupeň prolétá potvorami. Ztráta života ubere stupeň. |
| Brány | 3 v sektoru. Zničí se zásahy do zámku uprostřed, pak jsou checkpointem a doplní čtvrtinu energie. |
| Věže | Na stěnách, podle sektoru 1, 4, 6 a potom 8. Vystřelí jednou, po viditelném nabití (0,72 s). |
| Bossové | Bulwark, Matriarch, Mantis, pořád dokola. Obtížnost roste čtyři kola. Po ztrátě života se bojuje dál se stejně poškozeným bossem. |
| Amika | Krátké hlášky v proužku pod HUD, viz `amika-hlasky.md`. |

## Body

| Za co | Body |
|---|---|
| Collector Drone | 100 |
| Dark Drone | 300 |
| Celá formace | 500 navíc |
| Článek energie | 200 |
| Věž | 400 |
| Brána | 500 |
| Boss | 5000 a 2 za každou jednotku zbylé energie |
| Vzdálenost | čím rychlejší let, tím víc; jen za tunel, kde hráč v této hře ještě nebyl |

## Ovládání

Hlavní je joystick s jedním tlačítkem, druhé tlačítko je jen navíc.

- **Let:** směry a střelba; na klávesnici šipky a mezerník. `M` vypne hudbu.
- **Pauza:** Escape, `P`, většina ostatních kláves nebo druhé tlačítko. V nabídce se volí směrem a střelbou. Kdo z pauzy odejde se skóre do tabulky, zapíše nejdřív jméno.
- **Escape nesmí nic ukončit omylem:** hru z titulní obrazovky ukončí až druhé stisknutí.

## Data a disketa

- Obrázky, zvuky a hudba jsou v jednom souboru `data.pak` (LZSS, `pak_tool` z ACE). Pořadí souborů určuje `tools/data_order.txt`, čte je `src/data.c`.
- Tabulka skóre se ukládá do `scores.dat` vedle hry.
- Paměť (základní A1200, měřeno 2027-01-01): po startu z diskety nejméně asi 162 kB volné (na titulní obrazovce), za hry 234 kB; po spuštění z načteného Workbenche 3.1 na titulní obrazovce jen asi 10 kB, za hry 81 kB. Obrázky příběhu proto leží v paměti zabalené a rozbalují se až při zobrazení (`unpack.c`). Když paměť nestačí, hra před nahráváním vypíše zprávu do Shellu a skončí (`main.c`, meze `MEMORY_NEEDED` a `CHIP_NEEDED`; po přidání dat je potřeba je přeměřit).
- Disketa a archiv pro pevný disk se skládají příkazem `tools/release.sh` do `build/release/` (#16); jiné složky nastaví `BOOT_DIR` a `OUT_DIR`.
- Z Workbenche se hra spouští dvojklikem (#32). Program, složka i disketa se na Amize jmenují `First Descent` (ve Startup-Sequence a Shellu v uvozovkách). Ikony hry, manuálu (otevře ho MultiView), složky a diskety kreslí `tools/gen_icons.py` do `dist/*.info` ve čtyřech barvách Workbenche; po změně skript spustit ručně. `data.pak` a `scores.dat` ikonu nemají. Ikona hry dává zásobník 8192 bytů. Start z Workbenche musí fungovat s fast RAM (4 MB); na 2 MB chip bez fast RAM stačí, když paměť dostačuje, jinak se ukáže okno. Na 2 MB bez fast RAM musí hra vždy běžet jen po startu z diskety (#32).
- Hlášky z `main.c` (AGA a Kickstart, `data.pak`, paměť) jdou při startu z Shellu jako text, při startu z Workbenche (`argc == 0`) do okna s tlačítkem OK.

## Kde co je v kódu

| Část | Soubory |
|---|---|
| Hlavní smyčka a stavy hry | `game.c` |
| Mapa, tunel, světy | `tunnel.c`, `world.c`, `worlds.c`, `worlddef.h`, `veridie.c` |
| Potvory a plán vln | `enemy.c`, `wave.c` |
| Brány, věže, jeskyně, bossové | `gate.c`, `turret.c`, `arena.c`, `boss.c` |
| Střely, kapsle, výbuchy a jiskry | `shot.c`, `capsule.c`, `effects.c` |
| Obraz: dual playfield a vrstva potvor | `display.c`, `layer.c` |
| Skóre, tabulka a zápis jména | `score.c`, `scores.c`, `scorefile.c`, `nameentry.c`, `hiscore.c` |
| Příběh, Amika, pauza | `story.c`, `amika.c`, `pause.c` |
| Testovací autopilot | `autopilot*.c` |

Soubory `*gfx.c` kreslí, logika bez nich se dá testovat na hostiteli (`tests/run.sh`). Nový svět je jeden soubor jako `veridie.c` a řádek ve `worlds.c`; další prostředí světa je položka v jeho seznamu `tLookDef` (nejvýš `LOOK_MAX`) a sada dlaždic s paletou.

## Co není ve hře

- Další planety: zrušeno, střídání prostředí řeší #31 (#18).
- Dva hráči: zrušeno, hra je pro jednoho (#19).
- Úlomky a násobič skóre z původních úvah.
