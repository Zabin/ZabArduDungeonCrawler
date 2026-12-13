#include "hero.h"
#include "dungeon.h"
#include "game.h"
#include "feedback.h"
#include "enemies.h"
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
  vx = dirX(d) * (int8_t)speed;
  vy = dirY(d) * (int8_t)speed;
}

int8_t knockDecay(int8_t v) {
  if (v > 0) return v - (v >> 2) - 1;
  if (v < 0) return v + ((-v) >> 2) + 1;
  return 0;
}


void heroUpdate(uint8_t b) {
  bool aDown = b & BTN_A, aPressed = aDown && !(hero.prevButtons & BTN_A);
  uint8_t newPress = b & ~hero.prevButtons;
  hero.prevButtons = b;
  if (hero.iframes) hero.iframes--;
  if (hero.dashCool) hero.dashCool--;
  if (hero.tapTime) hero.tapTime--;

  // Dash: press a direction twice quickly, with the sword down.
  for (uint8_t d = 0; d < 4; d++) {
    if (!(newPress & dirBtn(d))) continue;
    if (hero.tapTime && hero.tapDir == d && hasSkill(SK_DASH) && !hero.dashCool &&
        !hero.swing && !hero.spin && !hero.charge && !hero.dash) {
      hero.dash = DASH_FRAMES;
      hero.dashCool = DASH_FRAMES + DASH_COOL;
      hero.dir = d;
      hero.tapTime = 0;
      fbDodge();
    } else {
      hero.tapDir = d;
      hero.tapTime = DASH_TAP;
    }
  }

  // Knockback overrides walking.
  if (hero.kbx || hero.kby) {
    moveBody(hero.x, hero.y, hero.kbx, hero.kby, HERO_W, HERO_W, false);
    hero.kbx = knockDecay(hero.kbx);
    hero.kby = knockDecay(hero.kby);
  }

  if (hero.dash) {
    hero.dash--;
    moveBody(hero.x, hero.y, dirX(hero.tapDir) * DASH_SPEED, dirY(hero.tapDir) * DASH_SPEED, HERO_W, HERO_W, true);
    return;
  }

  // Sword: A swings; keep holding after the swing to charge; release a
  // full charge to spin. Flurry: a press in the second half of a swing
  // starts the next one.
  if (aPressed && hero.swing && hero.swing * 2 < heroSwingLen() && hasSkill(SK_FLURRY)) hero.swing = 0;
  if (hero.spin) {
    hero.spin--;
  } else if (hero.swing) {
    hero.swing--;
  } else if (hero.charge) {
    if (aDown) {
      if (hero.charge < 255) hero.charge++;
      if (hero.charge == heroChargeFull()) fbCharged();
    } else {
      if (heroCharged()) {
        hero.spin = SPIN_FRAMES;
        fbSpin();
        // Shockwave: four sparks of the hero's own, straight out.
        if (hasSkill(SK_SHOCK))
          for (uint8_t d = 0; d < 8; d += 2)
            if (Shot* s = fireShot(hero.x + FP, hero.y + FP, d)) s->life = 255;
      }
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

  // Walking: not while swinging, spinning (but Whirl) or knocked back.
  // Charging walks at half speed (full with Quickstep) and keeps the
  // facing, as does spinning.
  if (hero.swing || (hero.spin && !hasSkill(SK_WHIRL)) || hero.kbx || hero.kby) return;
  int8_t mx = 0, my = 0;
  if (b & BTN_UP) my--;
  if (b & BTN_DOWN) my++;
  if (b & BTN_LEFT) mx--;
  if (b & BTN_RIGHT) mx++;
  if (!mx && !my) return;
  if (!hero.charge && !hero.spin && !(b & dirBtn(hero.dir))) {
    for (uint8_t d = 0; d < 4; d++)
      if (b & dirBtn(d)) { hero.dir = d; break; }
  }
  // Dexterity: up to twice as fast.
  int16_t sp = HERO_SPEED + statBonus(game.stat[S_DEX], HERO_SPEED);
  if (mx && my) sp = sp * 11 / 16;
  if (hero.charge && !hasSkill(SK_QUICK)) sp >>= 1;
  moveBody(hero.x, hero.y, mx * sp, my * sp, HERO_W, HERO_W, true);
  hero.walk++;
}

// The 8 spin positions, clockwise from up.
// y is x a quarter turn (two steps) on.
static const int8_t SPIN_X[8] ROM = { 0, 7, 9, 7, 0, -7, -9, -7 };
static const uint8_t SPIN_KIND[8] ROM = { D_UP, 5, D_RIGHT, 4, D_DOWN, 5, D_LEFT, 4 };

// Toward the hero by one pixel.
static int8_t inward(int8_t v) { return v - (v > 0) + (v < 0); }

// Sword arc: three 8x8 boxes, one per phase, swept from the hero's right
// hand side across the front to the left: the spin's positions either side
// of the facing and in front, one pixel closer in.
static void swingOffset(int8_t& ox, int8_t& oy, uint8_t& kind) {
  uint8_t len3 = heroSwingLen(), s3 = hero.swing * 3;
  uint8_t phase = s3 > 2 * len3 ? 0 : (s3 > len3 ? 1 : 2);
  uint8_t i = (hero.dir * 2 + 1 - phase) & 7;
  ox = inward(romS8(SPIN_X[i]));
  oy = inward(romS8(SPIN_X[(i + 6) & 7]));
  kind = romU8(SPIN_KIND[i]);
}

bool heroBlade(int16_t& x, int16_t& y, uint8_t& kind) {
  int16_t cx = (hero.x >> 4) + HERO_W / 2, cy = (hero.y >> 4) + HERO_W / 2;
  int8_t ox, oy;
  if (hero.spin) {
    uint8_t i = (uint8_t)((SPIN_FRAMES - hero.spin) * 8 / SPIN_FRAMES + hero.dir * 2) & 7;
    ox = romS8(SPIN_X[i]); oy = romS8(SPIN_X[(i + 6) & 7]); kind = romU8(SPIN_KIND[i]);
  } else if (hero.swing) {
    swingOffset(ox, oy, kind);
  } else if (hero.charge) {
    // Held out in front while charging.
    ox = dirX(hero.dir) * 7; oy = dirY(hero.dir) * 7; kind = hero.dir;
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
    uint8_t r = heroSpinR();   // 12, 20 with Quake
    x = cx - r; y = cy - r; w = h = 2 * r;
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
  if (hero.iframes || hero.dash || !game.hp) return false;
  // Dexterity dodges a share of the hits, on a counter rather than dice:
  // 1 in 4 at 8 points, 3 in 8 at 24, nearly 1 in 2 at most.
  uint8_t was = game.dodge;
  game.dodge += statFast(game.stat[S_DEX], 128);
  if (game.dodge < was) {
    hero.iframes = HERO_IFRAMES / 2;
    fbDodge();
    return false;
  }
  // Second Wind: once a dungeon, a fatal hit leaves a quarter heart.
  if (damage >= game.hp && hasSkill(SK_WIND) && !game.windUsed) {
    game.windUsed = 1;
    damage = game.hp - 1;
    fbSkill();
  }
  game.hp = game.hp > damage ? game.hp - damage : 0;
  hero.iframes = HERO_IFRAMES + statBonus(game.stat[S_GRD], 60);
  if (!hasSkill(SK_STEADY)) knockVel(hero.kbx, hero.kby, (from + 2) & 3, KNOCK);
  hero.swing = hero.charge = hero.spin = 0;
  fbHurt();
  return true;
}
