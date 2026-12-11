#!/usr/bin/env python3
"""Turn the ASCII art below into Emberdeep/sprites.h.

Each sprite is 8x8. '#' is a lit pixel. Arduboy bitmaps are stored as one
byte per column with bit 0 at the top, which is what drawBitmap() expects.

Run from the repository root:  python3 tools/gen_sprites.py

Style rules (1-bit, 8x8, no greys):
- Terrain stays quiet so actors stand out. Walls are two courses of outlined
  bricks, offset by half a brick (line art, so they read lighter than the
  solid actors). The cracked wall is the exception: a solid lit block with a
  dark crack, the brightest tile on screen, so it is easy to spot on the OLED. Terrain
  leaves the right column and bottom row black, so neighbouring blocks show
  seams. Floor is black, with at most a dot or two.
- Actors (hero, enemies, projectiles) are solid shapes drawn over a black
  backing (render.cpp entity()), and each has its own silhouette: no two
  enemies share an outline, and no enemy looks like an item.
- Two-frame actors have a _2 frame with the same outline and a small change
  (feet, wings, eyes), so the animation reads as life, not as a new shape.
- Items and HUD icons are line art of 7x7 or less, so they read as pick-ups.
- Check: fill a sprite's lit pixels in your head; the silhouette alone must
  say what it is. Exaggerate the one feature that names it (the hero's
  shield, the Clinker's claws, the Flicker's flame tip).

Phase 4 adds four enemies (Flicker, Emberwing, Clinker, Ashmaw) and the
spark. Phase 5: the bomb and the bomb bag. Phase 6: the Kiln Warden
(16x16, in BIG). Phase 3 added the pit, the three gates (terrain: they fill a door gap in
the wall) and the dungeon pick-ups: small key, big key, the dungeon item
and the exit stairs.
"""
import pathlib

SPRITES = {
    "SPR_WALL": """
#######.
#.....#.
#######.
........
###.####
#.#.#...
###.####
........""",
    "SPR_FLOOR": """
........
........
........
...#....
........
........
........
........""",
    # Pit: a dark hole with a lit rim on the top edge (its far wall) fading
    # into the dark.
    "SPR_PIT": """
#######.
.#.#.#..
#.#.#.#.
........
........
........
........
........""",
    # Gates. Lock: a solid door with a keyhole. Crack: a solid block split
    # by a dark crack (a bomb breaks it). Boss: a heavy door with bars
    # and a big keyhole.
    "SPR_GATE_LOCK": """
#######.
#.....#.
#..#..#.
#.###.#.
#..#..#.
#..#..#.
#.....#.
#######.""",
    "SPR_GATE_CRACK": """
####.##.
###.###.
###.####
##.#.###
#.###.##
##.###.#
##.####.
#.#####.""",
    "SPR_GATE_BOSS": """
#######.
#.#.#.#.
##.#.##.
#.###.#.
##.#.##.
#.###.#.
##.#.##.
#######.""",
    # The hero: a hooded wanderer with a shield on the left arm, so the
    # shield is always on the side it guards: in front in profile, on the
    # screen right facing down, the left facing up. Left is right mirrored.
    # Frame 2 moves the feet.
    "SPR_HERO_D": """
..###...
.#####..
.#.#.#..
..###...
#.#.###.
#.#.###.
..#.###.
.##..#..""",
    "SPR_HERO_D_2": """
..###...
.#####..
.#.#.#..
..###...
#.#.###.
#.#.###.
..#.###.
..#..##.""",
    "SPR_HERO_U": """
..###...
.#####..
.#####..
..###...
###.#.#.
###.#.#.
###.#...
.#..##..""",
    "SPR_HERO_U_2": """
..###...
.#####..
.#####..
..###...
###.#.#.
###.#.#.
###.#...
##..#...""",
    "SPR_HERO_R": """
.###....
#####...
.##.#...
.###....
.##.###.
.##.###.
.##.###.
.#..#...""",
    "SPR_HERO_R_2": """
.###....
#####...
.##.#...
.###....
.##.###.
.##.###.
.##.###.
#..#....""",
    # Sword blades: hilt toward the hero. Down and left are flips.
    "SPR_BLADE_U": """
...#....
...#....
...#....
...#....
..###...
...#....
...#....
........""",
    "SPR_BLADE_R": """
........
........
..#.....
#######.
..#.....
........
........
........""",
    "SPR_BLADE_DL": """
#.......
.#......
..#.....
...#....
....#...
.....#..
........
........""",
    "SPR_BLADE_DR": """
.....#..
....#...
...#....
..#.....
.#......
#.......
........
........""",
    # Cinderling: a small ember-beetle seen from above: feelers, head, a
    # split shell and three legs a side that scuttle.
    "SPR_CINDER": """
.#...#..
..#.#...
.#####..
#.#.#.#.
.##.##..
#.#.#.#.
..###...
........""",
    "SPR_CINDER_2": """
.#...#..
..#.#...
.#####..
.##.##..
#.#.#.#.
.##.##..
#.###.#.
........""",
    # Flicker: a floating flame wisp with two eyes; the tip sways.
    "SPR_FLICKER": """
...#....
..##....
..###...
.#####..
.#.#.#..
.#####..
..###...
........""",
    "SPR_FLICKER_2": """
....#...
...##...
..###...
.#####..
.#.#.#..
.#####..
..###...
........""",
    # Emberwing: an ash bat with ears and a body between its wings, wings
    # up then down.
    "SPR_WING": """
#.....#.
##.#.##.
#######.
###.###.
.#...#..
........
........
........""",
    "SPR_WING_2": """
........
...#....
.#####..
#######.
##.#.##.
#.....#.
........
........""",
    # Clinker: a squat slag crab with claws; its armour is drawn as a bar
    # on the side it faces (render.cpp). Stunned: on its back, legs up.
    "SPR_CLINKER": """
##...##.
#.###.#.
.#####..
#######.
.#####..
.#.#.#..
#.....#.
........""",
    "SPR_CLINKER_2": """
##...##.
#.###.#.
.#####..
#######.
.#####..
#.#.#.#.
........
........""",
    "SPR_CLINKER_OUT": """
........
#.#.#.#.
.#.#.#..
.#####..
#.....#.
.#####..
........
........""",
    # Ashmaw: a round stone mouth in the floor, shut and then open (round,
    # so it never reads as a chest or an item).
    "SPR_MAW": """
..###...
.#...#..
#.#.#.#.
#.....#.
#.#.#.#.
.#...#..
..###...
........""",
    "SPR_MAW_2": """
..###...
.#.#.#..
##...##.
#.....#.
##...##.
.#.#.#..
..###...
........""",
    # Spark: a small diamond (4 x 4 hitbox, drawn from its top left).
    "SPR_SHOT": """
.#......
###.....
.#......
........
........
........
........
........""",
    # Warning mark over an enemy that is about to attack.
    "SPR_ALERT": """
...#....
...#....
...#....
........
...#....
........
........
........""",
    "SPR_HEART": """
.##.##..
#######.
#######.
.#####..
..###...
...#....
........
........""",
    # Dungeon pick-ups: line art, 7x7 or less.
    "SPR_KEY": """
..##....
.#..#...
.#..#...
..##....
...#....
...##...
...#....
...##...""",
    "SPR_BIGKEY": """
.###....
#...#...
#.#.#...
#...#...
.###....
..#.....
..###...
..##....""",
    # A bomb: solid and round with a highlight, a fuse and its spark (the HUD
    # icon, the bomb drop and the live bomb; solid because it is also an actor).
    "SPR_BOMB": """
....#.#.
...#.#..
..###...
.#####..
##.####.
#.#####.
#######.
.#####..""",
    # The bomb bag: a sack tied with a bow, a small bomb on its side.
    "SPR_BAG": """
.#...#..
..#.#...
..###...
.#...#..
#..#..#.
#.###.#.
#.###.#.
.#####..""",
    # Button hints: the Arduboy's two buttons as they sit, A low on the left
    # and B high on the right, the one to press filled.
    "SPR_BTN_A": """
.....##.
....#..#
....#..#
.....##.
.##.....
####....
####....
.##.....""",
    "SPR_BTN_B": """
.....##.
....####
....####
.....##.
.##.....
#..#....
#..#....
.##.....""",
    "SPR_BTN_AB": """
.....##.
....####
....####
.....##.
.##.....
####....
####....
.##.....""",
    # Exit: stairs going down.
    "SPR_EXIT": """
#######.
#.......
#.#####.
#.#.....
#.#.###.
#.#.#...
#.#.#.#.
........""",
    # Heart quarters for the HUD, clockwise from top left: a heart that has
    # lost quarters shows only the wedges it still has.
    "SPR_HEART_Q1": """
.##.....
####....
###.....
........
........
........
........
........""",
    "SPR_HEART_Q2": """
....##..
....###.
...####.
........
........
........
........
........""",
    "SPR_HEART_Q3": """
........
........
........
....##..
....#...
...#....
........
........""",
    "SPR_HEART_Q4": """
........
........
........
.###....
..##....
........
........
........""",
    "SPR_HEART_EMPTY": """
.##.##..
#..#..#.
#.....#.
.#...#..
..#.#...
...#....
........
........""",
}

# 16x16 sprites (the boss). Same style rules; stored as two 8-row pages.
BIG = {
    # The Kiln Warden: a solid furnace golem: a grated visor, massive
    # shoulders and fists, and a furnace in its chest with an ember inside.
    "SPR_WARDEN": """
.....######.....
...##########...
..##.##..##.##..
..#..........#..
..##.##..##.##..
...##########...
.###.#.##.#.###.
#####.####.#####
####.##..##.####
####.#.##.#.####
.###.######.###.
.....######.....
....##....##....
...###....###...
..####....####..
................""",
    # Staggered: slumped a row, X eyes in the visor, the furnace gone cold,
    # arms hanging.
    "SPR_WARDEN_DAZED": """
................
.....######.....
...##########...
..#.#.####.#.#..
..##.#.##.#.##..
..#.#.####.#.#..
...##########...
..##.#.##.#.##..
.###.######.###.
.##.##....##.##.
.##.##....##.##.
.##..######..##.
....##....##....
...###....###...
..####....####..
................""",
}

# Mirrored and flipped copies, so each picture is drawn once. Mirroring
# keeps the right column blank (columns 0-6 swap).
DERIVED = {
    "SPR_HERO_L": ("mirror", "SPR_HERO_R"),
    "SPR_HERO_L_2": ("mirror", "SPR_HERO_R_2"),
    "SPR_BLADE_D": ("flip", "SPR_BLADE_U"),
    "SPR_BLADE_L": ("mirror", "SPR_BLADE_R"),
}


def derive(kind, art):
    rows = art.strip("\n").split("\n")
    if kind == "mirror":
        rows = [r[6::-1] + r[7] for r in rows]
    else:
        rows = rows[6::-1] + [rows[7]]
    return "\n" + "\n".join(rows)


for _name, (_kind, _src) in DERIVED.items():
    SPRITES[_name] = derive(_kind, SPRITES[_src])


def to_bytes(art):
    rows = [r for r in art.strip("\n").split("\n")]
    assert len(rows) == 8, rows
    for r in rows:
        assert len(r) == 8, r
    out = []
    for c in range(8):
        b = 0
        for r in range(8):
            if rows[r][c] == "#":
                b |= 1 << r
        out.append(b)
    return out


def big_bytes(art):
    rows = art.strip("\n").split("\n")
    assert len(rows) == 16 and all(len(r) == 16 for r in rows), rows
    out = []
    for page in range(2):
        for c in range(16):
            b = 0
            for r in range(8):
                if rows[page * 8 + r][c] == "#":
                    b |= 1 << r
            out.append(b)
    return out


def main():
    lines = [
        "// Generated by tools/gen_sprites.py. Edit the ASCII art there, not this file.",
        "#pragma once",
        "#include <avr/pgmspace.h>",
        "",
    ]
    for name, art in SPRITES.items():
        data = ", ".join("0x%02X" % b for b in to_bytes(art))
        lines.append("const uint8_t %s[] PROGMEM = { %s };" % (name, data))
    for name, art in BIG.items():
        data = ", ".join("0x%02X" % b for b in big_bytes(art))
        lines.append("const uint8_t %s[] PROGMEM = { %s };  // 16x16" % (name, data))
    lines += [
        "",
        "// Indexed by Dir (up, right, down, left), kept in flash. Read with pgm_read_ptr.",
        "const uint8_t* const HERO_SPRITES[] PROGMEM = { SPR_HERO_U, SPR_HERO_R, SPR_HERO_D, SPR_HERO_L };",
        "const uint8_t* const HERO_SPRITES_2[] PROGMEM = { SPR_HERO_U_2, SPR_HERO_R_2, SPR_HERO_D_2, SPR_HERO_L_2 };",
        "const uint8_t* const BLADE_SPRITES[] PROGMEM = { SPR_BLADE_U, SPR_BLADE_R, SPR_BLADE_D, SPR_BLADE_L };",
        "// Indexed by Gate - 1 and PickupType - 1.",
        "const uint8_t* const GATE_SPRITES[] PROGMEM = { SPR_GATE_LOCK, SPR_GATE_CRACK, SPR_GATE_BOSS };",
        "// Indexed by EnemyType - 1: two frames each.",
        "const uint8_t* const ENEMY_SPRITES[] PROGMEM = { SPR_CINDER, SPR_FLICKER, SPR_WING, SPR_CLINKER, SPR_MAW };",
        "const uint8_t* const ENEMY_SPRITES_2[] PROGMEM = { SPR_CINDER_2, SPR_FLICKER_2, SPR_WING_2, SPR_CLINKER_2, SPR_MAW_2 };",
        "const uint8_t* const HEART_QUARTERS[] PROGMEM = { SPR_HEART_Q1, SPR_HEART_Q2, SPR_HEART_Q3, SPR_HEART_Q4 };",
        "const uint8_t* const PICKUP_SPRITES[] PROGMEM = { SPR_HEART, SPR_KEY, SPR_BAG, SPR_BIGKEY, SPR_EXIT, SPR_BOMB };",
        "",
    ]
    root = pathlib.Path(__file__).resolve().parent.parent
    (root / "Emberdeep" / "sprites.h").write_text("\n".join(lines))


if __name__ == "__main__":
    main()
