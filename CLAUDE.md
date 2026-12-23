# Emberdeep: notes for Claude

Arduboy (ATmega32u4) real-time action-adventure dungeon crawler: top-down
sword fighting, dungeon items, a roguelike chain of seeded, procedurally
generated dungeons, each ending in a boss. Entirely original: its own name,
characters, story, art and music; no names, characters, art or music from
any existing game. The sketch is in `Emberdeep/`; it needs only the Arduboy2
library and runs on an original (non-FX) Arduboy. User-facing docs:
`README.md`. Design and phases: `docs/DESIGN.md`.

The tooling and engine pieces were copied (not shared) from the user's
earlier game ZabArduMaze (github.com/Zabin/ZabArduMaze, `main`). Don't
change that repository.

## Hard limits (check after every game change)
- Flash 28 672 B usable (the bootloader is at 0x7000). Now 28 544 B
  (level screen asks before the dungeon, with a pop-up 28 544 B; three players, boss away from the door, no bomb on pause 28 372 B; stats to 99, flat points 28 212 B; dodge by dice 28 256 B; four skill tiers 28 254 B; effects on both pins and no music 27 742 B; skills, two-voice sound 27 864 B, floor themes, no boot logo; refactor 25 804 B:
  own text on Arduboy2Base, tables in flash, shared helpers;
  before it 28 046 B with button hints; smaller run save 27 944 B; Guard half-cancel 27 960 B, weaker heals; quarter-heart hits 27 978 B; early-floor pace 27 936 B; quarter hearts, stat perks, crowds 27 780 B; phase 7 with the boss door 27 398 B; phase 7 tuning 27 328 B; phase 6 27 234 B; phase 5 25 296 B; phase 4 23 348 B; phase 3 20 876 B; phase 2
  16 866 B; phase 1 11 356 B, mostly Arduboy2 and the USB core). About
  0.1 KB is left. Avoid 32-bit maths (it pulls in library code), and
  Arduboy2 calls that bring their own routines (drawRect, drawCircle,
  drawFastHLine, the Arduboy2 class's text): use `box()`, `ring()` and
  `fillRect` in render.cpp and `EmberBoy` (text.h).
- RAM 2 560 B. Data + bss 1 798 B now, of which 1 024 B is the screen
  buffer; lowest stack seen 656 B free. Constant tables go in flash:
  mark them `ROM` and read them with `romU8`/`romS8` (config.h); a plain
  `static const` array is copied into RAM. **RAM is the tight budget.** No heap, no recursion, all memory
  static. 10 enemies (13 B each, `MAX_ENEMIES`) and 6 sparks.
- `tools/build_hex.sh` (default sketch `Emberdeep`) builds
  `build/Emberdeep/Emberdeep.hex` with the Arduino IDE's Leonardo flags and
  prints the sizes.
- No floats anywhere: movement is fixed point. Don't call
  `BeepPin1::freq()` with a run-time value: it takes a float and pulls in
  about 1 KB of float code. Pitches are compile-time counts: `HZ()` and
  `PITCH[]` in `feedback.cpp`. Pin 1 (BeepPin1, Timer 3) counts at 1 MHz,
  pin 2 (BeepPin2, Timer 4) at 62.5 kHz: count = clock / Hz - 1.
- Don't use Arduino `random()`: use `fxRand()` for effects. Keep effects off
  the map PRNG (`rngNext` in `dungeon.cpp`), or seeded runs stop being
  reproducible.
- EEPROM: three players (`saveSlot`, `SLOTS`), 32 B each from 0x1E0
  (player 1 at 0x1E0, 2 at 0x200, 3 at 0x220; the last player chosen at
  0x1EF): `SaveData` (7 B) at the slot start and `RunSave` (11 B now,
  magic 'U'; keep it under 16 B) 16 B on. Reads and writes go through
  avr-libc's `eeprom_*_block` (smaller than `EEPROM.get/put`; the mock
  has them). ZabArduMaze uses 0x1B0-0x1D2; don't overlap it.

## Budget (rough, from the brief)
- Flash: carried-over engine pieces about 8-10 KB; physics, combat and
  generator about 8-10 KB; about 8 KB for enemies, items, bosses and art.
- RAM: only the room graph of a dungeon is stored (about 64 B for 8x8);
  each room's tiles (28 B) are rebuilt from the seed on entry.

## Tests (run them all before committing a game change)
- `make -C test balance`: balance tables (not a pass/fail test).
- **Monte Carlo** (`docs/PLAYTEST.md`): `tools/mc_run.sh` (about half an hour on 4 cores;
  `RUNS=200` quick) builds variants of `test/montecarlo.cpp` with tuning
  knobs (`TUNE_*` in `config.h`, `BOSS_STAGGER`; the defaults compile to the
  same code) and writes `build/mc/report.md`/`report.json`;
  `tools/mc_dashboard.py build/mc` writes the dashboard's data files.
  `tools/playtest_page.py build/mc` (needs matplotlib) rewrites
  `docs/playtest/`, the playtest dashboard linked from the README: rerun
  and commit it after any game or tuning change. README screenshots are
  `docs/img/screens.png`, made by `tools/montage.py` from `make -C test
  sim` shots (the command is in the commit that added it); remake it when
  the screens change.
  `test/mc --replay SEED --bot average` traces one run (`MC_BOSS=1` adds
  Warden frames). `make -C test mc_check` runs a few bot runs under ASan.
- `make -C test`: desktop unit tests (map PRNG, `floorSeed`, tile packing,
  room BFS, movement, sword, spin, shield, i-frames, death, and a 200 000
  frame random-play fuzz with wall, telegraph and replay invariants), with
  ASan and UBSan; the fuzz walks whole dungeons. Generator over 3 000
  seeds: determinism, shape, solvability in any gate order, doors reachable;
  entering every room at every door; locks, doors, boss stairs; each
  enemy type's mechanics; stat curves, points, damage scaling, bombs; the
  Warden (each attack, armour, chain length, telegraphs over long fights). The
  fuzz (random stats, bomb taps) checks every attack follows its type's
  full telegraph.
- `make -C test sim`: the whole sketch against `test/mock/` (a mock of
  Arduboy2, EEPROM and pgmspace). Screenshots go to `test/shots/` (the mock
  uses its own small font).
- `make -C emulator test`: the real .hex in Ardens (headless runner
  `emulator/runner/ardurun.cpp`, scripts in `emulator/tests/`; `save-wav`
  records the speaker, 50 kHz). Ardens carries a local patch
  (`emulator/ardens-timer4-toggle.patch`, applied by `fetch_ardens.sh`) so
  speaker pin 2 toggles as on the chip. The 3
  scripts must PASS. Command list at the top of `ardurun.cpp`. A blank
  emulated EEPROM reads 0xFF.
- `make -C emulator web-test`: the browser player as one HTML file in
  `build/web/emberdeep-emulator.html`, checked in headless Chromium.

## Code map
- `Emberdeep.ino`: state machine (title, intro, play, pause, dead, level
  up: points from `gamePointsEarned()` at the stairs, spent with
  `gameRaiseStat()`), title
  menu with seed entry, `titleWait` (in Arduboy2, `pressed()`
  reads the pins live but `justPressed()` uses the state polled at frame
  start, so the title ignores buttons until all are released).
- `config.h`: room size, tiles, directions, `FP` (positions are 1/16 px),
  `BTN_*` (Arduboy2's bit values). Pure C++, no Arduboy headers.
- `dungeon.*`: room storage (2-bit tiles, 16x7), map PRNG, `floorSeed()`,
  room BFS (`roomReach`, queue in `scratch`), `moveBody()` (fixed-point
  move with tile collision in 1 px steps, optional corner nudge).
  Generator: `rooms[64]` (doors + kind), `roomFlags[64]` (east/south gate,
  visited, taken, cleared), `generateDungeon()` (tree from the start room,
  boss farthest, gates on the main path, each opener in the region before
  its gate, loops only inside a region; working arrays in `scratch`).
  `buildRoom()` rebuilds a room's tiles from `roomSeed()` (templates hall,
  pillars, pits, arena keep row 3 and columns 7-8 clear; a closed gate is
  a `T_BLOCK` door).
- `game.*`: run state (keys and big key per dungeon; bomb bag, bombs,
  `stat[4]` (Strength, Dexterity, Vitality, Guard), points per run (3 a dungeon, 4 with a full clear, `gamePointsEarned()`); stats cap at `STAT_MAX` 99; endless, `dungeon` up to 255). Stat curves:
  `statBonus(s, full) = full*s/(s+24)`, and `statFast` (s+8) for perks felt
  early. Perks: Str damage, knockback, daze, kill heal; Dex speed, charge,
  swing (`heroSwingLen`), dodge (a roll on the map PRNG in `heroHurt`); Vit
  hearts (1 per 2 points), regeneration; Guard damage cut, i-frames, block riposte. Hero HP
  `game.hp` is in quarter hearts (`HP_HEART`, `gameFullHp()`, `gameHeal()`);
  enemy damage and HP are in quarters too
  (sword 4, `heroDamage()` uint16). Scaling: `gameExpected()` (q = dungeon - 1, points
  per stat an even build has, not capped), `enemyScale()` (HP x scale / 8),
  `enemyDamage(base)` (base 1 q, 2 for Clinkers and the Warden, times
  (32+6q-3 Guard)/32: a matching Guard cancels half the growth). Vitality
  adds a heart every 2 points; kill heal and regen are statFast(s, 2). Balance target,
  kept by a host test: an even build needs 1-2 swings per Cinderling and
  survives 5+ base-2 hits;
  `make -C test balance` prints the tables. Skills (`Skill`, `hasSkill`,
  `skillAt`: four per stat, `SKILL_TIERS`, at 3, 8, 16 and 24 points) hook into hero.cpp
  (Dash: `hero.dash`, double tap in `DASH_TAP` frames; Shockwave's
  `SHOT_OURS` sparks on a spin; Flurry, Whirl, Quickstep, Quake's
  `heroSpinR`, Second Wind, Steadfast), game.cpp (Sunder, Barge's
  `enemyShove` while dashing, Last Stand in `heroDamage`, Reflect's
  `SHOT_OURS` sparks, Spark Ward, Feast, Bastion in `shieldCovers`) and
  enemies.cpp (Hearty); names and texts in render.cpp `SKILL_TEXT`; the
  HUD's `SPR_WIND` shows Second Wind ready. Bombs: a B tap under
  `HOLD_PAUSE` frames (`updateBomb`), 24x24 blast, opens cracked walls (the
  only way), the bag returns to the item room when bombs run out.
  `gameEnterDungeon()`,
  `gameEnterRoom(i, door)` (hero just inside that door; key/item/big key
  pickup; enemies by template unless the room is cleared);
  `gameUpdate(buttons)` runs a frame: hero, gate pushing (`PUSH_OPEN`
  frames), enemies, combat (sword hits, shield blocks, contact damage),
  pickups, boss-room stairs (`PLAY_NEXT`), room exits, hit-stop.
- `hero.*`: movement, facing, swing (three 8x8 arc phases), charge and spin
  (24x24), knockback (`knockVel`/`knockDecay`), i-frames, `heroHurt`.
- `enemies.*`: `Enemy` (13 B), `Shot` (7 B, 6 sparks) and `Pickup` (4 B)
  arrays. Every type runs wander -> telegraph ("!") -> attack (`ES_LUNGE`)
  -> rest: Cinderling (lunge in line), Flicker (flies, aimed spark),
  Emberwing (flies, 8-direction dive), Clinker (armour on its facing side,
  `enemyArmoured`; 24x24 slam; stunned in rest), Ashmaw (static, four
  sparks). Flyers cross pits (`moveFly` in dungeon.cpp). Kills drop hearts (1 in 10). Rooms hold 4-6 enemies + dungeon/3, up to 10.
  `pace(d1, d9)` in enemies.cpp scales speeds, sight, rests and hesitation
  from dungeon 1 to 9. Type mix per dungeon in `spawnEnemies` (game.cpp); the shield covers the
  facing and its two diagonals (`shieldCovers`).
- `boss.*`: the Kiln Warden (`Boss`, 14 B; 12x12 hitbox, 16x16 sprite):
  walk -> telegraph (`attack` picks charge, spark fan via `fireShot`, or
  slam) chained 1 + dungeon/8 times (max 3) -> stagger (the only time the
  sword hurts, `bossHit`; bombs always). HP `5 * enemyScale()` (40 in dungeon 1). Spawned
  instead of enemies in the boss room (`bossSpawn(at)`: in the middle, or at the far end and 32 px left when entered by the top or bottom door, so it can't touch the hero at once); combat in game.cpp.
- `text.*`: `EmberBoy`, the `arduboy` object: Arduboy2Base plus setCursor,
  setTextSize, print (char, F string, unsigned) and `printAt`, drawing
  ASCII 32-90 from `font.h` (generated by `tools/gen_font.py` from
  Arduboy2's font) with the same look.
- `render.*`: sprite/entity helpers, `box()` and `ring()` outlines, floor
  marks (`FLOOR_MARKS`: theme by dungeon, placed by a tile hash), `hint()` (bottom-row button hints), two-frame animation, HUD, pause screen,
  logo with a flickering spark.
- `feedback.*`: LED, shake, flash frame, banner, toast, `fxRand`, and
  sound. No music in play (the user's choice): effects on both pins
  (`SFX[]`: start count, slide `count >> n` a frame, frames,
  NOISE/WARBLE, PIN2, priority; one channel per pin in `chan[]`, so an
  event layers a bright pin-1 sound over a low pin-2 one; telegraphs and
  lunges on pin 2) and short jingles on pin 1 (`fbJingle(JG_*)` and
  pickups: one byte a note, 3-bit length into `LEN`, 5-bit pitch into
  `PITCH` (E2-A#4), a first byte that shifts the octave; `END`), plus the
  bomb fuse tick and low-health beep in `fbFrame`. `fbToggleSound()`.
  The charge glow on the LED.
- `save.*`: three player slots (`saveSwitch()`, left/right on the title's START row, shown as <P1>), each an EEPROM save (best dungeon, runs, last seed) and the suspend save
  (dungeon, max hearts, stats, points, bombs; the seed is `save.lastSeed`, hearts start full) written at each dungeon
  start, deleted on death or quit.
- `logo.h` is generated by `tools/gen_logo.py`; `sprites.h` by
  `tools/gen_sprites.py` (style rules at its top). Edit the generators, then
  run them; don't edit the headers.

## Working conventions
- Branch `claude/magical-volta-tp35c0` (PR Zabin/ZabArduDungeonCrawler#1,
  phases 1-7 and tuning, is merged; later work goes in a new draft PR from
  the same branch, restarted from `main`). Commit and push each finished
  piece and keep the PR description up to date (REST only:
  `gh api -X PATCH repos/Zabin/ZabArduDungeonCrawler/pulls/N`).
- Prefer cutting corners over gold-plating, but it must really run on an
  Arduboy, and every cut corner goes in the README's "Known shortcuts".
- Check flash and RAM after every game change. Check visual changes in
  emulator screenshots (`build/shots/`).
- Ask the user before publishing anything new outside the repository.
  Published: the browser player, artifact "Emberdeep Emulator"
  (slug 54327119-435b-4619-80b0-6ae2c412f643), four-skill-tier build; and the
  Monte Carlo dashboard, artifact "Emberdeep Monte Carlo Playtest" (slug
  98e34c95-d541-4f2c-97ff-bbc9b7bf42c3, a Data-type dashboard: upload the
  four `build/mc/dash/*.json` with upload_asset, then point
  `datasets/<name>` at the new urls with db_write; the page is
  `files/index.html` in its store, a copy in `docs/mc_dashboard.html`). The
  user approved it; update its data when the results change. Standing
  permission from the user: republish it from
  `build/web/emberdeep-emulator.html` (after `make -C emulator web-test`)
  whenever a new feature or phase is ready for a play test, without asking.
- The user builds in the Arduino IDE on Windows and plays on an original
  Arduboy.
