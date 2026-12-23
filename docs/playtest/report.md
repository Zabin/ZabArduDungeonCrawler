# Emberdeep Monte Carlo playtest

Bots play seeded runs through the real game code (test/montecarlo.cpp).
Depth = the dungeon a run ended in. Stuck = dungeons the bot could not finish in 12 minutes.

## A. Difficulty curve per bot (even build, clearing rooms)

| Variant | Bot | Build | Policy | Depth p10 / median / p90 | Mean | Warden share of deaths | Top causes | Min per dungeon (D1, D3, D5) | Stuck |
|---|---|---|---|---|---|---|---|---|---|
| base | average | even | clear | 7 / 41 / 41 | 31.28 | 12% | clinker 194, cinderling 28, spark 26 | 0.99, 1.5, 2.52 | 0.0% |
| base | expert | even | clear | 9 / 41 / 41 | 32.11 | 10% | clinker 119, cinderling 25, emberwing 19 | 0.98, 1.49, 2.48 | 0.4% |
| base | novice | even | clear | 4 / 9 / 41 | 18.62 | 18% | clinker 406, warden_charge 72, spark 52 | 1.03, 1.55, 2.62 | 0.0% |
| old | average | even | clear | 3 / 4 / 9 | 5.91 | 35% | clinker 393, warden_charge 141, warden_touch 107 | 1.14, 1.7, 2.7 | 0.0% |
| old | expert | even | clear | 4 / 5 / 20 | 8.09 | 34% | clinker 395, warden_charge 127, warden_touch 102 | 1.12, 1.67, 2.71 | 0.2% |
| old | novice | even | clear | 2 / 4 / 6 | 4.04 | 41% | clinker 388, warden_charge 170, warden_touch 129 | 1.19, 1.74, 2.73 | 0.0% |

## B. 1-2 hit enemies made dangerous again (average bot)

| Variant | Bot | Build | Policy | Depth p10 / median / p90 | Mean | Warden share of deaths | Top causes | Min per dungeon (D1, D3, D5) | Stuck |
|---|---|---|---|---|---|---|---|---|---|
| cap8 | average | even | clear | 7 / 41 / 41 | 31.84 | 14% | clinker 174, spark 23, warden_charge 21 | 0.99, 1.5, 2.52 | 0.0% |
| dmg133 | average | even | clear | 4 / 7 / 41 | 12.82 | 18% | clinker 458, warden_charge 68, cinderling 67 | 0.99, 1.5, 2.51 | 0.0% |
| dmg75 | average | even | clear | 41 / 41 / 41 | 39.15 | 14% | clinker 46, unknown 8, flicker 4 | 0.99, 1.5, 2.52 | 0.0% |
| fewer1 | average | even | clear | 8 / 41 / 41 | 34.0 | 21% | clinker 144, warden_charge 26, warden_touch 18 | 0.93, 1.4, 2.27 | 0.0% |
| more1 | average | even | clear | 5 / 41 / 41 | 28.11 | 11% | clinker 230, cinderling 35, flicker 29 | 1.07, 1.6, 2.72 | 0.0% |
| more2 | average | even | clear | 4 / 30 / 41 | 24.44 | 14% | clinker 269, spark 46, warden_charge 44 | 1.12, 1.71, 2.94 | 0.0% |

## C. Stat builds (average bot, game as shipped)

| Variant | Bot | Build | Policy | Depth p10 / median / p90 | Mean | Warden share of deaths | Top causes | Min per dungeon (D1, D3, D5) | Stuck |
|---|---|---|---|---|---|---|---|---|---|
| base | average | bruiser | clear | 29 / 41 / 41 | 38.47 | 5% | clinker 79, unknown 22, spark 17 | 0.99, 1.54, 2.1 | 0.0% |
| base | average | dex | clear | 4 / 4 / 5 | 4.45 | 5% | clinker 633, flicker 118, cinderling 113 | 0.99, 1.76, 2.42 | 0.0% |
| base | average | even | clear | 7 / 41 / 41 | 31.28 | 12% | clinker 194, cinderling 28, spark 26 | 0.99, 1.5, 2.52 | 0.0% |
| base | average | grd | clear | 5 / 8 / 12 | 8.28 | 24% | clinker 437, warden_charge 125, flicker 79 | 0.99, 1.89, 2.84 | 0.0% |
| base | average | nodex | clear | 41 / 41 / 41 | 39.51 | 8% | clinker 34, unknown 14, cinderling 4 | 0.99, 1.55, 2.52 | 0.0% |
| base | average | random | clear | 5 / 41 / 41 | 28.27 | 12% | clinker 236, emberwing 39, cinderling 29 | 0.99, 1.72, 2.53 | 0.0% |
| base | average | str | clear | 7 / 11 / 14 | 10.89 | 29% | clinker 491, warden_charge 147, spark 94 | 0.99, 1.48, 2.0 | 0.0% |
| base | average | tank | clear | 18 / 23 / 28 | 22.93 | 0% | clinker 12, spark 2, unknown 1 | 0.99, 1.88, 2.84 | 4.3% |
| base | average | vit | clear | 15 / 18 / 20 | 17.17 | 19% | clinker 268, spark 190, cinderling 88 | 0.99, 1.9, 2.84 | 0.6% |

## D. Rushing to the boss (average bot)

| Variant | Bot | Build | Policy | Depth p10 / median / p90 | Mean | Warden share of deaths | Top causes | Min per dungeon (D1, D3, D5) | Stuck |
|---|---|---|---|---|---|---|---|---|---|
| base | average | even | rush | 4 / 10 / 41 | 17.48 | 17% | clinker 120, warden_charge 22, spark 15 | 1.02, 1.43, 2.46 | 3.3% |

## E. The Warden (average bot)

| Variant | Bot | Build | Policy | Depth p10 / median / p90 | Mean | Warden share of deaths | Top causes | Min per dungeon (D1, D3, D5) | Stuck |
|---|---|---|---|---|---|---|---|---|---|
| boss150 | average | even | clear | 6 / 41 / 41 | 29.74 | 26% | clinker 185, warden_charge 43, warden_touch 36 | 1.09, 1.63, 2.65 | 0.0% |
| stagger150 | average | even | clear | 7 / 41 / 41 | 31.73 | 8% | clinker 194, flicker 21, ashmaw 19 | 0.93, 1.42, 2.44 | 0.0% |

## F. Maps and pacing (an unkillable expert)

| Dungeon | Minutes (median) | Hits taken |
|---|---|---|
| 1 | 0.98 | 1.4 |
| 2 | 1.52 | 2.4 |
| 3 | 1.49 | 2.6 |
| 4 | 2.34 | 7.7 |
| 5 | 2.46 | 9.1 |
| 6 | 2.71 | 11.0 |
| 7 | 3.14 | 10.3 |
| 8 | 3.21 | 10.8 |
| 9 | 3.76 | 15.3 |
| 10 | 3.8 | 15.7 |
| 11 | 3.59 | 15.2 |
| 12 | 3.98 | 18.6 |
| 13 | 4.0 | 17.6 |
| 14 | 4.15 | 19.1 |
| 15 | 4.29 | 21.2 |
| 16 | 4.31 | 20.4 |
| 17 | 4.39 | 20.9 |
| 18 | 4.48 | 22.9 |
| 19 | 4.47 | 22.9 |
| 20 | 4.39 | 22.9 |

Stuck per dungeon: 0.84%; bot unsticks per dungeon: 1.5; rooms per dungeon: 22.6.

