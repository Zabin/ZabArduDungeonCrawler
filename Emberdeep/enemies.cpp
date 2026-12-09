#include "enemies.h"
#include "hero.h"
#include "game.h"
#include "dungeon.h"
#include "feedback.h"
#include <string.h>

Enemy enemies[MAX_ENEMIES];
Shot shots[MAX_SHOTS];
Pickup pickups[MAX_PICKUPS];

// Eight directions, clockwise from up.
static const int8_t X8[8] = { 0, 1, 1, 1, 0, -1, -1, -1 };
static const int8_t Y8[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };

void enemiesClear() {
  memset(enemies, 0, sizeof(enemies));
  memset(shots, 0, sizeof(shots));
  memset(pickups, 0, sizeof(pickups));
}

static uint8_t baseHp(uint8_t type) {
  if (type == E_WING) return 2;
  if (type == E_CLINKER) return 8;
  if (type == E_MAW) return 6;
  return CINDER_HP;
}

bool enemyFlies(uint8_t type) { return type == E_FLICKER || type == E_WING; }

uint8_t enemySpawn(uint8_t type, uint8_t tx, uint8_t ty) {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = enemies[i];
    if (e.type) continue;
    memset(&e, 0, sizeof(e));
    e.type = type;
    e.x = (tx * 8 + 1) * FP;
    e.y = (ty * 8 + 1) * FP;
    e.hp = baseHp(type) * enemyScale() / 8;   // 16 x 390 / 8 at most
#if TUNE_ENEMY_HP != 100
    e.hp = (uint32_t)e.hp * TUNE_ENEMY_HP / 100;
    if (!e.hp) e.hp = 1;
#endif
    e.dir = rngRange(4);
    e.timer = 20 + rngRange(40);
    return i;
  }
  return NONE;
}

uint8_t enemiesAlive() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) n += enemies[i].type != E_NONE;
  return n;
}

static uint8_t moveEnemy(Enemy& e, int16_t dx, int16_t dy) {
  moveFly = enemyFlies(e.type);
  uint8_t hit = moveBody(e.x, e.y, dx, dy, ENEMY_W, ENEMY_W, false);
  moveFly = 0;
  return hit;
}

uint8_t aim8(int16_t dx, int16_t dy) {
  int16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (ax > 2 * ay) return dx > 0 ? 2 : 6;
  if (ay > 2 * ax) return dy > 0 ? 4 : 0;
  return dx > 0 ? (dy > 0 ? 3 : 1) : (dy > 0 ? 5 : 7);
}

// Speed along each axis for a 0-7 direction (diagonals x 11/16).
static int8_t axis8(const int8_t* t, uint8_t d, uint8_t speed) {
  return t[d] * (int8_t)((d & 1) ? speed * 11 / 16 : speed);
}

void fireShot(int16_t x, int16_t y, uint8_t d8) {
  for (uint8_t i = 0; i < MAX_SHOTS; i++) {
    Shot& s = shots[i];
    if (s.life) continue;
    s.x = x;
    s.y = y;
    s.vx = axis8(X8, d8, SHOT_SPEED);
    s.vy = axis8(Y8, d8, SHOT_SPEED);
    s.life = 150;
    return;
  }
}

static void fire(const Enemy& e, uint8_t d8) { fireShot(e.x + FP, e.y + FP, d8); }

// Pace grows with depth: the dungeon 1 value, then a step every dungeon to
// the dungeon 9 value (and on from there). Early floors are slower and
// give longer openings after each attack.
static uint8_t pace(uint8_t d1, uint8_t d9) {
  uint8_t k = game.dungeon < 9 ? game.dungeon - 1 : 8;
  return d1 + ((int16_t)d9 - d1) * k / 8;
}

// Is the hero in line with the enemy, within sight, along x or y? Gives the
// direction toward the hero.
static bool heroInLine(const Enemy& e, uint8_t& dir) {
  int16_t dx = ((hero.x - e.x) >> 4), dy = ((hero.y - e.y) >> 4);
  int16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  uint8_t sight = pace(32, CINDER_SIGHT);
  if (ay < 5 && ax < sight) { dir = dx > 0 ? D_RIGHT : D_LEFT; return true; }
  if (ax < 5 && ay < sight) { dir = dy > 0 ? D_DOWN : D_UP; return true; }
  return false;
}

static bool heroWithin(const Enemy& e, int16_t r) {
  int16_t dx = (hero.x - e.x) >> 4, dy = (hero.y - e.y) >> 4;
  return dx < r && dx > -r && dy < r && dy > -r;
}

static void setState(Enemy& e, uint8_t state, uint8_t timer) { e.state = state; e.timer = timer; }

// Wandering: should this enemy start its telegraph now?
static bool wantsAttack(Enemy& e) {
  uint8_t d;
  // Early floors hesitate: about half a second on average in dungeon 1.
  if (rngRange(pace(24, 1))) return false;
  switch (e.type) {
    case E_CINDER:
      if (!heroInLine(e, d)) return false;
      e.dir = d;
      setState(e, ES_TELEGRAPH, CINDER_TELEGRAPH);
      return true;
    case E_FLICKER:
      if (rngRange(64) || !heroWithin(e, 72)) return false;
      setState(e, ES_TELEGRAPH, FLICKER_TELEGRAPH);
      return true;
    case E_WING:
      if (!heroWithin(e, pace(28, WING_SIGHT))) return false;
      setState(e, ES_TELEGRAPH, WING_TELEGRAPH);
      return true;
    case E_CLINKER:
      if (!heroWithin(e, CLINKER_REACH)) return false;
      setState(e, ES_TELEGRAPH, CLINKER_TELEGRAPH);
      return true;
    default:   // E_MAW
      if (rngRange(80) || !heroWithin(e, 96)) return false;
      setState(e, ES_TELEGRAPH, MAW_TELEGRAPH);
      return true;
  }
}

static void wander(Enemy& e) {
  if (e.type == E_MAW) return;
  e.dir &= 3;   // an Emberwing's dive heading is 0-7
  uint8_t speed = e.type == E_WING ? pace(8, 12) : e.type == E_CLINKER ? 5 : e.type == E_FLICKER ? 6 : pace(5, CINDER_WANDER);
  if (!e.timer) {
    // New heading: half the time toward the hero, so they close in.
    e.dir = rngRange(2) ? dirOf(hero.x - e.x, hero.y - e.y) : rngRange(4);
    e.timer = e.type == E_WING ? 12 + rngRange(24) : 30 + rngRange(60);
  }
  if (moveEnemy(e, DX[e.dir] * speed, DY[e.dir] * speed)) e.dir = rngRange(4);
}

// The telegraph is over: attack.
static void attack(Enemy& e) {
  switch (e.type) {
    case E_CINDER: setState(e, ES_LUNGE, CINDER_LUNGE_T); break;
    case E_FLICKER:
      fire(e, aim8(hero.x - e.x, hero.y - e.y));
      setState(e, ES_REST, pace(120, 60));
      break;
    case E_WING:
      e.dir = aim8(hero.x - e.x, hero.y - e.y);
      setState(e, ES_LUNGE, WING_DIVE_T);
      break;
    case E_CLINKER: setState(e, ES_LUNGE, CLINKER_SLAM_T); fbHit(); break;
    default:
      for (uint8_t d = 0; d < 8; d += 2) fire(e, d);
      setState(e, ES_REST, pace(90, 30));
      break;
  }
}

static void enemyAI(Enemy& e) {
  if (e.timer) e.timer--;
  switch (e.state) {
    case ES_WANDER:
      if (!wantsAttack(e)) wander(e);
      break;
    case ES_TELEGRAPH:
      if (!e.timer) attack(e);
      break;
    case ES_LUNGE: {
      bool hit = false;
      if (e.type == E_CINDER)
        hit = moveEnemy(e, DX[e.dir] * pace(16, CINDER_LUNGE), DY[e.dir] * pace(16, CINDER_LUNGE));
      else if (e.type == E_WING)
        hit = moveEnemy(e, axis8(X8, e.dir, pace(20, WING_DIVE)), axis8(Y8, e.dir, pace(20, WING_DIVE)));
      if (hit || !e.timer) {
        // A long rest on early floors: 2 s in dungeon 1, under 1 s from 9.
        setState(e, ES_REST, e.type == E_CLINKER ? CLINKER_STUN : e.type == E_WING ? pace(110, 40) : pace(120, CINDER_REST));
      }
      break;
    }
    default:   // ES_REST
      if (!e.timer) setState(e, ES_WANDER, 20 + rngRange(40));
      break;
  }
}

static void shotsUpdate() {
  moveFly = 1;
  for (uint8_t i = 0; i < MAX_SHOTS; i++) {
    Shot& s = shots[i];
    if (!s.life) continue;
    s.life--;
    s.x += s.vx;
    s.y += s.vy;
    if (boxBlocked(s.x >> 4, s.y >> 4, SHOT_W, SHOT_W)) s.life = 0;
  }
  moveFly = 0;
}

void enemiesUpdate() {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = enemies[i];
    if (!e.type) continue;
    if (e.iframes) e.iframes--;
    if (e.kbx || e.kby) {
      // Knocked back: no AI this frame.
      moveEnemy(e, e.kbx, e.kby);
      e.kbx = knockDecay(e.kbx);
      e.kby = knockDecay(e.kby);
      continue;
    }
    enemyAI(e);
  }
  shotsUpdate();
}

bool enemyArmoured(const Enemy& e, uint8_t from) {
  return e.type == E_CLINKER && e.state != ES_REST && from == e.dir;
}

void enemyHit(uint8_t i, uint16_t damage, uint8_t from) {
  Enemy& e = enemies[i];
  if (!e.type || e.iframes) return;
  e.iframes = ENEMY_IFRAMES;
  // Strength throws enemies further (up to 5.5 px per frame).
  if (e.type != E_MAW)
    knockVel(e.kbx, e.kby, (from + 2) & 3, KNOCK + statBonus(game.stat[S_STR], 40));
  // A hit breaks a telegraph or an attack (not a Clinker's slam); Strength
  // leaves the enemy dazed for longer (up to 1 s more).
  if (e.state == ES_TELEGRAPH || (e.state == ES_LUNGE && e.type != E_CLINKER))
    setState(e, ES_REST, CINDER_REST + statFast(game.stat[S_STR], 60));
  if (e.hp > damage) {
    e.hp -= damage;
    fbHit();
    return;
  }
  e.type = E_NONE;
  fbKill();
  // Strength: every kill heals a little (a quarter heart from 3 points, 3 at most).
  gameHeal(statFast(game.stat[S_STR], 4));
  if (!rngRange(10))  // 1 kill in 10 drops something: hits cost a quarter heart
    pickupDrop(game.item && !rngRange(4) ? P_BOMBS : P_HEART, (e.x >> 4) - 1, (e.y >> 4) - 1);
}

void pickupDrop(uint8_t type, int16_t px, int16_t py) {
  for (uint8_t i = 0; i < MAX_PICKUPS; i++) {
    Pickup& p = pickups[i];
    if (p.type) continue;
    p.type = type;
    p.x = px < 0 ? 0 : px;
    p.y = py < 0 ? 0 : py;
    p.life = 150;   // x 4 frames = 10 s
    return;
  }
}
