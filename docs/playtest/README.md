# Emberdeep: playtest dashboard

Monte Carlo bots on commit `55d717f`, 2026-12-22, 1,000 runs per row. Made by `tools/mc_run.sh` then `tools/playtest_page.py build/mc`. Every table is in [report.md](report.md); what the numbers mean and what changed because of them is in [../PLAYTEST.md](../PLAYTEST.md). The bots see the whole map and never use the spin attack, so use the numbers to compare versions of the game, not to predict how a person will do.

## At a glance

| Bot | Dungeon reached: p10 / median / p90 | Warden's share of deaths | Minutes in dungeon 1 | Stuck dungeons |
|---|---|---|---|---|
| novice | 4 / **9** / 40+ | 18% | 1.03 | 0.0% |
| average | 7 / **40+** / 40+ | 12% | 0.99 | 0.0% |
| expert | 9 / **40+** / 40+ | 10% | 0.98 | 0.4% |

The bots stop at dungeon 40, so 40+ means the run was still going there. The mean counts those runs as 41, so it understates them.

## How deep runs get

![Share of runs still going at each dungeon, per bot](survival.png)

## What ends runs

![Causes of death for the average bot](causes.png)

## Stat builds

![Dungeon reached by stat build](builds.png)

## Tuning experiments (average bot)

| Change | Median dungeon | Mean | Warden's share of deaths |
|---|---|---|---|
| As shipped | 40+ | 31.28 | 12% |
| At most 8 enemies a room (10 now) | 40+ | 31.84 | 14% |
| Enemies deal 1.33x damage (a full heart in dungeon 1, as before) | 7 | 12.82 | 18% |
| Enemies deal 0.75x damage | 40+ | 39.15 | 14% |
| 1 fewer enemy per room | 40+ | 34.0 | 21% |
| +1 enemy per room | 40+ | 28.11 | 11% |
| +2 enemies per room | 30 | 24.44 | 14% |
| Rush to the boss | 10 | 17.48 | 17% |
| Warden 1.5x HP | 40+ | 29.74 | 26% |
| Warden dazed 2.5 s (was 1.5 s) | 40+ | 31.73 | 8% |

## Pacing

![Minutes per dungeon](pacing.png)
