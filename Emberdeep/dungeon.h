// Room storage, seeded PRNG and (from phase 3) dungeon generation.
#pragma once
#include "config.h"

// The room on screen, 2 bits per tile: 16x7 tiles = 28 bytes. Rooms are
// rebuilt from the seed when the player enters them, so only the room graph
// of the whole dungeon is kept (phase 3).
extern uint8_t roomData[(ROOM_TILES + 3) / 4];
// Scratch buffer: the BFS queue (one byte per tile index).
extern uint8_t scratch[ROOM_TILES];

uint8_t getTile(uint8_t x, uint8_t y);
void setTile(uint8_t x, uint8_t y, uint8_t t);
bool inRoom(int8_t x, int8_t y);
void fillRoom(uint8_t t);

// 1 bit per tile helpers over any bitmap.
bool bitsGet(const uint8_t* bits, uint16_t i);
void bitsSet(uint8_t* bits, uint16_t i);

// Map PRNG. Keep it separate from fxRand() (effects), so a seeded run
// replays exactly.
void rngSeed(uint16_t s);
uint16_t rngNext();
uint8_t rngRange(uint8_t n);   // 0 .. n-1

// Seed for a given dungeon of a run. Same run seed + dungeon = same dungeon.
uint16_t floorSeed(uint16_t runSeed, uint8_t dungeon);

// Is a w x h px box at room pixel (px, py) touching anything but floor, or
// outside the room?
bool boxBlocked(int16_t px, int16_t py, uint8_t w, uint8_t h);

// Moves a w x h box by (dx, dy) FP units with tile collision, one axis at a
// time in steps of at most 1 px, so nothing tunnels through a wall. With
// nudge, a box blocked by a corner by 3 px or less slides around it
// (doorways and pillars don't snag the hero). Returns MOVE_HIT_X and/or
// MOVE_HIT_Y for the axes that hit something.
#define MOVE_HIT_X 1
#define MOVE_HIT_Y 2
uint8_t moveBody(int16_t& x, int16_t& y, int16_t dx, int16_t dy, uint8_t w, uint8_t h, bool nudge);

// Floor tiles reachable from (sx, sy) by walking (4 directions over
// T_FLOOR). Sets one bit per tile index in `reached` (at least 14 bytes)
// and returns how many tiles were reached.
uint8_t roomReach(uint8_t sx, uint8_t sy, uint8_t* reached);
