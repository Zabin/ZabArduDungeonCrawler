#include "enemies.h"
#include "hero.h"
#include "dungeon.h"
#include "feedback.h"
#include <string.h>

Enemy enemies[MAX_ENEMIES];
Pickup pickups[MAX_PICKUPS];

void enemiesClear() {
  memset(enemies, 0, sizeof(enemies));
  memset(pickups, 0, sizeof(pickups));
}

uint8_t enemySpawn(uint8_t type, uint8_t tx, uint8_t ty) {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = enemies[i];
    if (e.type) continue;
    memset(&e, 0, sizeof(e));
    e.type = type;
    e.x = (tx * 8 + 1) * FP;
    e.y = (ty * 8 + 1) * FP;
    e.hp = CINDER_HP;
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

// Is the hero in line with the enemy, within sight, along x or y? Gives the
// direction toward the hero.
static bool heroInLine(const Enemy& e, uint8_t& dir) {
  int16_t dx = ((hero.x - e.x) >> 4), dy = ((hero.y - e.y) >> 4);
  int16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (ay < 5 && ax < CINDER_SIGHT) { dir = dx > 0 ? D_RIGHT : D_LEFT; return true; }
  if (ax < 5 && ay < CINDER_SIGHT) { dir = dy > 0 ? D_DOWN : D_UP; return true; }
  return false;
}

static void cinderUpdate(Enemy& e) {
  if (e.timer) e.timer--;
  uint8_t d;
  switch (e.state) {
    case ES_WANDER:
      if (heroInLine(e, d)) {
        e.state = ES_TELEGRAPH;
        e.dir = d;
        e.timer = CINDER_TELEGRAPH;
        break;
      }
      // New heading: half the time toward the hero, so they close in.
      if (!e.timer) {
        e.dir = rngRange(2) ? dirOf(hero.x - e.x, hero.y - e.y) : rngRange(4);
        e.timer = 30 + rngRange(60);
      }
      if (moveBody(e.x, e.y, DX[e.dir] * CINDER_WANDER, DY[e.dir] * CINDER_WANDER, ENEMY_W, ENEMY_W, false)) {
        e.dir = rngRange(4);
      }
      break;
    case ES_TELEGRAPH:
      if (!e.timer) { e.state = ES_LUNGE; e.timer = CINDER_LUNGE_T; }
      break;
    case ES_LUNGE:
      if (moveBody(e.x, e.y, DX[e.dir] * CINDER_LUNGE, DY[e.dir] * CINDER_LUNGE, ENEMY_W, ENEMY_W, false) || !e.timer) {
        e.state = ES_REST;
        e.timer = CINDER_REST;
      }
      break;
    default:   // ES_REST
      if (!e.timer) { e.state = ES_WANDER; e.timer = 20 + rngRange(40); }
      break;
  }
}

void enemiesUpdate() {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = enemies[i];
    if (!e.type) continue;
    if (e.iframes) e.iframes--;
    if (e.kbx || e.kby) {
      // Knocked back: no AI this frame.
      moveBody(e.x, e.y, e.kbx, e.kby, ENEMY_W, ENEMY_W, false);
      e.kbx = knockDecay(e.kbx);
      e.kby = knockDecay(e.kby);
      continue;
    }
    cinderUpdate(e);
  }
}

void enemyHit(uint8_t i, uint8_t damage, uint8_t from) {
  Enemy& e = enemies[i];
  if (!e.type || e.iframes) return;
  e.iframes = ENEMY_IFRAMES;
  knockVel(e.kbx, e.kby, (from + 2) & 3, KNOCK);
  if (e.state == ES_TELEGRAPH || e.state == ES_LUNGE) { e.state = ES_REST; e.timer = CINDER_REST; }
  if (e.hp > damage) {
    e.hp -= damage;
    fbHit();
    return;
  }
  e.type = E_NONE;
  fbKill();
  if (!rngRange(3)) pickupDrop(P_HEART, (e.x >> 4) - 1, (e.y >> 4) - 1);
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
