// Enemies and pickups. Pure C++ (no Arduboy headers).
#pragma once
#include "config.h"

#define ENEMY_W 6            // hitbox, inside the 8x8 sprite (drawn 1 px up-left)
#define ENEMY_IFRAMES 16     // longer than a swing, so one swing hits once

enum EnemyType : uint8_t { E_NONE = 0, E_CINDER };
// Cinderling: wander -> (hero in line) telegraph -> lunge -> rest -> wander.
enum EnemyState : uint8_t { ES_WANDER = 0, ES_TELEGRAPH, ES_LUNGE, ES_REST };

#define CINDER_HP 2
#define CINDER_WANDER 8      // FP per frame (0.5 px)
#define CINDER_LUNGE 24      // FP per frame (1.5 px)
#define CINDER_SIGHT 48      // px along the line
#define CINDER_TELEGRAPH 54  // frames of warning before a lunge (0.9 s)
#define CINDER_LUNGE_T 32    // 32 x 1.5 px = 48 px
#define CINDER_REST 50

struct Enemy {       // 12 bytes
  int16_t x, y;      // hitbox top left, FP
  uint8_t type, state, timer, hp, dir, iframes;
  int8_t kbx, kby;
};
extern Enemy enemies[MAX_ENEMIES];

// Hearts fade after 10 s; the rest stay until picked up.
enum PickupType : uint8_t { P_NONE = 0, P_HEART, P_KEY, P_ITEM, P_BIGKEY, P_EXIT };
struct Pickup {      // 4 bytes
  uint8_t x, y;      // room px, top left of the 8x8 sprite
  uint8_t type, life;// life counts down in 4-frame steps
};
extern Pickup pickups[MAX_PICKUPS];

void enemiesClear();
uint8_t enemySpawn(uint8_t type, uint8_t tx, uint8_t ty);   // at a tile; NONE if full
uint8_t enemiesAlive();
void enemiesUpdate();
// Damage from the hero's attack, coming from direction `from` (Dir from
// the enemy toward the hero). Kills drop a heart one time in three.
void enemyHit(uint8_t i, uint8_t damage, uint8_t from);
void pickupDrop(uint8_t type, int16_t px, int16_t py);
