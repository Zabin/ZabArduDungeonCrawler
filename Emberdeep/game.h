// Run state shared by the sketch, the save and (later) the game logic.
#pragma once
#include "config.h"

struct Game {
  uint16_t runSeed;
  uint8_t dungeon;     // 1-based: which dungeon of the run
  uint8_t maxHearts;
  uint8_t hearts;
};
extern Game game;

void gameNewRun(uint16_t seed);
// Builds the current room. Phase 1: one hand-made room with a door gap on
// each side; from phase 3 it is generated from the dungeon seed.
void gameEnterRoom();
