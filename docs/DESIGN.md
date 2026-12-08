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

## Upgrades
- Heart containers from bosses.
- Sword and shield levels.
- Dungeon items carry over within a run.
- A currency (name to be chosen) spent at a shop between dungeons.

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
4. **Enemies:** 4-6 types with telegraphs.
5. **Items and progression:** bombs (from ZabArduMaze's `bombs.cpp`), one or
   two more items, the shop, upgrades.
6. **Bosses:** one per dungeon.
7. **Polish and playtest numbers:** title and logo, tunes, map, save; a
   Monte Carlo of the generator and practical combat stats.
