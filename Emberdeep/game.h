// Run state and the per-frame game update. Pure C++ (no Arduboy headers).
#pragma once
#include "config.h"

struct Game {
  uint16_t runSeed;
  uint16_t dungeonSeed;  // floorSeed(runSeed, dungeon)
  uint8_t dungeon;       // 1-based: which dungeon of the run
  uint8_t maxHearts;
  uint8_t hearts;
  uint8_t hitstop;       // frames the action freezes after a sword hit
  uint8_t tick;          // frame counter for slow timers
  uint8_t room;          // room on screen (grid index)
  uint8_t keys;          // small keys held (this dungeon)
  uint8_t bigKey, item;  // big key and the dungeon item held (this dungeon)
  uint8_t push;          // frames the hero has pushed against a closed gate
};
extern Game game;

enum PlayResult : uint8_t { PLAY_NONE = 0, PLAY_DEAD, PLAY_NEXT };

void gameNewRun(uint16_t seed);
// Generates the current dungeon from the seed and puts the hero in its
// start room.
void gameEnterDungeon();
// Builds room i and puts the hero at the door on side `at` (NONE = the
// middle of the room).
void gameEnterRoom(uint8_t i, uint8_t at);
// One frame of play. buttons: BTN_* bits. PLAY_NEXT: the hero took the
// exit of the boss room; go to dungeon + 1.
uint8_t gameUpdate(uint8_t buttons);

#define HITSTOP 2
#define PUSH_OPEN 12      // frames of pushing a gate to open it
