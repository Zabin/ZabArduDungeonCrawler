# Monte Carlo playtest

Scripted bots play seeded runs through the real game code
(`test/montecarlo.cpp`), sending the same button bytes a player would.
`tools/mc_run.sh` runs every experiment (about 3.5 minutes on 4 cores;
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

## Findings (first batch, 1 000 runs per configuration)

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

## Suggested next tuning (for you to decide)
- Enemy HP x 0.5 (1-2 swings, as you asked) and the Warden's HP x 0.5;
  then let groups bring the danger: more enemies in the arena template, or
  faster warnings deep down, rather than more HP.
- Make Dexterity and Strength pull their weight (for example Dexterity also
  shortens the swing, Strength adds knockback), or Vitality's +1 heart per
  point outruns everything.
- Damage in half or quarter hearts too, so damage can grow before dungeon 11.

## Bot limits seen
- The expert bot gets stuck in about 2-5 % of deep dungeons in the
  unkillable run: knockback out of a door resets a room's enemies, and with
  8 enemies it can lose that room for minutes. The others almost never.
- Rush policy: 4 % of dungeons stuck (its route planning skips rooms it
  still needs).
