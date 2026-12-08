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

## Drops, stats and moves (phase 5)
The shop and the currency are paused (the user's call); progression comes
from drops, RPG-style stats and new moves instead. Proposed, open to change:
- **Stat points, no XP:** 1 point per dungeon, plus 1 bonus point for a
  full clear (every room cleared before taking the stairs). Points are
  spent on a short level-up screen at the stairs. No XP means no farming
  (uncleared rooms respawn), cheaper code, and hero strength per dungeon
  is known, which makes balancing easy. About 8-10 points a run against
  about 20 to max everything, so builds differ. Enemies also drop hearts
  and bomb refills (once you have bombs), by the map PRNG so a seed
  replays.
- **Stats**, raised on the level-up screen, each
  from level 1 to about 5:
  - **Strength:** sword and spin damage, and knockback.
  - **Dexterity:** walking speed, a faster swing, a faster spin charge.
  - **Vitality:** max hearts (3 at the start, up to 8).
  - **Guard:** the shield also stops touch damage from the front, then
    a longer blink of invulnerability after a hit.
  - **Luck:** more and better drops.
- **Moves**, learned from bosses (one per boss, pick one of two): a short
  dash (double-tap a direction), a sword beam at full hearts, a shield
  bash (a blocked lunge stuns the enemy).
- Bombs and other dungeon items carry over within a run.
- Everything the hero carries goes in the suspend save (`RunSave`, under
  32 B: a byte per stat, unspent points, a bit set for moves).
- All in fixed point; enemy numbers (HP, damage) grow with the dungeon so
  stats keep mattering.
- Later, maybe: the shop and a currency (name to be chosen).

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
5. **Items and progression (MVP):** see "MVP plan" below.
6. **Bosses (MVP):** see below.
7. **Polish and playtest (MVP):** see below.

## MVP plan
Goal: a complete, fair run you can finish, inside the flash that is left
(about 5.3 KB after phase 4). Everything else waits in "After the MVP".

**The run:** 5 dungeons. Each ends in a boss; beating the fifth shows a
victory screen and records the win. Death ends the run as now. The title
shows wins next to runs and best.

**Phase 5, items and stats (about 1.8 KB):**
- **Bombs** replace the ember charge as the dungeon item (adapted from
  ZabArduMaze's `bombs.cpp`): the bomb bag lies in the item room; a B tap
  drops a bomb (hold B still pauses); after a short fuse it explodes,
  hurting enemies and the hero, and opens a cracked wall it touches. Up to
  9 bombs, shown in the HUD; enemies sometimes drop bomb refills. The bag
  carries over to the next dungeons.
- **Stat points:** 1 per dungeon, +1 for a full clear, spent on a
  level-up screen at the stairs. Four stats for the MVP: Strength
  (damage), Dexterity (speed, swing, charge), Vitality (max hearts, up to
  8), Guard (touch damage blocked from the front, then longer i-frames).
- The suspend save keeps the stats, unspent points and bombs.

**Phase 6, one boss (about 1.5 KB):** the Kiln Warden, a 16x16 boss with an
HP bar, in every boss room, stronger each dungeon (HP, speed, and how many
attacks it chains). Its three telegraphed attacks reuse what exists: a
charge across the room (like a lunge), a spark fan (like Flickers'), and
a slam ring (like a Clinker's), with a short stagger after each where it
can be hit. Beating it drops the stairs.

**Phase 7, finish (about 1 KB, plus a reserve):**
- Victory screen and the win count in the save.
- Tuning pass with numbers: enemy and boss HP against hero damage per
  dungeon, warning times, drop rates; a desktop Monte Carlo of the run
  (random-play survival per dungeon) to check the difficulty curve.
- A check on your Arduboy: build in the Arduino IDE, play a full run.
- Docs: README play guide, Known shortcuts.
- If flash runs out: trim strings, merge similar sprites, share enemy code;
  last resort, Arduboy2's `boot()` instead of `begin()` (drops the boot logo
  and the flashlight/safe-mode checks, saving about 1 KB).

## After the MVP
- Moves from bosses: dash, sword beam, shield bash; the Luck stat.
- A different boss per dungeon; more dungeons or an endless mode.
- More items (a second dungeon item), the shop and a currency.
- Falling into pits, scrolling room transitions, room memory for
  half-cleared rooms, more room templates and enemy types, more music.
