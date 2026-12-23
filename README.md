# Emberdeep
Arduboy action-adventure dungeon crawler.

A real-time, top-down dungeon crawler for the original Arduboy: sword
fighting, dungeon items, and a chain of seeded, procedurally generated
dungeons, each ending in a boss. Permadeath, with a save point at the start
of each dungeon. The same seed always gives the same dungeons, so seeds can
be shared.

**Version 1.0.** An endless run of dungeons, each
generated from the seed: rooms on an 8x8 map, locked doors and their keys,
a cracked wall to bomb, a boss door and its big key, and stairs down to
the next dungeon. Five kinds of enemy, each with its own warning. Between
dungeons you spend stat points. Every dungeon ends with the Kiln Warden,
stronger each time. Get the game from the
[latest release](https://github.com/Zabin/ZabArduDungeonCrawler/releases/latest):
`Emberdeep.hex` to flash as it is, or the source to build.

![Title, a room of Emberwings, a Clinker's attack, the Kiln Warden's slam, a bomb blast, a themed floor in dungeon 2, the level-up screen, pause and death](docs/img/screens.png)

## Playtest results
Bots play thousands of seeded runs through the real game code. The
[playtest dashboard](docs/playtest/README.md) has the charts and numbers:
how deep each bot gets, what ends runs, what each stat build is worth, the
tuning experiments and how long a dungeon takes; the full tables are in
[docs/playtest/report.md](docs/playtest/report.md) and the findings in
[docs/PLAYTEST.md](docs/PLAYTEST.md). On the current build the average bot
is still going at dungeon 40 in 69% of runs, so deep runs look too safe.

![Share of runs still going at each dungeon, per bot](docs/playtest/survival.png)

## Play
| Button | Action |
|---|---|
| D-pad | Move (smooth, 1 px a frame; corners nudge you round) |
| A | Swing the sword. Keep holding after the swing to charge: the blade blinks and the LED glows orange. Release to spin |
| D-pad into a closed door | Push for a moment to open it, if you have its key |
| B (tap) | Drop a bomb (once you have the bomb bag) |
| B (hold) | Pause: dungeon, seed and the map. A+B while paused quits the run |

On the menus and screens, the bottom row says what each button does. Each
hint starts with a picture of the two buttons as they sit on the Arduboy (A
low on the left, B high on the right) with the one to press filled, and
A's hint is on the left of the screen, B's on the right.

**Fighting:** the swing sweeps an arc in front of you (4 damage); the spin
hits all round you (8 damage). Damage and HP count in quarters, so every
point of Strength adds something. You move at half speed while charging and
keep your facing. Whatever is hit gets knocked back. You have 3 hearts,
lost in quarters (a hurt heart shows only the wedges it has left), and
blink for a second after a hit. Enemies come in crowds but fall fast: the
idea is to feel strong and die from being swarmed or outmanoeuvred.

**Cinderlings** (ember-beetles, 4 HP: one swing) wander and drift toward you. When you
are in line with one and close, it stops, rocks, and shows a "!" for
almost a second, then lunges (1.5 px a frame, 48 px).
Early dungeons are calmer: in dungeon 1 enemies notice you from closer,
hesitate a moment before they wind up, charge and dive slower (1 px a
frame), and rest twice as long after an attack (about 2 s). They pick up
pace every dungeon and reach full speed by dungeon 9. Your **shield** blocks a lunge that comes from the way
you face, while your sword is down; touching a Cinderling's side still
hurts.

**More enemies.** Every enemy warns before it attacks: it stops, rocks and
shows a "!".
- **Flicker** (a floating flame, 4 HP): drifts over pits, then fires a
  spark aimed at you. Your shield blocks sparks from the front (and from
  the diagonals next to it); a sword swing knocks them out of the air.
- **Emberwing** (an ash bat, 2 HP): flits about, hovers when you're close,
  then dives at you. The shield stops a dive from the front.
- **Clinker** (a slag crab, 8 HP): slow, with armour on the side it faces
  (the bar): hits there clang off. Get close and it rears up and slams the
  ground around it (the shield can't stop that), then lies on its back
  with its armour down. Step back, then hit it.
- **Ashmaw** (a stone mouth, 6 HP): doesn't move; opens up, then spits
  sparks in four directions.

Dungeons 1-3 have Cinderlings, Flickers and Emberwings; Clinkers join in
dungeon 4 and Ashmaws in dungeon 7. A room holds 4 to 6 enemies, one more
every 3 dungeons (10 at most), and they get tougher with depth (below).
Any kill drops a heart (or bombs, once you have the bag) one time in
ten. A room you have cleared stays clear.

**Dungeons:** you start in an empty room. Walk through a door to the next
room. Closed doors: a **locked door** (a keyhole) takes one small key; a
**cracked wall** needs a **bomb**; the **boss door** (bars) needs the **big
key**. Each lies somewhere you can reach before its door, so you can't get
stuck or waste a key. Clear the boss room and stairs appear: they take you
to the level-up screen, then the next dungeon with your hearts refilled.
Dungeons grow from 13 rooms to 24, with more locks and more enemies per
room. The run is endless; your best depth is saved.

**Bombs:** the first item room has the **bomb bag** (5 bombs, kept for the
run, up to 9). Tap B to drop one at your feet; it blows up after 1.5 s,
hurting enemies around it and you (1 heart), and opens a cracked wall it
touches. If you run out, the bag comes back to the item room.

**Stats:** at the stairs you get 3 points, or 4 if you cleared every
room. Spend them on the level-up screen (up/down, A raises, B goes on:
a pop-up asks ENTER DUNGEON N?, a second B enters it, A goes back).
Each stat goes from 0 to 99 (the screen says MAXED OUT at 99):
- **Strength** (the bruiser): sword, spin and bomb damage x (8 + Strength) / 8
  (Strength 8 doubles it); hits throw enemies further and daze them longer;
  every kill heals a quarter heart from 8 points.
- **Dexterity** (the duelist): walk faster and charge the spin sooner (up
  to about 2x), a quicker swing (14 frames down to 9), and you dodge a share
  of the hits at random (1 in 4 at 8 points, nearly 1 in 2 at most).
- **Vitality** (the survivor): +1 max heart every 2 points (the HUD shows
  "12/15" above 4 hearts), and slow regeneration from 8 points (a quarter
  heart every 4 s).
- **Guard** (the shield): less damage taken, a longer blink after a hit, and
  a block dazes the attacker and strikes back (half a sword hit at 8 points).

**Skills:** each stat also unlocks four skills, at 3, 8, 16 and 24 points.
The level-up screen shows a star for each one you have and, for the stat
under the cursor, the next skill, when it comes and what it does.

| Stat | 3 points | 8 points | 16 points | 24 points |
|---|---|---|---|---|
| Strength | **Sunder**: hits go through a Clinker's armour | **Quake**: the spin reaches 40 px across (not 24) and throws a shock ring | **Barge**: your dash knocks enemies back and breaks their attack, without hurting them (needs Dash; the Warden is too heavy, you bounce off) | **Shockwave**: a full spin fires four sparks of your own, up, down, left and right, each a sword hit |
| Dexterity | **Dash**: press a direction twice quickly to dash 24 px; nothing can hurt you mid-dash; again after half a second | **Quickstep**: full speed while charging | **Whirl**: walk while spinning | **Flurry**: press A in the second half of a swing to start the next one |
| Vitality | **Hearty**: kills drop something 1 time in 5, not 10 | **Last Stand**: half as much damage again while you are on your last heart | **Second Wind**: once a dungeon, a hit that would kill you leaves a quarter heart; a heart with rays left of your hearts shows it is ready | **Feast**: a heart heals two |
| Guard | **Reflect**: a spark your shield blocks flies back and burns what it meets | **Spark Ward**: while you charge a spin, sparks are blocked from every side | **Steadfast**: hits don't knock you back | **Bastion**: the shield also covers your sides |

The sword hurts the Warden only while it is dazed; bombs any time, and
your own sparks (Reflect, Shockwave) only while it is dazed.

The perks that should be felt early (dodge, kill heals, regeneration, the
riposte) reach half their effect at 8 points; damage reduction, speed and
blink time at 24. The stats aren't meant to be equal: they suit different
ways to play.

Enemies get tougher every dungeon, tuned against a hero who spreads the
points they could have earned evenly over the four stats. Their HP grows
with the Strength such a hero would have, so a Cinderling takes 1 or 2
swings at any depth. A hit costs a quarter heart from most enemies (sparks
included) and half a heart from a Clinker or the Warden in dungeon 1, and
grows with depth. Guard takes half of that growth back if you keep pace
with such a hero, all of it with twice that: a Cinderling's hit is half a
heart in dungeon 10 and 5 quarters in dungeon 30 for an even build, 8
quarters in dungeon 30 with no Guard.
`make -C test balance` prints the tables.

**The Kiln Warden** (the boss of every dungeon): a furnace golem with a
health bar in the HUD. It walks toward you, then warns before each attack
with a "!", and the warning shows which attack comes:
- **rocking side to side:** a charge straight at you until it hits a wall;
- **flashing:** a fan of 3 sparks at you (5 from dungeon 9);
- **hopping:** a slam that hits everything in a ring around it.

The door shuts behind you until the Warden falls. Touching it hurts, and
the shield doesn't stop the Warden. Your sword clangs
off its armour until it has finished its attacks; then it slumps, dazed,
for 1.5 s: that is when the sword bites. Bombs hurt it any time. Deeper
down it chains 2 or 3 attacks before it slumps, warns for less time, and
has more HP (40 in dungeon 1: 10 swings; 95 in dungeon 10). Beat it and the stairs
appear.

**HUD:** Second Wind when ready (a heart with rays), hearts, keys, bombs, the big key, and the dungeon number (the
Warden's health bar in its room).

**Floors:** each dungeon has its own floor, in turn: ember dust,
flagstones, gravel, scorch marks. The marks are scattered by the room, so
every room looks a little different.

**Sound:** no music under play, just effects, on both speaker pins at
once: a bright sound on one over a low body on the other, so a sword hit
is a knock with a thump under it, a kill a crunch and a pop, a hurt a wail
and an oof. The shield thocks, armour rings, a spark knocked away tinks, a
Dexterity dodge swishes, slams and crashes thud. Every enemy has its own
warning sound as it winds up (a chirp, a flare, a screech, a grind, an
inhale, a growl for the Warden) and a whoosh when it lunges or dives; the
Warden's stagger wobbles down, the cue to strike. You also hear sparks
fired, a bomb set and its fuse ticking faster, and a beep when you are
down to your last heart. Short calls mark the title, each new dungeon, the
Warden's room, its defeat, death and the level-up screen. The title's
SOUND row turns sound on or off.

**Map:** the pause screen shows the rooms you have visited, joined at their
doors, with dots for doors you haven't been through. Your room blinks; a
dot inside a box marks the boss room.

**Death:** YOU FELL. A goes to the title, B retries the same seed.

**Title screen:** START (or CONTINUE with a saved run) with the player
(<P1> to <P3>) on the same row, SEED, SOUND (ON, OFF). On the SEED row, A picks a new random seed, B restores the
last seed, and left/right step through seeds so you can share one.

**Players:** three separate saves, so a guest can play without touching
your run. Left/right on the START/CONTINUE row switches; each player has their own
runs, best dungeon, last seed and suspended run, and the title remembers
the last player chosen.

**Save point:** the run (of the current player) is saved each time you enter a dungeon. Switch off
whenever you like; the title then shows CONTINUE: A resumes at the start of
that dungeon with full hearts, B starts a new run instead. Dying or quitting from the pause
screen deletes the save.

## Install on an original Arduboy (not FX)
The game needs no FX flash chip: everything, graphics included, sits in the
32u4's own flash (28 544 of the 28 672 bytes available), so it runs on the
original 2016 Arduboy, on an Arduboy FX and on homemade Leonardo/Pro Micro
builds with the standard pinout.

Use a **data** USB cable (micro-USB on the original). Charge-only cables are
common and show no serial port at all.

### Option 1: build and upload from the Arduino IDE
1. Install the [Arduino IDE](https://www.arduino.cc/en/software) (1.8 or 2.x).
2. In *File > Preferences > Additional boards manager URLs* add
   `https://arduboy.github.io/board-support/package_arduboy_index.json`
   (or MrBlinky's
   [homemade package](https://github.com/MrBlinky/Arduboy-homemade-package),
   which also covers homemade builds and bundles the libraries).
3. *Tools > Board > Boards Manager*: install **Arduboy**.
4. *Sketch > Include Library > Manage Libraries*: install **Arduboy2**
   (by MLXXXp).
5. **Download the whole sketch folder, not just the `.ino`.** The IDE
   compiles every file next to the `.ino`; with the `.ino` alone it stops
   with `game.h: No such file or directory`. Download the source zip from
   the [latest release](https://github.com/Zabin/ZabArduDungeonCrawler/releases/latest)
   and extract it. The folder must stay named `Emberdeep` (the IDE needs
   the folder and the `.ino` to have the same name).
6. Open `Emberdeep/Emberdeep.ino`. The IDE should show a tab for each of
   the 18 files. Choose *Tools > Board > Arduboy*, choose the Arduboy's port,
   and press Upload. With the homemade package, pick *Arduboy* as the board
   and leave the flash-chip option at none.

`arduino-cli` does the same:
```bash
arduino-cli core install arduboy:avr --additional-urls https://arduboy.github.io/board-support/package_arduboy_index.json
```
```bash
arduino-cli lib install Arduboy2
```
```bash
arduino-cli compile --upload -p /dev/ttyACM0 --fqbn arduboy:avr:arduboy Emberdeep
```

### Option 2: upload a prebuilt `.hex`
Download `Emberdeep.hex` from the
[latest release](https://github.com/Zabin/ZabArduDungeonCrawler/releases/latest),
or build it with `tools/build_hex.sh` (it lands in
`build/Emberdeep/Emberdeep.hex`) or with *Sketch > Export compiled Binary*
in the IDE. Then use any one of these:
- **[Arduboy Cloud](https://cloud.arduboy.com/)** in Chrome or Edge: connect
  the Arduboy and flash the `.hex` from the browser.
- **[Arduboy Python Utilities](https://github.com/MrBlinky/Arduboy-Python-Utilities)**
  (`uploader.py Emberdeep.hex`), which handles the bootloader reset itself
  and runs on Windows, macOS and Linux.
- **avrdude** by hand. The Arduboy only listens for an upload for about 8
  seconds after a reset into its bootloader. Opening the port at 1200 baud
  does that reset; the port may come back under a different name:
  ```bash
  stty -F /dev/ttyACM0 1200
  ```
  ```bash
  avrdude -p atmega32u4 -c avr109 -P /dev/ttyACM0 -b 57600 -D -U flash:w:build/Emberdeep/Emberdeep.hex:i
  ```
  On Windows the port is a `COM` port (use the IDE's Serial Monitor at 1200
  baud, or the reset button, to start the bootloader).

### If the upload can't find the Arduboy
- Turn the Arduboy on: it does not appear on USB while switched off.
- If the port never appears, or disappears when the game starts, hold **UP**
  while switching on. This is the Arduboy2 *flashlight* mode: the screen goes
  white and the game doesn't start, but USB stays up, so the upload can go
  through.
- If that fails too, press the reset button on the back (a pin hole on the
  original) just as the IDE starts uploading, so the bootloader is waiting.

### Save data (EEPROM)
The save uses EEPROM `0x1E0`-`0x23F`, 32 bytes per player: player 1 at
`0x1E0`, player 2 at `0x200`, player 3 at `0x220`. Each holds 7 bytes of
records (best dungeon, run count, last seed) and, 16 bytes on, the
suspended run (11 bytes: dungeon, max hearts, stats, points, bombs; the
seed is the last seed above, and hearts start full). The last player
chosen is at `0x1EF`. Player 1 is where the single save used to be, so
an existing save becomes player 1. That leaves
ZabArduMaze's save (`0x1B0`-`0x1D2`) alone, so both games keep their saves
on one Arduboy. Another game that writes the same bytes can wipe it: the
game starts a fresh record when its 2-byte `ED` marker is missing.

## Tests
The game logic is plain C++, so it builds and runs on a desktop:
```bash
make -C test
```
checks the map PRNG (determinism, full period), dungeon seeds, room tile
packing and the room BFS; the generator over 3 000 seeds (the same seed
gives the same dungeon; door counts, keys and locks match; the boss room
is a dead end; every dungeon can be finished whatever order you open the
doors in; every door of every room can be reached on foot); entering every
room at every door (the hero lands on floor, enemies start at least 5 tiles
away and reachable); locks, walking through doors, the boss room's stairs;
stat curves and points, damage scaling (a hero with even stats needs 1-2
swing per Cinderling and survives 5+ hits at every depth), bombs (the blast, cracked walls,
the bag coming back); the Warden (HP by depth, armour until the stagger,
bombs, each attack, chain length, a full warning before every attack over
long fights); each enemy (the Clinker's armour, slam and stun, sparks against the shield
and the sword, the Ashmaw's four sparks, dives, flyers over pits, the enemy
mix per dungeon); movement (speed, walls, diagonals, the corner
nudge), the sword arc and spin, the shield, i-frames and death; and 200 000
frames of random play through whole dungeons checking that nothing ends
up in a wall, that every
attack comes after a full telegraph and that the same presses replay the
same. With AddressSanitizer and UBSan.

```bash
make -C test sim
```
runs the whole sketch against a mock of the Arduboy2 library with scripted
button presses (title, seed entry, start, walk, swing, charge, spin, a
telegraph and a lunge, walking to the next room, a locked door, picking up
a key, each new enemy's warning and attack, a bomb and its blast, the
Warden's three warnings and attacks and its stagger, the stairs and the
level-up screen, pause with the map, CONTINUE keeping the
stats, CONTINUE, quit, death and retry) and
writes screenshots to `test/shots/` (the mock uses its own small font).

## Monte Carlo playtest
```bash
tools/mc_run.sh
```
has scripted bots (novice, average, expert) play thousands of seeded runs
through the real game code (`test/montecarlo.cpp`), across game versions
built with tuning knobs (`TUNE_*` in `config.h`), stat builds and policies,
and writes `build/mc/report.md`; about half an hour on 4 cores
(`RUNS=200` for a quick pass). `tools/mc_dashboard.py build/mc` writes the
data files of the results dashboard, and `tools/playtest_page.py build/mc`
(needs matplotlib) rewrites the dashboard page in `docs/playtest/`. Findings and the bots' limits:
`docs/PLAYTEST.md`. To follow one run:
```bash
test/mc --replay 1 --bot average
```

## Emulator
The real compiled `.hex` runs on [Ardens](https://github.com/tiberiusbrown/Ardens)
(an ATmega32u4 Arduboy emulator by Peter Brown, MIT licence, pinned at commit
`5653e15`). Needs `gcc-avr`, `avr-libc`, `cmake` and a C++17 compiler; the AVR
core, Arduboy2 and Ardens are fetched into `build/deps/` on first use.

```bash
tools/build_hex.sh
```
builds `build/Emberdeep/Emberdeep.hex` the way the Arduino IDE does for a
Leonardo/Arduboy and prints its size.

```bash
make -C emulator test
```
runs the headless runner (`emulator/runner/ardurun.cpp`) on the scripts in
`emulator/tests/`: the Arduboy2 HelloWorld and Buttons examples (sanity
checks of the emulator) and an Emberdeep walkthrough (title tune, save
created, start, walk, swing, charge glow, spin, pause, EEPROM survives a
reset, CONTINUE, quit deletes the save, death by standing still on seed
BEEF, retry, stack margin). Screenshots go to `build/shots/`. Script commands
are listed at the top of `ardurun.cpp`.

```bash
make -C emulator web-test
```
builds the browser player (Ardens compiled with Emscripten, fetched into
`build/deps/emsdk`) into one HTML file, `build/web/emberdeep-emulator.html`,
and checks it in headless Chromium. Open the file to play; drop any other
Arduboy `.hex` on the screen to run it instead.

### Measured on the AVR build
- Flash 28 544 B of 28 672 B (the last 4 KB is the bootloader). The
  generator is about 1.6 KB, room building and spawning about 1.4 KB, the
  four new enemies about 2.5 KB, bombs, stats and the level-up screen
  about 2 KB, the Warden about 2 KB; the skills about 1.9 KB (about half of it
  the level-up screen and its texts), the sound engine with its
  effects and short calls about 0.8 KB. About 0.1 KB is left. A refactor before them cut
  2.2 KB: the game draws its own text (ASCII 32-90 only) on Arduboy2Base
  instead of the Arduboy2 class, keeps its constant tables in flash, and
  replaces Arduboy2's circle and line routines with smaller ones; dropping
  the boot logo saved 250 B more.
- RAM 1 798 B of 2 560 B for data and bss (1 024 B of it is the screen
  buffer; 10 enemies take 130 B, 6 sparks 42 B, the Warden 14 B, the dungeon
  map 128 B). Lowest stack seen in the emulator: 656 B above the data.
- No boot logo: the title comes up at once. Holding UP at power-on still
  lights the screen (flashlight mode, for uploads), and B at power-on with
  UP or DOWN still switches Arduboy2's sound setting.

### Known shortcuts
Things that were cut or not verified:
- The game's text has only space to Z (ASCII 32-90): no lower case and no
  symbols after Z. Printing a character outside that range draws a blank.
- Rooms change with a cut, not a scroll.
- One boss, the Kiln Warden, in every dungeon (it only grows stronger);
  its sparks start from its centre, so they show a moment after it fires.
  The charge stops at pillars and walls, not at the hero.
- Pits are drawn but act like walls: nothing falls in yet.
- Keys and the big key belong to one dungeon. The save point is at the
  dungeon start, so CONTINUE replays the dungeon from its first room with
  the stats and bombs you came in with (the map is rebuilt from the seed;
  what you had opened is closed again).
- A bomb left ticking when you change room is lost. Bombs can't be thrown
  or kicked.
- Dungeons stop counting at 255; the run then keeps replaying dungeon 255.
- With the flat 3-4 points, an even build keeps pace with the enemies to
  about dungeon 100; after that every stat is near 99 while the enemies
  keep growing, so the run gets steadily harder. A build that puts
  everything in Strength dies in one hit from about dungeon 75.
- The balance tables (`make -C test balance`) are worked out on paper. The
  Monte Carlo bots (`docs/PLAYTEST.md`) play real fights, but without the
  spin attack or bombs in a fight, and they see the whole map, so they are a
  yardstick between versions of the game, not a prediction for people.
- Dexterity's dodge is a plain dice roll, with no guarantee against a
  dry spell: dodges can come in streaks or not at all for a while. A dodge
  shows only as a swish and a short blink.
- The bots don't play to the stat perks (they don't seek kills to heal or
  wait to regenerate), and the healing perks snowball for a lucky run: a
  good run can go very deep.
- Three players, fixed; they have numbers, not names, and there is no
  way to delete a player's records except by starting over in another
  slot.
- Rooms you leave before clearing them get new enemies when you come back
  (only cleared rooms are remembered).
- Room templates are simple (hall, pillars, pits, arena), mirrored, and
  always keep the middle row and columns clear so doors connect.
- The shield is passive (no button): it blocks only lunges from the front,
  not touching, and nothing while the sword is out.
- Enemies are 13 bytes each, not the 10 of the brief (position 4 B,
  HP 2 B, knockback 2 B, five 1-byte fields).
- Heart drops and Cinderling moves use the map PRNG, so a room replays
  exactly for the same seed and the same button presses.
- Enemies can overlap each other; only the hero and walls push back.
- Sparks fly straight in 8 directions and stop at walls; enemies' sparks
  don't hurt other enemies.
- The Clinker's armour bar is drawn as a line on its facing side; its
  sprite doesn't turn.
- Enemy numbers (speeds, warnings, sight ranges) are first guesses, not
  yet tuned on the device.
- A sword hit freezes the action for 2 frames (hit-stop), which hasn't
  been tuned on the device.
- Each speaker pin plays one square wave, so at most two effects sound
  at once; a new effect cuts off a less important one on its pin. No
  volume control, only on and off. Low effects lean on the square wave's
  harmonics, as the piezo plays little bass.
- The emulator (Ardens) needed a local fix to play speaker pin 2 the way
  the chip does (`emulator/ardens-timer4-toggle.patch`, applied by
  `emulator/fetch_ardens.sh`). Real hardware needs nothing.
- Most skills are passive; Dash and Flurry have a timing to learn. The
  Monte Carlo bots get the passive effects but don't play to them (no
  dashes, so no Barge either, no Flurry presses, no walking while
  spinning), so the playtest undersells Dexterity and Barge.
- Dash is a double tap: pressing the same direction again within 12
  frames (0.2 s), say to line up a step, dashes by accident.
- Shockwave's sparks share the 6 spark slots with the enemies', so in a
  busy room some of the four don't come out.
- With Barge, a dash that ends inside an enemy can still be hurt on its
  last frame.
- Not yet built in the Arduino IDE on Windows or run on a real Arduboy; the
  build script uses the same flags, and the emulator runs the same .hex.
- The stack margin comes from the emulated play paths, not from a worst-case
  static analysis.
- Sound tests check that a tone played, not its pitch. The emulator
  runner's `save-wav` records the speaker for listening or pitch checks.
- Under emulation the first seed is fixed for a given build (the ADC noise
  and button timing used for seeding are deterministic there). Real hardware
  varies.
- In the published browser page, F2 (screenshot) does nothing, because
  downloads are blocked there. It works when the HTML file is opened locally.
- The web build uses emsdk 7.0.3 and ignores a binaryen version warning.

## Layout
| Path | What |
|---|---|
| `Emberdeep/Emberdeep.ino` | State machine: title, intro, play, pause, death |
| `Emberdeep/dungeon.*` | Room storage, map PRNG, BFS, dungeon generator, room templates |
| `Emberdeep/game.*` | Run state, entering rooms, doors and gates, the frame update and combat |
| `Emberdeep/hero.*` | Hero movement, sword, spin, knockback |
| `Emberdeep/enemies.*` | The five enemies' AI, sparks, pickups |
| `Emberdeep/boss.*` | The Kiln Warden |
| `Emberdeep/render.*` | Drawing and HUD |
| `Emberdeep/feedback.*` | LED, sound, tunes, flash and shake |
| `Emberdeep/save.*` | EEPROM records and the suspended run, per player (three slots) |
| `Emberdeep/sprites.h`, `logo.h` | Generated by `tools/gen_sprites.py` and `tools/gen_logo.py` |
| `emulator/` | Ardens runner, test scripts, browser player |
| `test/` | Desktop unit tests and the sim, with an Arduboy2 mock |
| `docs/DESIGN.md` | Design notes and phases |
