# Emberdeep: design

A real-time action-adventure dungeon crawler for the original Arduboy:
top-down sword fighting and dungeon items, in a roguelike chain of
procedurally generated dungeons. Original name, characters, story, art and
music.

## Run structure
- A chain of dungeons. Each dungeon ends in a boss.
- Permadeath, with a suspend save at each dungeon start so the player can
  switch off between dungeons.
- Seeds can be entered and shared on the title screen.

## Dungeons
- A grid of rooms; each room is one screen (16x7 tiles of 8 px, plus a HUD
  row), with a scroll or flip between rooms.
- Only the room graph is stored (about 64 B for an 8x8 grid). Each room's
  tiles are rebuilt from the seed when the player enters it.
- A spanning tree of rooms, plus a few loops.
- Small keys open locked doors; each key is reachable before its door.
- One dungeon item per dungeon opens the way on (e.g. bombs for cracked
  walls).
- A big key opens the boss room.
- Room templates: open hall, pillars, pits, enemy arena, item room.

## Combat
- Smooth movement in fixed point; no floats.
- Sword swing with a short arc hitbox; a charged spin attack.
- A shield that blocks from the front.
- Knockback on both sides and invulnerability frames.
- Enemies telegraph their attacks.

## Endless run and stats (the user's call)
- **Endless:** dungeons go on (up to 255) until you die. The score is the
  deepest dungeon (already in the save as `best`). No victory screen.
- **Stats** (four; Luck was dropped), one byte each, level 0-99, raised on a level-up screen at
  the stairs. Integer formulas; stats that would break the game approach
  a cap instead of growing forever:
  - **Strength:** damage x (8 + S) / 8 (bombs too). Damage and HP are
    in quarters (a sword hit is 4), so every point counts.
  - **Dexterity:** speed, swing and charge approach about 2x faster:
    bonus = full x D / (D + 24).
  - **Vitality:** max hearts = 3 + V/2 (the HUD switches to "heart 12/15"
    above 4).
  - **Guard:** each point takes 3/32 of a base hit off the depth growth
    (never below the base); longer invulnerability after a hit.
- **Stat points are flat:** each dungeon gives 3 points, 4 with a full
  clear (every room cleared before the stairs). No XP, so no farming.
  All four stats reach 99 by about dungeon 100 with full clears.
- **Enemies scale with depth** against q, the points a hero who spread
  them evenly would have in each stat by dungeon N (N - 1, not capped, so
  enemies keep growing after the stats top out):
  - HP x (8 + q + N/2) / 8, which follows the Strength damage bonus, so for an
    even build a Cinderling takes 1-2 swings to dungeon 100;
  - damage in quarter hearts: base (1, or 2 for Clinkers and the Warden)
    x (32 + 6q - 3G) / 32, so the even hero's Guard cancels half the
    growth: the even hero's hits grow by about 3/32 of a base hit a
    dungeon (a base-1 hit is 1 quarter in dungeon 1, 3 in dungeon 30).
  - Specialists trade: all Strength dies in 1-2 hits deep down.
    `make -C test balance` prints the tables; a host test keeps the
    even build in its band.
- Everything the hero carries goes in the suspend save (`RunSave`, under
  32 B: 5 stats, unspent points, hearts, bombs).
- Later, maybe: moves from bosses (dash, sword beam, shield bash), the
  shop and a currency.

## Phases
1. **Setup** (done): starter kit copied from ZabArduMaze; title, logo, tune,
   save, one placeholder room; .hex, sim, emulator and browser pipelines.
2. **Vertical slice** (done): one hand-made room, smooth movement, sword
   with charged spin, passive front shield, the Cinderling (telegraphed
   lunge), hearts, knockback, i-frames, death and retry.
3. **Dungeon generator** (done): 8x8 room graph grown as a tree from the
   start room, boss in the farthest room behind a boss door; small-key
   locks and one cracked wall on the main path, each opener in the region
   before its gate (so no softlocks and no wasted keys); a few loops inside
   regions; four room templates; room-to-room travel, gate pushing, the
   pause map, boss-room stairs to the next dungeon. Desktop tests over
   3 000 seeds for determinism, solvability in any order and reachability.
4. **Enemies** (done): Flicker (aimed sparks, flies), Emberwing (dives,
   flies), Clinker (front armour, ground slam, stunned after), Ashmaw
   (static, four-way sparks), with the Cinderling; each telegraphs. Sparks
   (6 at most) are blocked by the shield and cut by the sword. The mix
   widens with each dungeon.
5. **Items and progression (MVP)** (done): bombs (the bag in the item
   room, B tap, blast opens cracked walls), the four stats 0-99 with the
   curves above, 3 points a dungeon (+1 full clear), the level-up screen,
   enemy scaling with depth, an endless run; all in the suspend save.
   Tuned in phase 7 (below).
6. **Bosses (MVP)** (done): the Kiln Warden in every boss room; charge,
   spark fan and slam, each with its own telegraph; chains of 1-3; armour
   except while staggered; bombs always hurt; HP 80 x (8 + q + N/2) / 8
   in quarters (20 swings at every depth for an even build).
7. **Polish and playtest (MVP):** tuning done (quarter damage, scaling
   against an even build, a room-count overflow at dungeon 85+ fixed);
   Monte Carlo playtest bots and a results dashboard (`docs/PLAYTEST.md`),
   which found knockback throwing the hero out of the boss room (the door
   now shuts during the fight) and the Warden ending most runs; the tuning
   it suggests waits on your call and a full run on a real Arduboy.
   Released as version 1.0 on Dec 22 2026, with the seventh Monte Carlo
   batch in `docs/playtest/`.

## MVP plan
Goal: a complete, fair endless run, inside the flash that is left
(about 5.3 KB after phase 4). Everything else waits in "After the MVP".

**The run:** endless (see "Endless run and stats"); the title shows runs
and the best dungeon.

**Phase 5, items and stats (about 1.8 KB):**
- **Bombs** replace the ember charge as the dungeon item (adapted from
  ZabArduMaze's `bombs.cpp`): the bomb bag lies in the item room; a B tap
  drops a bomb (hold B still pauses); after a short fuse it explodes,
  hurting enemies and the hero, and opens a cracked wall it touches. Up to
  9 bombs, shown in the HUD; enemies sometimes drop bomb refills. The bag
  carries over to the next dungeons.
- **Stats and the level-up screen:** Strength, Dexterity, Vitality and
  Guard, 0-99 each, with the formulas and points above; enemies scale
  with depth.
- The suspend save keeps the stats, unspent points and bombs.

**Phase 6, one boss (about 1.5 KB):** the Kiln Warden, a 16x16 boss with an
HP bar, in every boss room, stronger each dungeon (HP, speed, and how many
attacks it chains). Its three telegraphed attacks reuse what exists: a
charge across the room (like a lunge), a spark fan (like Flickers'), and
a slam ring (like a Clinker's), with a short stagger after each where it
can be hit. Beating it drops the stairs.

**Phase 7, finish (about 1 KB, plus a reserve):**
- Tuning pass with numbers: enemy and boss HP against hero damage per
  dungeon (with typical stat builds), warning times, drop rates; a desktop
  Monte Carlo of the run to check the difficulty curve stays playable
  deep into an endless run.
- A check on your Arduboy: build in the Arduino IDE, play a full run.
- Docs: README play guide, Known shortcuts.
- If flash runs out: trim strings, merge similar sprites, share enemy code.
  (Done since: the game's own text on Arduboy2Base, tables in flash, and
  `beginDoFirst()` without the boot logo, which keeps the flashlight and
  system buttons.)

## After the MVP
- Done: skills (four per stat at 3, 8, 16 and 24 points, with Dash, Barge,
  Shockwave, Last Stand and Spark Ward; Crush dropped), sweep effects layered on
  both speaker pins (no music under play, by choice), floor themes per
  dungeon.
- Moves from bosses: dash, sword beam, shield bash.
- A different boss every few dungeons.
- More items (a second dungeon item), the shop and a currency.
- Falling into pits, scrolling room transitions, room memory for
  half-cleared rooms, more room templates and enemy types.
