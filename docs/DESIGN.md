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
5. **Items and progression:** bombs (from ZabArduMaze's `bombs.cpp`), one or
   two more items; stat points per dungeon, the level-up screen, moves
   (see above). The shop and the
   currency are paused.
6. **Bosses:** one per dungeon.
7. **Polish and playtest numbers:** title and logo, tunes, map, save; a
   Monte Carlo of the generator and practical combat stats.
