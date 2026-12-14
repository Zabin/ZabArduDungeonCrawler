// Run state and the per-frame game update. Pure C++ (no Arduboy headers).
#pragma once
#include "config.h"

struct Game {
  uint16_t runSeed;
  uint16_t dungeonSeed;  // floorSeed(runSeed, dungeon)
  uint8_t dungeon;       // 1-based: which dungeon of the run
  uint8_t maxHearts;
  uint16_t hp;           // quarter hearts: 4 x maxHearts when full
  uint8_t hitstop;       // frames the action freezes after a sword hit
  uint8_t tick;          // frame counter for slow timers
  uint8_t room;          // room on screen (grid index)
  uint8_t keys;          // small keys held (this dungeon)
  uint8_t bigKey;        // big key held (this dungeon)
  uint8_t item;          // has the bomb bag (kept for the run)
  uint8_t bombs;         // 0-9
  uint8_t stat[4];       // Strength, Dexterity, Vitality, Guard: 0-255
  uint8_t points;        // unspent stat points
  uint8_t push;          // frames the hero has pushed against a closed gate
  uint8_t bHeld;         // frames B has been held (a short tap drops a bomb)
  uint8_t bombX, bombY;  // the bomb (room px, top left of its 8x8 sprite)
  uint8_t bombFuse;      // frames to the blast; 0 = no bomb
  uint8_t blast;         // frames of the blast ring still to draw
  uint8_t windUsed;      // Second Wind spent in this dungeon
};
extern Game game;

enum PlayResult : uint8_t { PLAY_NONE = 0, PLAY_DEAD, PLAY_NEXT };
enum Stat : uint8_t { S_STR = 0, S_DEX, S_VIT, S_GRD, S_COUNT };
#define STAT_MAX 99         // each stat stops here
#define POINTS_DUNGEON 3    // stat points at the stairs, +1 for a full clear

// Skills: four per stat (in Stat order), unlocked at 3, 8, 16 and 24 points.
enum Skill : uint8_t {
  SK_SUNDER, SK_QUAKE, SK_BARGE, SK_SHOCK,      // Strength: hits pierce armour; wider spin; dashes knock back; spins shoot sparks
  SK_DASH, SK_QUICK, SK_WHIRL, SK_FLURRY,       // Dexterity: double-tap dash; full speed charging; move while spinning; swing again sooner
  SK_HEARTY, SK_LAST, SK_WIND, SK_FEAST,        // Vitality: hearts drop twice as often; +50% damage on the last heart; survive a fatal hit once a dungeon; hearts heal double
  SK_REFLECT, SK_WARD, SK_STEADY, SK_BASTION,   // Guard: blocked sparks fly back; charging blocks sparks from all sides; no knockback; the shield covers the sides
  SK_COUNT };
#define SKILL_TIERS 4
inline uint8_t skillAt(uint8_t tier) { return tier ? tier * 8 : 3; }
inline bool hasSkill(uint8_t k) { return game.stat[k / SKILL_TIERS] >= skillAt(k % SKILL_TIERS); }

// Stat curves. Strength and Vitality grow without a cap; the others
// approach a cap: statBonus(s, full) = full * s / (s + 24).
uint8_t statBonus(uint8_t s, uint8_t full);
// The same, half way at 8 points: perks that should be felt early.
uint8_t statFast(uint8_t s, uint8_t full);
uint16_t heroDamage(uint8_t base);  // in quarter HP: base x (8 + Strength) / 2 (x 1.5 with Last Stand on the last heart)
// Enemies scale with the points a balanced hero is expected to have by
// now (gameExpected: per stat, with full clears: dungeon - 1, not capped), so every
// build choice matters at every depth; past about dungeon 85 the hero's
// stats are maxed and the scaling levels off (only the N / 2 term grows).
uint8_t gameExpected();
uint16_t enemyScale();              // HP x enemyScale() / 8: 8 + q + N/2
uint16_t enemyDamage(uint8_t base);  // quarter hearts: base x (32+6q-3 Guard)/32
#define HP_HEART 4                  // hp per heart
inline uint16_t gameFullHp() { return game.maxHearts * HP_HEART; }
void gameHeal(uint8_t q);   // quarter hearts, up to full
// Points for finishing the current dungeon: 1 + dungeon / 4, +1 for a
// full clear (every room but the start cleared).
uint8_t gamePointsEarned();
// Spends a point on a stat. False if none left or the stat is at 255.
bool gameRaiseStat(uint8_t s);

void gameNewRun(uint16_t seed);
// Generates the current dungeon from the seed and puts the hero in its
// start room.
void gameEnterDungeon();
// Builds room i and puts the hero at the door on side `at` (NONE = the
// middle of the room).
void gameEnterRoom(uint8_t i, uint8_t at);
// One frame of play. buttons: BTN_* bits. PLAY_NEXT: the hero took the
// exit of the boss room; go to dungeon + 1.
uint8_t gameUpdate(uint8_t buttons);

#define HITSTOP 2
#define PUSH_OPEN 12      // frames of pushing a gate to open it
#define BOMB_FUSE 90
#define BOMB_R 12         // blast box: 24 x 24 around the bomb's centre
#define BOMB_DAMAGE 3     // before Strength
#define MAX_BOMBS 9
