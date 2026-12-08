// Run state and the per-frame game update. Pure C++ (no Arduboy headers).
#pragma once
#include "config.h"

struct Game {
  uint16_t runSeed;
  uint8_t dungeon;     // 1-based: which dungeon of the run
  uint8_t maxHearts;
  uint8_t hearts;
  uint8_t hitstop;     // frames the action freezes after a sword hit
  uint8_t waveTimer;   // frames until the next wave (vertical slice only)
  uint8_t tick;        // frame counter for slow timers
};
extern Game game;

enum PlayResult : uint8_t { PLAY_NONE = 0, PLAY_DEAD };

void gameNewRun(uint16_t seed);
// Builds the current room and puts the hero in it. Phase 2: one hand-made
// room with waves of Cinderlings; from phase 3 rooms come from the seed.
void gameEnterRoom();
// One frame of play. buttons: BTN_* bits.
uint8_t gameUpdate(uint8_t buttons);

#define WAVE_SIZE 3
#define WAVE_DELAY 120
#define HITSTOP 2
