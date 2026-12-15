// The Kiln Warden: the boss of every dungeon, stronger with depth.
// Pure C++ (no Arduboy headers).
#pragma once
#include "config.h"

#define BOSS_W 12            // hitbox, inside the 16x16 sprite (drawn 2 px up-left)
#ifndef BOSS_STAGGER
#define BOSS_STAGGER 90      // frames it is open to the sword after a chain
#endif
#define BOSS_SLAM_R 20       // slam box: 40 x 40 around its centre
#define BOSS_CHARGE 40       // FP per frame (2.5 px)

// Walk -> telegraph -> attack (chained 1-3 times) -> stagger -> walk.
// The telegraph shows which attack comes: rocking side to side (charge),
// flashing (spark fan), hopping (slam).
enum BossState : uint8_t { BS_NONE = 0, BS_WALK, BS_TELE, BS_CHARGE, BS_FAN, BS_SLAM, BS_STAGGER };

struct Boss {        // 14 bytes
  int16_t x, y;      // hitbox top left, FP
  uint16_t hp, maxHp;
  uint8_t state, timer;
  uint8_t attack;    // during BS_TELE: the attack that follows
  uint8_t dir8;      // charge heading
  uint8_t chain;     // attacks left before the stagger
  uint8_t iframes;
};
extern Boss boss;

void bossClear();
// In the middle of the room, or, entered by the top or bottom door, at the
// far end and to the left, so it doesn't reach the hero at once.
void bossSpawn(uint8_t at = NONE);
bool bossAlive();
void bossUpdate();
// A hit for `damage` from 0-3 direction `from` (toward the hero). Only a
// staggered Warden takes sword damage (else false: the blade clangs); a
// bomb always hurts. Returns true if it took the hit.
bool bossHit(uint16_t damage, bool bomb);
uint8_t bossTelegraph();          // frames of warning: shorter deeper down
