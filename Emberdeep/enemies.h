// Enemies, their projectiles, and pickups. Pure C++ (no Arduboy headers).
#pragma once
#include "config.h"

#define ENEMY_W 6            // hitbox, inside the 8x8 sprite (drawn 1 px up-left)
#define ENEMY_IFRAMES 16     // longer than a swing, so one swing hits once

// Every type: wander -> telegraph (a "!", rocking) -> attack -> rest -> wander.
//  Cinderling: lunges in a straight line when the hero is in line.
//  Flicker:    flies; fires a spark aimed at the hero (8 directions).
//  Emberwing:  flies, erratic; dives at the hero when close.
//  Clinker:    armoured on the side it faces; slams the ground around it,
//              then lies stunned with its armour down.
//  Ashmaw:     doesn't move; spits sparks in the four directions.
enum EnemyType : uint8_t { E_NONE = 0, E_CINDER, E_FLICKER, E_WING, E_CLINKER, E_MAW, E_TYPES };
enum EnemyState : uint8_t { ES_WANDER = 0, ES_TELEGRAPH, ES_LUNGE, ES_REST };   // ES_LUNGE = attacking

#define CINDER_HP 4        // quarter HP: a sword hit is 4 without Strength, so 1-2 swings
#define CINDER_WANDER 8      // FP per frame (0.5 px); speeds and rests are slower on early floors (pace())
#define CINDER_LUNGE 24      // FP per frame (1.5 px) from dungeon 9; 1 px in dungeon 1
#define CINDER_SIGHT 48      // px along the line
#define CINDER_TELEGRAPH 54  // frames of warning before a lunge (0.9 s)
#define CINDER_LUNGE_T 32    // 32 x 1.5 px = 48 px
#define CINDER_REST 50

#define FLICKER_TELEGRAPH 45
#define WING_SIGHT 40        // px (each axis) to start a dive
#define WING_TELEGRAPH 36
#define WING_DIVE 32         // FP per frame (2 px)
#define WING_DIVE_T 20
#define CLINKER_REACH 14     // px (each axis) to start a slam
#define CLINKER_TELEGRAPH 48
#define CLINKER_SLAM_T 10
#define CLINKER_STUN 80      // armour down
#define SLAM_R 12            // slam box: 24 x 24 around its centre
#define MAW_TELEGRAPH 40
#define SHOT_SPEED 18        // FP per frame

struct Enemy {       // 12 bytes
  int16_t x, y;      // hitbox top left, FP
  uint16_t hp;                                   // quarter HP
  uint8_t type, state, timer, dir, iframes;   // dir: Dir; 0-7 for a diving Emberwing
  int8_t kbx, kby;
};
extern Enemy enemies[MAX_ENEMIES];

// Projectiles (sparks), 4 x 4 px.
#define MAX_SHOTS 6
#define SHOT_W 4
struct Shot {        // 7 bytes
  int16_t x, y;      // top left, FP
  int8_t vx, vy;     // FP per frame
  uint8_t life;      // 0 = free
};
extern Shot shots[MAX_SHOTS];
// A spark with life above this is the hero's (Reflect): fired ones start
// at 150, reflected ones at 255 and burn out here.
#define SHOT_OURS 160

// Hearts fade after 10 s; the rest stay until picked up.
// P_ITEM is the bomb bag (5 bombs); P_BOMBS a drop of 3.
enum PickupType : uint8_t { P_NONE = 0, P_HEART, P_KEY, P_ITEM, P_BIGKEY, P_EXIT, P_BOMBS };
struct Pickup {      // 4 bytes
  uint8_t x, y;      // room px, top left of the 8x8 sprite
  uint8_t type, life;// life counts down in 4-frame steps
};
extern Pickup pickups[MAX_PICKUPS];

void enemiesClear();
uint8_t enemySpawn(uint8_t type, uint8_t tx, uint8_t ty);   // at a tile; NONE if full
uint8_t enemiesAlive();
bool enemyFlies(uint8_t type);
// 0-7 direction of (dx, dy), clockwise from up.
uint8_t aim8(int16_t dx, int16_t dy);
// A spark from (x, y) (FP, its top left) in 0-7 direction d8, if a slot is free.
Shot* fireShot(int16_t x, int16_t y, uint8_t d8);   // 0 when all sparks are in use
void enemiesUpdate();    // enemies, then shots
// Damage from the hero's attack, coming from direction `from` (Dir from
// the enemy toward the hero). Kills drop something one time in three: a
// heart, or (with the bomb bag) bombs one time in four.
void enemyHit(uint8_t i, uint16_t damage, uint8_t from);
void enemyShove(Enemy& e, uint8_t from);   // a hit's knockback and daze, no damage
// A Clinker's armour is toward `from` (and it isn't stunned).
bool enemyArmoured(const Enemy& e, uint8_t from);
void pickupDrop(uint8_t type, int16_t px, int16_t py);
