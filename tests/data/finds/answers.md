# Finds test data

Cuts of real 7.1 recordings as decrypted messages, cut and blanked the same way as
tests/data/learner (see its answers.md for the format). No login in the cuts.

| File | From | Messages | What happens |
|---|---|---|---|
| 7.1-oculi.bin | 7.1, pickups2-check, 300 to 640 s | 7516 | a Hydroculus and a Dendroculus picked up, ores and plants gathered |
| 7.1-stonepile.bin | 7.1, stonepile, 2080 to 2420 s | 2459 | a Dendro Rock broken, the Stone Pile Mora Chest under it opened |
| 7.1-oculi-late.bin | 7.1, pickups2-check, 345 to 400 s | 691 | the Hydroculus of 7.1-oculi.bin picked up, the cut starts after it appeared |
| 7.2-camps.bin | 7.2, session-11-59, 1255 to 1495 s | 6549 | two hilichurls of camp 133002342 killed, all four of 133002242, one of 133002250 |
| 7.2-drake.bin | 7.2, session-11-59, 1570 to 1632 s | 1783 | a Ruin Drake killed |
| 7.2-victory.bin | 7.2, session-11-59, 1672 to 1746 s | 3216 | a First-Time Victory battle won, its chest comes and is opened |
| 7.2-chimera-beetles.bin | 7.2, session-08-57, 1246 to 1437 s | 6354 | three of camp 133709396 killed, then the four of camp 133709399 |
| 7.2-chimera-birds.bin | 7.2, session-08-57, 1516 to 1627 s | 3800 | the three of camp 133709381 killed |

enemies/ are the two tables enemies are found with, as game/ keeps them, from the game's 7.2 tables:
enemies.json the handbook's kinds with their names, titles.json every title.

items/ is a cut of HoYoLAB's map items (the items pack made on 2026-11-19) in the item files'
folder format: the whole tree.json and areas.json, the points of the Chests, Special Items,
Experience and Puzzle Chest groups, Geo Sigil and Dendro Rock within 100 map units of every object
the cuts show (1151 points), and the game's rows (gadgets, gathers, materials) of every gadget
in the cuts and the items they give.

## The answers

Found by hand on the recordings and HoYoLAB's map:

| File | Map item | Type | How | Object |
|---|---|---|---|---|
| 7.1-oculi.bin | 53912 | Hydroculus (508) | picked up, item 107023 | 70590074, 133409366/366001 |
| 7.1-oculi.bin | 29159 | Dendroculus (403) | picked up | 70590063, 133301245/245010 |
| 7.1-stonepile.bin | none | Dendro Rock (415) | broken, no item, not a find | 70330218, 133302314/314007 |
| 7.1-stonepile.bin | 32859 | Stone Pile Mora Chest (359) | opened | 70217020, 133302314/314002 |
| 7.1-oculi-late.bin | none | | the Hydroculus was there before the cut | |
| 7.2-camps.bin | 4058 and 4095 | Hilichurl (55) | killed, born 6.0 and 0.8 from them | 133002342/342007 and 342006 |
| 7.2-camps.bin | four of 82349 to 82352 | Hilichurl (55) | killed, the four stand close together | 133002242/803, 804, 806, 807 |
| 7.2-camps.bin | one of 4025, 68076, 68077, 85341 | Hilichurl (55) | killed, the other three stayed | 133002250/250003 |
| 7.2-drake.bin | 30143 | Ruin Drake (388) | killed, born 8.3 from it | 24030201, 133302494/494001 |
| 7.2-victory.bin | 106707 | First-Time Victory (79) | won, its three enemies born 2.5 to 7.2 from it, ticked by the player | 133719064, its chest 64001 came 14 s after the last kill |
| 7.2-chimera-beetles.bin | 104364, 104365 and 104366 | Aberrant Chimeric Monsters (845) | killed, the four of camp 133709399 alive near by on 104367 to 104370 | 133709396/396001, 396002, 396003 |
| 7.2-chimera-birds.bin | 104417, 104418 and 104419 | Aberrant Chimeric Monsters (845) | killed, born within 7 of each other, 104419 14 to 17 from them | 133709381/381001, 381002, 381003 |
