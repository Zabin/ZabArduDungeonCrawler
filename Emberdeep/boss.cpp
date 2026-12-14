#include "boss.h"
#include "game.h"
#include "hero.h"
#include "enemies.h"
#include "dungeon.h"
#include "feedback.h"
#include <string.h>

Boss boss;

void bossClear() { memset(&boss, 0, sizeof(boss)); }

bool bossAlive() { return boss.state != BS_NONE; }

uint8_t bossTelegraph() { return game.dungeon < 24 ? 50 - game.dungeon : 26; }

static uint8_t chainLength() { return game.dungeon < 16 ? 1 + game.dungeon / 8 : 3; }

void bossSpawn(uint8_t at) {
  bossClear();
  boss.x = (ROOM_PX_W / 2 - BOSS_W / 2) * FP;
  boss.y = (ROOM_PX_H / 2 - BOSS_W / 2) * FP;
  if (at == D_UP || at == D_DOWN) {   // the hall is open: no walls in the way
    boss.x -= 32 * FP;
    boss.y = (at == D_UP ? ROOM_PX_H - 8 - BOSS_W : 8) * FP;
  }
  // Quarter HP 40 x enemyScale() / 8: 40 in dungeon 1 (10 swings), 1950 at most.
  boss.hp = boss.maxHp = 5 * enemyScale();
#if TUNE_BOSS_HP != 100
  boss.hp = boss.maxHp = (uint32_t)boss.maxHp * TUNE_BOSS_HP / 100;
#endif
  boss.state = BS_WALK;
  boss.timer = 90;
  boss.chain = chainLength();
}

static void telegraph() {
  boss.attack = BS_CHARGE + rngRange(3);
  boss.state = BS_TELE;
  boss.timer = bossTelegraph();
  fbTelegraph(0);
}

// After an attack: the next one in the chain, or the stagger.
static void nextAttack() {
  if (--boss.chain) { telegraph(); return; }
  boss.state = BS_STAGGER;
  fbStagger();
  boss.timer = BOSS_STAGGER;
  boss.chain = chainLength();
}

static uint8_t moveBoss(int16_t dx, int16_t dy) {
  return moveBody(boss.x, boss.y, dx, dy, BOSS_W, BOSS_W, false);
}

void bossUpdate() {
  if (!boss.state) return;
  if (boss.iframes) boss.iframes--;
  if (boss.timer) boss.timer--;
  uint8_t aim = aim8(hero.x - boss.x - 3 * FP, hero.y - boss.y - 3 * FP);
  switch (boss.state) {
    case BS_WALK: {
      uint8_t d = dirOf(hero.x - boss.x, hero.y - boss.y);
      moveBoss(dirX(d) * 6, dirY(d) * 6);
      if (!boss.timer) telegraph();
      break;
    }
    case BS_TELE:
      if (boss.timer) break;
      boss.state = boss.attack;
      if (boss.attack == BS_CHARGE) { boss.dir8 = aim; boss.timer = 60; fbLunge(); }
      else if (boss.attack == BS_SLAM) { boss.timer = 12; fbSlam(); }
      else {
        // Spark fan: 3 sparks, 5 from dungeon 9.
        int16_t sx = boss.x + 4 * FP, sy = boss.y + 4 * FP;
        uint8_t spread = game.dungeon >= 9 ? 2 : 1;
        for (uint8_t k = 0; k <= 2 * spread; k++) fireShot(sx, sy, (aim + 8 - spread + k) & 7);
        boss.timer = 20;
      }
      break;
    case BS_CHARGE: {
      // Straight 40, diagonal 28 per axis; y is x a quarter turn on.
      static const int8_t CX[8] ROM = { 0, 28, 40, 28, 0, -28, -40, -28 };
      uint8_t d = boss.dir8;
      if (moveBoss(romS8(CX[d]), romS8(CX[(d + 6) & 7])) || !boss.timer) {
        fbSlam();   // into the wall
        nextAttack();
      }
      break;
    }
    case BS_STAGGER:
      if (!boss.timer) { boss.state = BS_WALK; boss.timer = 60 + rngRange(60); }
      break;
    default:   // BS_FAN, BS_SLAM: hold, then on
      if (!boss.timer) nextAttack();
      break;
  }
}

bool bossHit(uint16_t damage, bool bomb) {
  if (!boss.state || boss.iframes) return false;
  if (boss.state != BS_STAGGER && !bomb) return false;
  boss.iframes = ENEMY_IFRAMES;
  if (boss.hp > damage) {
    boss.hp -= damage;
    fbHit();
    return true;
  }
  boss.hp = 0;
  boss.state = BS_NONE;
  fbBlast();
  return true;
}
