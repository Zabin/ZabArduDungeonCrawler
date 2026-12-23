# Monte Carlo playtest

Scripted bots play seeded runs through the real game code
(`test/montecarlo.cpp`), sending the same button bytes a player would.
`tools/mc_run.sh` runs every experiment (about half an hour on 4 cores;
`RUNS=200` for a quick pass) and writes `build/mc/report.md`;
`tools/mc_dashboard.py` writes the dashboard's data files. The modelled-on
setup is ZabArduMaze's (`test/montecarlo.cpp` there).

## The bots
- They see the whole dungeon map, path-find over the room graph and inside
  rooms, fight with the sword and the shield, bomb cracked walls, pick up
  keys, items and hearts (when hurt), and spend points by a build.
- Skill: reaction delay before they answer an enemy's warning (novice 24
  frames, average 12, expert 4), warnings missed (30 %, 10 %, none), and
  random fumbles (novice and average).
- They don't use the spin attack, or bombs in a fight. People should do
  better against groups and the Warden.
- After 10 s with no progress they move at random for a moment (a person
  would try something else); a dungeon not done in 12 minutes is "stuck".
- Treat them as a yardstick between versions of the game, not as how people
  will do. Your own run on the Arduboy says which bot matches you.

Debug one run: `test/mc --replay SEED --bot average` prints room changes,
hits, kills and a status line every second (`MC_BOSS=1` adds every Warden
frame). `--immortal` keeps the hero alive, for maps and pacing.

## The current build (seventh batch, Dec 22 2026)

The whole `tools/mc_run.sh` set, 1 000 runs per row, on `main` at
`55d717f` (after stats to 99 with flat points, dodge by dice, four skill
tiers and the level-up screen). Charts and every table:
[playtest/README.md](playtest/README.md). 40+ means the run was still
going at the bots' cap of dungeon 40.

| Bot (even build) | Median | Mean | p10 / p90 | Still going at dungeon 11 / 30 |
|---|---|---|---|---|
| Novice | 9 | 18.6 | 4 / 40+ | 40% / 32% |
| Average | 40+ | 31.3 | 7 / 40+ | 75% / 69% |
| Expert | 40+ | 32.1 | 9 / 40+ | 85% / 69% |

- **Far easier than the sixth batch** (average median 9 then). 25% of
  average-bot runs end by dungeon 11, and only another 6% from 12 to 30.
- **Builds now swing hard** (mean dungeon, average bot): all but Dexterity
  39.5, Strength + Vitality 38.5, even 31.3, Vitality + Guard 22.9,
  Vitality only 17.2, Strength only 10.9, Guard only 8.3, Dexterity only
  4.5. Points in Dexterity cost the bot depth.
- **Clinkers** cause 56% of the average bot's deaths; the Warden 12%.
- **Knobs** (average bot, median / mean): enemies at 1.33x damage 7 / 12.8,
  +2 enemies a room 30 / 24.4, rushing to the boss 10 / 17.5. The rest
  stay at 40+.

## Guard cancels half, weaker heals (sixth batch)

Damage is base x (32 + 6q - 3 Guard) / 32 quarters, so an even build's
hits grow at half the no-Guard rate (a quarter heart in dungeon 1, half
in 10, 5 quarters in 30). Vitality gives a heart every 2 points; the
kill heal and regeneration top out at a quarter heart. 200 runs each.

| Bot (even build) | Median | Mean | p10 / p90 |
|---|---|---|---|
| Novice | 6 | 6.4 | 4 / 9 |
| Average | 9 | 8.8 | 5 / 11 |
| Expert | 10 | 14.4 | 5 / 41 |

Close to the 10-15 target, a little hard. Clinkers (half a heart a hit
from dungeon 4) cause most deaths. Knobs, average bot: damage x 0.75
median 13, one fewer enemy per room 9, +2 enemies 6, damage x 1.33 6.
Builds: tank (Vitality + Guard) 20, pure Vitality 14, Strength 11, even
9, Guard 9, Dexterity 6. The stuck rate of the tank build (3.9 %) is the
bot losing rooms to knockback, as before.

## Quarter-heart hits (fifth batch)

Enemy hits now cost a quarter heart (half from a Clinker or the Warden),
growing with depth but cancelled by a matching Guard; heart drops 1 in
10. Only experiment A finished (the bots now play to the depth cap of 40,
so the full run outgrew its time limit).

| Bot (even build) | Median | Mean | p10 |
|---|---|---|---|
| Novice | 41 (cap) | 37.0 | 6 |
| Average | 41 (cap) | 39.9 | 41 |
| Expert | 41 (cap) | 40.1 | 41 |

An even build is now close to unkillable: Guard keeps every hit at its
base while Vitality, regeneration and the kill heal keep growing.

## Fixed bots (fourth batch)

The expert bot did worse than the average one. The cause was the bot:
it pinned itself in corners (its fallback pushed into the wall), clanged
a Clinker's armoured front from a doorway (knocked out, the room reset:
89 times in one dungeon), walked out of doors to reach an attack spot
(448 times), and, reacting in 4 frames, defended at every warning
instead of attacking. Now the bots strike a winding-up enemy in reach (a
hit breaks a wind-up), defend only in the last 20 frames, flank awake
Clinkers and keep attack and escape spots off the doorways.

1 000 runs each, game unchanged since the third batch:

| Bot (even build) | Median | Mean | p10 / p90 |
|---|---|---|---|
| Novice | 11 | 13.7 | 3 / 31 |
| Average | 33 | 27.2 | 4 / 41 |
| Expert | 40 | 30.6 | 4 / 41 |

The earlier batches understated the bots (and so overstated the
difficulty). With bots that play well, the game is easy: the average
bot is well past the 10-15 target. Knobs, average bot: +2 enemies per
room median 19, damage x 1.33 median 19, Warden 1.5x HP median 28.
Builds: no Dexterity 35.1, even 27.2, random 24.3, Strength + Vitality
23.6, Vitality + Guard 15.2, pure Vitality 13.2; one-stat Strength,
Guard and Dexterity builds 8.4, 6.8 and 5.2.

## Calmer early floors (third batch)

Enemy pace now grows from dungeon 1 to 9 (`pace()` in enemies.cpp): in
dungeon 1 they see less far, hesitate, charge at 1 px a frame and rest about
2 s. With 1 000 runs each:

| Bot (even build) | Median | Mean | p10 / p90 |
|---|---|---|---|
| Average | 21 | 23.1 | 4 / 41 |
| Expert | 14 | 16.0 | 4 / 40 |
| Novice | 5 | 9.4 | 3 / 22 |

No average-bot run dies in dungeon 1 now, and it loses about 1 heart there.
The whole run got easier, past the 10-15 target: with +1 enemy per room the
median is 11, with damage x 1.33 it is 14. Left as is until a play on the
Arduboy says whether deep floors feel too safe.

: crowds, quarter hearts, stat perks)

1 000 runs per configuration. Depth = the dungeon a run ended in; runs stop
at dungeon 40 ("maxdepth"). As shipped now: enemies fall in 1-2 hits but come
4-6 a room (+1 every 3 dungeons, up to 10), damage is in quarter hearts (3/4
heart in dungeon 1), heart drops 1 kill in 4, and each stat has its perks
(README "Stats").

| Game version (average bot, even build) | Median | Mean | p10 / p90 | Warden share of deaths |
|---|---|---|---|---|
| As shipped | 12 | 17.4 | 3 / 41 | 13 % |
| Previous build (2-4 hits, fewer enemies, 1-heart hits) | 6 | 8.0 | 2 / 17 | 44 % |
| +1 enemy per room | 4 | 10.9 | 2 / 39 | 9 % |
| +2 enemies per room | 3 | 5.5 | 2 / 9 | 7 % |
| 1 fewer enemy per room | 25 | 23.9 | 3 / 41 | 14 % |
| Damage x 1.33 (a full heart in dungeon 1) | 9 | 10.5 | 3 / 21 | 13 % |
| Damage x 0.75 | 41 | 34.9 | 14 / 41 | 3 % |
| Warden 1.5x HP | 6 | 14.2 | 2 / 41 | 24 % |

Novice bot: median 4 (mean 6.0). Expert: median 10 (mean 13.7).

1. **Deaths now come from crowds, not the Warden**: it lands 13 % of the
   killing blows (44 % before). Sparks (Flickers, Ashmaws) are the top
   killer, then Clinkers and Cinderlings: overwhelmed, as intended.
2. **The average player target (dungeon 10-15) is met by the median**, but
   runs split in two: some die early (p10 dungeon 3), and a run that gets
   going snowballs: 1 in 4 average runs reaches dungeon 40. Healing (heart
   drops from crowds, Strength's kill heal, Vitality's regeneration) keeps
   up with the damage deep down. If that feels too easy on the Arduboy, the
   knobs are the heart-drop rate and the kill heal, not enemy HP.
3. **Enemy count is the sharpest knob**: one enemy per room either way moves
   the median from 4 to 25. Damage is the second.
4. **Introducing a type too early makes a wall**: with Ashmaws in dungeon 3
   that dungeon killed 18 % of runs; Clinkers now join in dungeon 4 and
   Ashmaws in 7.
5. **Builds suit play styles, roughly balanced**: even 17.4, Strength +
   Vitality 17.2, no Dexterity 26.2, Vitality + Guard 12.7, pure Vitality
   11.5; one-stat builds (Strength 6.9, Guard 5.5, Dexterity 4.3) are
   weakest. The bot walks and dodges no better with Dexterity, so Dexterity
   should be worth more to a person than to the bot.
6. **Pacing**: an unkillable expert takes 1.1 minutes on dungeon 1, 3.3 on
   dungeon 5, 5.2 on dungeon 10 and about 6 from dungeon 16: inside the
   5-8 minute band from dungeon 10.
7. **Rushing is worse than clearing** (mean 9.1 vs 17.4).
8. The expert bot does slightly worse than the average one now (median 10
   vs 12): it engages more, and in crowds that costs it. A bot limit, not a
   finding about people.

## First batch (the previous build), for the record

Depth = the dungeon a run ended in. Average bot, even build, clearing rooms.

| Game version | Median depth | Mean | 90th pct | Warden share of deaths |
|---|---|---|---|---|
| As shipped | 3 | 2.9 | 6 | 55 % |
| Enemies 1-2 hits (HP 50 %) | 3 | 4.2 | 10 | 68 % |
| Enemies 1-2 hits, Warden half HP | 5 | 7.3 | 15 | 32 % |
| Warden half HP only | 3 | 3.9 | 7 | 27 % |
| Warden dazed 2.5 s (was 1.5 s) | 3 | 3.8 | 7 | 28 % |

The expert bot with 1-2 hit enemies and half Warden HP: median 10, mean
9.7. Target for an average player: dungeon 10-15.

1. **The Kiln Warden is the wall.** It ends more than half of all runs as
   shipped, and 2 in 3 once ordinary enemies are easier. Its charge, its
   touch and its spark fan kill about equally. The slam covers the room's
   whole height (20 px each way in a 40 px tall room), so it can only be
   escaped sideways.
2. **1-2 hit enemies alone don't move the median**: the Warden takes the
   difference. With the Warden at half HP as well, the average bot doubles
   its depth and deaths spread over sparks, Clinkers and Cinderlings.
3. **Two more enemies per room** (with 1-2 hit enemies) bring the danger
   back (mean 2.6): the "overwhelmed" feel works, but deep rooms already
   hold 8, the most the game allows.
4. **Damage x 1.5 changes nothing early**: enemies deal 1 heart until about
   dungeon 11, and 1.5 x 1 rounds back to 1, because damage is whole hearts.
5. **Vitality dominates the builds**: all-Vitality reaches mean 6.0, even
   2.9, all-Dexterity 2.6 (worst). Strength and Guard alone do little for a
   bot. Dexterity may be worth more to a person (dodging), but its value
   looks low.
6. **Pacing is on target**: an unkillable expert takes 1.2 minutes on
   dungeon 1, 3.5 on dungeon 5, 6 on dungeon 10 and 7.7 on dungeon 20,
   inside the 5-8 minute band from dungeon 6 on. Dungeons from 5 on have 24
   rooms.
7. **Rushing is worse than clearing** (mean 2.6 vs 2.9): the full-clear
   point and the heart drops are worth the time.

## Fixed because of the bots
- **Knockback threw the hero out of the boss room**, which reset the
  Warden to full HP. The door now shuts while the Warden lives (+70 B).

## Suggested next tuning (for you to decide, after a play on the Arduboy)
- If deep runs feel too safe: heart drops 1 in 5, or a smaller kill heal.
- If dungeons 2-4 feel too hard: one fewer enemy per room there only.
- The Warden is now a speed bump; give it back HP (1.5x) if it should be
  the climax of each dungeon.

## Bot limits seen
- The expert bot gets stuck in about 2-5 % of deep dungeons in the
  unkillable run: knockback out of a door resets a room's enemies, and with
  8-10 enemies it can lose that room for minutes. The others almost never.
- Rush policy: 4 % of dungeons stuck (its route planning skips rooms it
  still needs).
