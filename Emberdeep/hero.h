// The hero: fixed-point movement, facing, sword swing, charged spin,
// knockback and invulnerability frames. Pure C++ (no Arduboy headers).
#pragma once
#include "config.h"
#include "game.h"

#define HERO_W 6             // hitbox, inside the 8x8 sprite (drawn 1 px up-left)
#define HERO_SPEED 16        // FP per frame: 1 px
#define HERO_DIAG 11         // per axis on diagonals (16 / sqrt 2)
#define SWING_FRAMES 14      // three hitbox phases; Dexterity shortens it (heroSwingLen)
#define CHARGE_FULL 40       // frames of holding A after a swing to charge the spin
#define SPIN_FRAMES 20
#define HERO_IFRAMES 60
#define KNOCK 48             // knockback speed, FP per frame (3 px); decays
#define DASH_TAP 12          // Dash: a second press of a direction within this many frames...
#define DASH_FRAMES 8        // ...dashes this long...
#define DASH_SPEED 48        // ...at 3 px a frame (24 px), safe from hits...
#define DASH_COOL 30         // ...then not again for half a second

struct Hero {
  int16_t x, y;      // hitbox top left, FP
  uint8_t dir;       // facing (Dir)
  uint8_t swing;     // frames left of the sword swing
  uint8_t charge;    // frames A has been held after a swing (0 = not charging)
  uint8_t spin;      // frames left of the spin attack
  uint8_t iframes;   // invulnerable while > 0
  int8_t kbx, kby;   // knockback velocity, FP per frame
  uint8_t walk;      // walk animation counter
  uint8_t prevButtons;
  bool fromSwing;    // A has been held since the swing started
  uint8_t dash;      // frames left of a dash (nothing can hurt the hero)
  uint8_t dashCool;  // frames until the next dash
  uint8_t tapDir;    // the last direction pressed (and the dash's direction)
  uint8_t tapTime;   // frames left to press it again for a dash
};
extern Hero hero;

void heroReset(int16_t x, int16_t y);
void heroUpdate(uint8_t buttons);
bool heroCharged();

// Attack boxes in room pixels. Returns false when the hero isn't attacking.
// *damage is 1 for the swing, 2 for the spin.
bool heroAttackBox(int16_t& x, int16_t& y, uint8_t& w, uint8_t& h, uint8_t* damage);
// Where the blade is drawn this frame (top left, room px) and which way it
// points: 0-3 = Dir, 4 = "\" diagonal, 5 = "/" diagonal. False = no blade.
bool heroBlade(int16_t& x, int16_t& y, uint8_t& kind);

// Knockback: sets a velocity of KNOCK (or `speed`) in direction d.
void knockVel(int8_t& vx, int8_t& vy, uint8_t d, uint8_t speed);
// One frame of knockback decay toward 0.
int8_t knockDecay(int8_t v);
// Direction (Dir) of the larger axis of (dx, dy).
uint8_t dirOf(int16_t dx, int16_t dy);

// Hurts the hero by `damage` hearts from direction `from` (Dir from the
// hero toward the attacker) unless invulnerable. Returns true if hurt.
bool heroHurt(uint8_t from, uint16_t damage);
uint8_t heroSwingLen();
inline uint8_t heroSpinR() { return hasSkill(SK_QUAKE) ? 20 : 12; }   // half the spin box
uint8_t heroChargeFull();   // CHARGE_FULL, shorter with Dexterity
