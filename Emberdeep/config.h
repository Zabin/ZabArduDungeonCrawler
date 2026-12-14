// Shared constants and types. Pure C++ (no Arduboy headers) so the game
// logic can also be compiled and tested on a desktop machine.
#pragma once
#include <stdint.h>

// One room is one screen: 16x7 tiles of 8 px, the 8th row is the HUD.
#define ROOM_W 16
#define ROOM_H 7
#define ROOM_TILES (ROOM_W * ROOM_H)   // 112

#define ROOM_PX_W (ROOM_W * 8)          // 128
#define ROOM_PX_H (ROOM_H * 8)          // 56

// Positions are fixed point: 1/16 px (FP units). No floats anywhere.
#define FP 16

// The dungeon: a grid of rooms (only the graph is stored).
#define GRID_W 8
#define GRID_H 8
#define GRID_N (GRID_W * GRID_H)       // 64
#define MAX_ROOMS 24                   // rooms in the biggest dungeon

#define MAX_HEARTS 3
#ifndef MAX_ENEMIES
#define MAX_ENEMIES 10
#endif
#define MAX_PICKUPS 4
#define NONE 0xFF
#define HOLD_PAUSE 30   // frames of holding B to pause; a shorter tap drops a bomb

// Buttons, with Arduboy2's bit values, so the sketch passes
// arduboy.buttonsState() straight in and tests pass their own bytes.
#define BTN_UP    0x80
#define BTN_RIGHT 0x40
#define BTN_LEFT  0x20
#define BTN_DOWN  0x10
#define BTN_A     0x08
#define BTN_B     0x04

// Tuning knobs for the Monte Carlo playtest (test/montecarlo.cpp builds
// variants with -D). The defaults compile to the same code as without them.
#ifndef TUNE_ENEMY_HP
#define TUNE_ENEMY_HP 100     // enemy HP, percent
#endif
#ifndef TUNE_BOSS_HP
#define TUNE_BOSS_HP 100      // Warden HP, percent
#endif
#ifndef TUNE_ENEMY_DMG
#define TUNE_ENEMY_DMG 100    // damage dealt to the hero, percent
#endif
#ifndef TUNE_EXTRA_ENEMIES
#define TUNE_EXTRA_ENEMIES 0  // added to every room's enemy count
#endif

// Tiles are 2 bits.
enum Tile : uint8_t { T_FLOOR = 0, T_WALL = 1, T_PIT = 2, T_BLOCK = 3 };

enum Dir : uint8_t { D_UP = 0, D_RIGHT = 1, D_DOWN = 2, D_LEFT = 3 };

// Constant tables live in flash (PROGMEM) on the Arduboy: a plain const
// array is copied into RAM at start-up. ROM marks one, romS8/romU8 read it.
// On the desktop (tests) they are ordinary arrays.
#ifdef __AVR__
#include <avr/pgmspace.h>
#define ROM PROGMEM
#define romU8(a) ((uint8_t)pgm_read_byte(&(a)))
#else
#define ROM
#define romU8(a) ((uint8_t)(a))
#endif
#define romS8(a) ((int8_t)romU8(a))

// Steps for the 4 directions. As with sine and cosine, y is x a quarter
// turn on, so one table serves both.
extern const int8_t DX[4] ROM;
inline int8_t dirX(uint8_t d) { return romS8(DX[d & 3]); }
inline int8_t dirY(uint8_t d) { return romS8(DX[(d + 3) & 3]); }
extern const uint8_t BTN_OF_DIR[4] ROM;
inline uint8_t dirBtn(uint8_t d) { return romU8(BTN_OF_DIR[d]); }
