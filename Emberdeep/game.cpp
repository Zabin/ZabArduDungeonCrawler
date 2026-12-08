#include "game.h"
#include "dungeon.h"
#include "hero.h"
#include "enemies.h"
#include "feedback.h"

Game game;

void gameNewRun(uint16_t seed) {
  game.runSeed = seed;
  game.dungeon = 1;
  game.maxHearts = MAX_HEARTS;
  game.hearts = MAX_HEARTS;
}

// Spawn points for a wave: the four corners of the room; the one nearest
// the hero is skipped.
static const uint8_t SPAWN_X[4] = { 2, 13, 2, 13 };
static const uint8_t SPAWN_Y[4] = { 1, 1, 5, 5 };

static void spawnWave() {
  uint8_t hx = (hero.x >> 4) / 8, hy = (hero.y >> 4) / 8;
  uint8_t skip = 0, best = 255;
  for (uint8_t i = 0; i < 4; i++) {
    uint8_t d = (SPAWN_X[i] > hx ? SPAWN_X[i] - hx : hx - SPAWN_X[i]) +
                (SPAWN_Y[i] > hy ? SPAWN_Y[i] - hy : hy - SPAWN_Y[i]);
    if (d < best) { best = d; skip = i; }
  }
  uint8_t n = 0;
  for (uint8_t i = 0; i < 4 && n < WAVE_SIZE; i++) {
    if (i == skip) continue;
    enemySpawn(E_CINDER, SPAWN_X[i], SPAWN_Y[i]);
    n++;
  }
}

void gameEnterRoom() {
  fillRoom(T_FLOOR);
  for (uint8_t x = 0; x < ROOM_W; x++) {
    setTile(x, 0, T_WALL);
    setTile(x, ROOM_H - 1, T_WALL);
  }
  for (uint8_t y = 0; y < ROOM_H; y++) {
    setTile(0, y, T_WALL);
    setTile(ROOM_W - 1, y, T_WALL);
  }
  // Four pillars.
  setTile(4, 2, T_WALL);
  setTile(11, 2, T_WALL);
  setTile(4, 4, T_WALL);
  setTile(11, 4, T_WALL);

  rngSeed(floorSeed(game.runSeed, game.dungeon));
  heroReset((ROOM_W / 2 * 8 + 1) * FP, (ROOM_H / 2 * 8 + 1) * FP);
  enemiesClear();
  spawnWave();
  game.hitstop = game.waveTimer = 0;
}

static bool overlap(int16_t ax, int16_t ay, uint8_t aw, uint8_t ah,
                    int16_t bx, int16_t by, uint8_t bw, uint8_t bh) {
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

// Sword against enemies, then enemies against the hero.
static void combat() {
  int16_t ax, ay;
  uint8_t aw, ah, dmg;
  bool attacking = heroAttackBox(ax, ay, aw, ah, &dmg);
  int16_t hx = hero.x >> 4, hy = hero.y >> 4;
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = enemies[i];
    if (!e.type) continue;
    int16_t ex = e.x >> 4, ey = e.y >> 4;
    if (attacking && !e.iframes && overlap(ax, ay, aw, ah, ex, ey, ENEMY_W, ENEMY_W)) {
      enemyHit(i, dmg, dirOf(hx - ex, hy - ey));
      game.hitstop = HITSTOP;
      continue;
    }
    if (!overlap(hx, hy, HERO_W, HERO_W, ex, ey, ENEMY_W, ENEMY_W)) continue;
    uint8_t from = dirOf(ex - hx, ey - hy);   // hero -> enemy
    // The shield blocks a lunge from the front while the sword is down.
    if (e.state == ES_LUNGE && from == hero.dir && !hero.swing && !hero.spin) {
      knockVel(e.kbx, e.kby, from, KNOCK);
      knockVel(hero.kbx, hero.kby, (from + 2) & 3, KNOCK / 2);
      e.state = ES_REST;
      e.timer = CINDER_REST;
      fbBlock();
      continue;
    }
    if (heroHurt(from) && e.state == ES_LUNGE) { e.state = ES_REST; e.timer = CINDER_REST; }
  }
}

static void updatePickups() {
  bool age = !(game.tick & 3);
  int16_t hx = hero.x >> 4, hy = hero.y >> 4;
  for (uint8_t i = 0; i < MAX_PICKUPS; i++) {
    Pickup& p = pickups[i];
    if (!p.type) continue;
    if (overlap(hx, hy, HERO_W, HERO_W, p.x + 1, p.y, 6, 6)) {
      if (game.hearts < game.maxHearts) game.hearts++;
      fbPickup(p.type);
      p.type = P_NONE;
      continue;
    }
    if (age && !--p.life) p.type = P_NONE;
  }
}

uint8_t gameUpdate(uint8_t buttons) {
  game.tick++;
  if (game.hitstop) { game.hitstop--; return PLAY_NONE; }
  heroUpdate(buttons);
  enemiesUpdate();
  combat();
  updatePickups();
  if (!enemiesAlive()) {
    if (!game.waveTimer) game.waveTimer = WAVE_DELAY;
    else if (!--game.waveTimer) spawnWave();
  }
  return game.hearts ? PLAY_NONE : PLAY_DEAD;
}
