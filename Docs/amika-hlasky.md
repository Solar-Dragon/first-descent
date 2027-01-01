# Amika: hlášky během letu (#10)

Český překlad anglických textů ze hry, ke schválení. Texty jsou v `src/amika.c`; test `tests/test_amika.c` hlídá, že tu žádný nechybí. Ve hře jsou jen anglicky. Texty obrazovek příběhu (#14, schválené 2027-01-01) jsou zvlášť v `src/story.c`.

Zobrazují se v proužku pod HUD jako `AMIKA` a jeden řádek, 2,5 s (hláška k bossovi 1,8 s). Slabá energie a boss jsou oranžově.

Přednost od nejvyšší: boss, slabá energie, ztráta života, vítězství, start, brána, formace. Vyšší přeruší nižší, jinak se nová zahodí. Před hláškou k formaci nebo bráně musí být aspoň 8 s ticho. Slabá energie se ohlásí jednou, znovu až po doplnění a nejdřív za 10 s. Během boje s bossem proužek patří ukazateli jeho zdraví a Amika mlčí.

## Start hry

| Anglicky | Česky |
| --- | --- |
| SAVING PLANETS IS OVERRATED. | Záchrana planet je přeceňovaná. |
| TRY NOT TO SCRATCH THE MECH. | Zkus toho mecha nepoškrábat. |
| I CHECKED THE ODDS. DON'T ASK. | Spočítala jsem šance. Neptej se. |
| CRYSTAL TUNNELS. HOW SHINY. | Krystalové tunely. To se to leskne. |
| THE WALLS WON'T MOVE. YOU CAN. | Stěny neuhnou. Uhýbej ty. |

## Málo energie

| Anglicky | Česky |
| --- | --- |
| LOW ENERGY. GRAB A CELL. | Málo energie. Seber článek. |
| ENERGY LOW. CELLS. NOW. | Dochází energie. Články. Hned. |
| LOW ENERGY. WALKING IS WORSE. | Málo energie. Pěšky je to horší. |
| ENERGY CRITICAL. FIND A CELL. | Energie na dně. Najdi článek. |

## Zničená brána

| Anglicky | Česky |
| --- | --- |
| GATE DOWN. CHECKPOINT SAVED. | Brána je dole. Kontrolní bod uložen. |
| THAT GATE HAD IT COMING. | Ta brána si o to říkala. |
| THEY WILL NEED A NEW DOOR. | Budou potřebovat nové dveře. |
| CHECKPOINT. EVEN I'M PLEASED. | Kontrolní bod. I já jsem spokojená. |
| DOOR PROBLEM SOLVED. | Problém s dveřmi vyřešen. |

## Sestřelená formace

| Anglicky | Česky |
| --- | --- |
| ALL DOWN. SHOW-OFF. | Všichni dole. Frajere. |
| A FULL SET. VERY TIDY. | Kompletní sada. Čistá práce. |
| THEY HAD A PLAN. HAD. | Měli plán. Měli. |
| NICE SHOOTING. I'M SURPRISED. | Pěkná střelba. Jsem překvapená. |
| NONE MISSED. SUSPICIOUS. | Ani jeden vedle. Podezřelé. |
| SQUAD DELETED. | Letka smazána. |
| CLEAN SWEEP. STAY HUMBLE. | Vymeteno. Zůstaň skromný. |
| ALL GONE. TAKE THE CAPSULE. | Všichni pryč. Seber kapsli. |

## Po ztrátě života

| Anglicky | Česky |
| --- | --- |
| THAT LOOKED EXPENSIVE. | To vypadalo draze. |
| MECH REBUILT. YOU'RE WELCOME. | Mech opraven. Není zač. |
| WE WILL NOT SPEAK OF THAT. | O tomhle mluvit nebudeme. |
| ONE LIFE LESS. NO PANIC. | O život míň. Žádnou paniku. |
| NOTED. PLEASE DON'T REPEAT IT. | Zapsáno. Prosím, neopakovat. |

## Příchod bosse

| Anglicky | Česky |
| --- | --- |
| BOSS INCOMING. NO PRESSURE. | Blíží se boss. Žádný tlak. |
| BOSS AHEAD. A BIG ONE. | Před námi boss. A velký. |
| BOSS INCOMING. STAY SHARP. | Blíží se boss. Pozor. |
| BOSS! I'LL WATCH FROM HERE. | Boss! Já se budu dívat odsud. |

## Vítězství nad bossem

| Anglicky | Česky |
| --- | --- |
| BOSS DOWN. I HELPED. MOSTLY. | Boss je dole. Pomáhala jsem. Většinou. |
| WELL. THAT ACTUALLY WORKED. | No. Ono to fakt vyšlo. |
| BOSS DESTROYED. DON'T GLOAT. | Boss zničen. Nenaparuj se. |
| BOSS DOWN. I'M ALMOST AWED. | Boss je dole. Skoro na mě děláš dojem. |
