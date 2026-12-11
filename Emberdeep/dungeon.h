// Room storage, seeded PRNG and (from phase 3) dungeon generation.
#pragma once
#include "config.h"

// The room on screen, 2 bits per tile: 16x7 tiles = 28 bytes. Rooms are
// rebuilt from the seed when the player enters them, so only the room graph
// of the whole dungeon is kept (phase 3).
extern uint8_t roomData[(ROOM_TILES + 3) / 4];
// Scratch buffer: the room BFS queue (one byte per tile index), and the
// generator's working arrays (distance, region, room list).
#define SCRATCH_SIZE 160
extern uint8_t scratch[SCRATCH_SIZE];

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
// outside the room? While moveFly is set, pits don't count (flyers, shots).
extern uint8_t moveFly;
bool boxBlocked(int16_t px, int16_t py, uint8_t w, uint8_t h);

// Moves a w x h box by (dx, dy) FP units with tile collision, one axis at a
// time in steps of at most 1 px, so nothing tunnels through a wall. With
// nudge, a box blocked by a corner by 3 px or less slides around it
// (doorways and pillars don't snag the hero). Returns MOVE_HIT_X and/or
// MOVE_HIT_Y for the axes that hit something.
#define MOVE_HIT_X 1
#define MOVE_HIT_Y 2
uint8_t moveBody(int16_t& x, int16_t& y, int16_t dx, int16_t dy, uint8_t w, uint8_t h, bool nudge);

// ---------------------------------------------------------------- dungeon graph
// rooms[i]: bits 0-3 = doors (1 << Dir) to the neighbouring room, bits 4-7 =
// kind. roomFlags[i]: bits 0-1 = gate on the east edge, bits 2-3 = gate on
// the south edge, bit 4 = visited, bit 5 = its key or item was taken.
// A gate is cleared (GATE_NONE) once opened, so it stays open.
enum RoomKind : uint8_t { K_NONE = 0, K_NORMAL, K_START, K_KEY, K_ITEM, K_BIGKEY, K_BOSS };
enum Gate : uint8_t { GATE_NONE = 0, GATE_LOCK, GATE_CRACK, GATE_BOSS };
#define RF_VISITED 0x10
#define RF_TAKEN   0x20
#define RF_CLEARED 0x40   // all its enemies were killed: they stay dead
extern uint8_t rooms[GRID_N];
extern uint8_t roomFlags[GRID_N];

struct DungeonInfo {
  uint8_t start, boss;   // room indexes
  uint8_t count;         // rooms in the dungeon
  uint8_t locks;         // small-key doors (= small keys)
  uint8_t pathLen;       // doors from the start to the boss
};

inline uint8_t roomKind(uint8_t i) { return rooms[i] >> 4; }
inline bool roomDoor(uint8_t i, uint8_t d) { return rooms[i] & (1 << d); }
// The room through door d (no check that the door exists).
uint8_t roomNext(uint8_t i, uint8_t d);
uint8_t edgeGate(uint8_t i, uint8_t d);
void setEdgeGate(uint8_t i, uint8_t d, uint8_t g);

// Builds the room graph of one dungeon from its seed: a tree grown from the
// start room plus a few loops; the boss in the farthest room. On the path
// to it, in order: small-key locks and one cracked wall (needs the dungeon
// item), then the boss door (needs the big key). Each key or item lies in a
// room reachable before its gate, and every gate splits the path, so only
// one closed gate can be reached at a time: keys can't be wasted. Loops only
// join rooms between the same gates. Leaves the PRNG seeded.
void generateDungeon(uint16_t seed, uint8_t dungeon, DungeonInfo& info);

// ---------------------------------------------------------------- room tiles
// Room templates. Every template keeps the middle row (y 3) and the middle
// columns (x 7-8) clear, so all four doors and the centre always connect.
enum RoomTemplate : uint8_t { T_HALL = 0, T_PILLARS, T_PITS, T_ARENA, T_COUNT };
#define DOOR_NS_X 7       // north and south doors: tiles x 7-8
#define DOOR_EW_Y 3       // east and west doors: tile y 3

uint16_t roomSeed(uint16_t dungeonSeed, uint8_t room);
// Sets the door tiles on side d of the room on screen.
void setDoor(uint8_t d, uint8_t t);
// Builds the tiles of room i: walls, its template, its doors (a closed gate
// is a T_BLOCK door). Leaves the PRNG seeded for the room's contents.
// Returns the template.
uint8_t buildRoom(uint16_t dungeonSeed, uint8_t i);

// Floor tiles reachable from (sx, sy) by walking (4 directions over
// T_FLOOR). Sets one bit per tile index in `reached` (at least 14 bytes)
// and returns how many tiles were reached.
uint8_t roomReach(uint8_t sx, uint8_t sy, uint8_t* reached);
