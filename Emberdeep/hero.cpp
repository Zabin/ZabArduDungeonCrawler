#include "hero.h"
#include "dungeon.h"
#include "game.h"
#include "feedback.h"
#include <string.h>

Hero hero;

void heroReset(int16_t x, int16_t y) {
  memset(&hero, 0, sizeof(hero));
  hero.x = x;
  hero.y = y;
  hero.dir = D_DOWN;
}

// Dexterity swings faster: 14 frames down to 9.
uint8_t heroSwingLen() { return SWING_FRAMES - statBonus(game.stat[S_DEX], 6); }
uint8_t heroChargeFull() { return CHARGE_FULL - statBonus(game.stat[S_DEX], 25); }
bool heroCharged() { return hero.charge >= heroChargeFull(); }

uint8_t dirOf(int16_t dx, int16_t dy) {
  int16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
  if (ax > ay) return dx > 0 ? D_RIGHT : D_LEFT;
  return dy > 0 ? D_DOWN : D_UP;
}

void knockVel(int8_t& vx, int8_t& vy, uint8_t d, uint8_t speed) {
  vx = DX[d] * (int8_t)speed;
  vy = DY[d] * (int8_t)speed;
}

int8_t knockDecay(int8_t v) {
  if (v > 0) return v - (v >> 2) - 1;
  if (v < 0) return v + ((-v) >> 2) + 1;
  return 0;
}

static const uint8_t DIR_BTN[4] = { BTN_UP, BTN_RIGHT, BTN_DOWN, BTN_LEFT };

void heroUpdate(uint8_t b) {
  bool aDown = b & BTN_A, aPressed = aDown && !(hero.prevButtons & BTN_A);
  hero.prevButtons = b;
  if (hero.iframes) hero.iframes--;

  // Knockback overrides walking.
  if (hero.kbx || hero.kby) {
    moveBody(hero.x, hero.y, hero.kbx, hero.kby, HERO_W, HERO_W, false);
    hero.kbx = knockDecay(hero.kbx);
    hero.kby = knockDecay(hero.kby);
  }

  // Sword: A swings; keep holding after the swing to charge; release a
  // full charge to spin.
  if (hero.spin) {
    hero.spin--;
  } else if (hero.swing) {
    hero.swing--;
  } else if (hero.charge) {
    if (aDown) {
      if (hero.charge < 255) hero.charge++;
      if (hero.charge == heroChargeFull()) fbCharged();
    } else {
      if (heroCharged()) { hero.spin = SPIN_FRAMES; fbSpin(); }
      hero.charge = 0;
      hero.fromSwing = false;
    }
  } else if (aPressed) {
    hero.swing = heroSwingLen();
    hero.fromSwing = true;
    fbSwing();
  } else if (aDown && hero.fromSwing) {
    hero.charge = 1;
  }
  if (!aDown && !hero.charge) hero.fromSwing = false;

  // Walking: not while swinging, spinning or knocked back. Charging walks
  // at half speed and keeps the facing.
  if (hero.swing || hero.spin || hero.kbx || hero.kby) return;
  int8_t mx = 0, my = 0;
  if (b & BTN_UP) my--;
  if (b & BTN_DOWN) my++;
  if (b & BTN_LEFT) mx--;
  if (b & BTN_RIGHT) mx++;
  if (!mx && !my) return;
  if (!hero.charge && !(b & DIR_BTN[hero.dir])) {
    for (uint8_t d = 0; d < 4; d++)
      if (b & DIR_BTN[d]) { hero.dir = d; break; }
  }
  // Dexterity: up to twice as fast.
  int16_t sp = HERO_SPEED + statBonus(game.stat[S_DEX], HERO_SPEED);
  if (mx && my) sp = sp * 11 / 16;
  if (hero.charge) sp >>= 1;
  moveBody(hero.x, hero.y, mx * sp, my * sp, HERO_W, HERO_W, true);
  hero.walk++;
}

// Sword arc: three 8x8 boxes, one per phase, swept from the hero's right
// hand side across the front to the left.
static void swingOffset(int8_t& ox, int8_t& oy, uint8_t& kind) {
  uint8_t d = hero.dir;
  int8_t fx = DX[d], fy = DY[d];
  int8_t sx = -fy, sy = fx;   // side: 90 degrees clockwise from the front
  uint8_t len3 = heroSwingLen(), s3 = hero.swing * 3;
  uint8_t phase = s3 > 2 * len3 ? 0 : (s3 > len3 ? 1 : 2);
  if (phase == 1) {
    ox = fx * 8; oy = fy * 8;
    kind = d;
  } else {
    int8_t s = phase == 0 ? 1 : -1;
    ox = fx * 6 + sx * s * 6;
    oy = fy * 6 + sy * s * 6;
    kind = ((ox > 0) == (oy > 0)) ? 4 : 5;
  }
}

// The 8 spin positions, clockwise from up.
static const int8_t SPIN_X[8] = { 0, 7, 9, 7, 0, -7, -9, -7 };
static const int8_t SPIN_Y[8] = { -9, -7, 0, 7, 9, 7, 0, -7 };
static const uint8_t SPIN_KIND[8] = { D_UP, 5, D_RIGHT, 4, D_DOWN, 5, D_LEFT, 4 };

bool heroBlade(int16_t& x, int16_t& y, uint8_t& kind) {
  int16_t cx = (hero.x >> 4) + HERO_W / 2, cy = (hero.y >> 4) + HERO_W / 2;
  int8_t ox, oy;
  if (hero.spin) {
    uint8_t i = (uint8_t)((SPIN_FRAMES - hero.spin) * 8 / SPIN_FRAMES + hero.dir * 2) & 7;
    ox = SPIN_X[i]; oy = SPIN_Y[i]; kind = SPIN_KIND[i];
  } else if (hero.swing) {
    swingOffset(ox, oy, kind);
  } else if (hero.charge) {
    // Held out in front while charging.
    ox = DX[hero.dir] * 7; oy = DY[hero.dir] * 7; kind = hero.dir;
  } else {
    return false;
  }
  x = cx + ox - 4;
  y = cy + oy - 4;
  return true;
}

bool heroAttackBox(int16_t& x, int16_t& y, uint8_t& w, uint8_t& h, uint8_t* damage) {
  int16_t cx = (hero.x >> 4) + HERO_W / 2, cy = (hero.y >> 4) + HERO_W / 2;
  if (hero.spin) {
    x = cx - 12; y = cy - 12; w = h = 24;
    *damage = 2;
    return true;
  }
  if (!hero.swing) return false;
  int8_t ox, oy;
  uint8_t kind;
  swingOffset(ox, oy, kind);
  x = cx + ox - 4; y = cy + oy - 4; w = h = 8;
  *damage = 1;
  return true;
}

bool heroHurt(uint8_t from, uint16_t damage) {
  if (hero.iframes || !game.hp) return false;
  // Dexterity dodges a share of the hits, on a counter rather than dice:
  // 1 in 4 at 8 points, 3 in 8 at 24, nearly 1 in 2 at most.
  uint8_t was = game.dodge;
  game.dodge += statFast(game.stat[S_DEX], 128);
  if (game.dodge < was) {
    hero.iframes = HERO_IFRAMES / 2;
    fbBlock();
    return false;
  }
  game.hp = game.hp > damage ? game.hp - damage : 0;
  hero.iframes = HERO_IFRAMES + statBonus(game.stat[S_GRD], 60);
  knockVel(hero.kbx, hero.kby, (from + 2) & 3, KNOCK);
  hero.swing = hero.charge = hero.spin = 0;
  fbHurt();
  return true;
}
