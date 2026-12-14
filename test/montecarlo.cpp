// Monte Carlo playtesting: seeded runs played by a scripted bot through the
// real game code (gameUpdate, the same button bytes a player sends), with
// per-run and per-dungeon CSV for tools/mc_report.py. Modelled on
// ZabArduMaze's test/montecarlo.cpp.
//
//   make -C test mc
//   test/mc --runs 500 --bot average --build even --out build/mc/x
//       writes build/mc/x.runs.csv and build/mc/x.dungeons.csv
//   test/mc --replay SEED --bot average      one run, traced (events, and a
//                                            line a second of play)
//   test/mc --immortal ...                   the hero can't die: maps, pacing
//
// The bot sees the whole dungeon map (a player has to explore, so it is
// optimistic about navigation) but only reacts to an enemy's warning after
// its reaction delay, and misses some warnings. A dungeon that takes more
// than --cap minutes counts as "stuck", not as a death.
//   novice   reacts after 24 frames, misses 30% of warnings, fumbles often
//   average  12 frames, misses 10%, fumbles now and then
//   expert   4 frames, misses none, no fumbles
// Builds (how level-up points are spent): even, str, dex, vit, grd, tank
// (vit+grd), bruiser (str+vit), nodex (str+vit+grd), random.
// Policies: clear (clear every room: +1 point) or rush (straight to the boss,
// fighting only what is close).
#include "../Emberdeep/game.h"
#include "../Emberdeep/dungeon.h"
#include "../Emberdeep/hero.h"
#include "../Emberdeep/enemies.h"
#include "../Emberdeep/boss.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <random>
#include <string>

extern int fbKills, fbHurts, fbBlocks, fbBlasts, fbHits, fbPickups;

// ---------------------------------------------------------------- options

struct BotSkill { const char* name; uint8_t react; uint8_t missPct; uint8_t fumblePermille; };
static const BotSkill SKILLS[] = { { "novice", 24, 30, 4 }, { "average", 12, 10, 1 }, { "expert", 4, 0, 0 } };

struct Build { const char* name; uint8_t w[S_COUNT]; };
static const Build BUILDS[] = {
  { "even", { 1, 1, 1, 1 } }, { "str", { 1, 0, 0, 0 } }, { "dex", { 0, 1, 0, 0 } },
  { "vit", { 0, 0, 1, 0 } },  { "grd", { 0, 0, 0, 1 } }, { "tank", { 0, 0, 1, 1 } },
  { "bruiser", { 1, 0, 1, 0 } }, { "nodex", { 1, 0, 1, 1 } }, { "random", { 0, 0, 0, 0 } },
};

struct Options {
  int runs = 200;
  uint32_t seed = 1;
  const BotSkill* skill = &SKILLS[1];
  const Build* build = &BUILDS[0];
  bool rush = false;
  bool immortal = false;
  int start = 1;        // first dungeon of a run (--start)
  bool maxed = false;    // start with every stat at STAT_MAX (--maxed)
  int maxDepth = 40;     // stop a run here (counts as "maxdepth")
  int capMin = 12;       // minutes of play on one dungeon before "stuck"
  int replay = -1;
  std::string out;
};
static Options opt;
static std::mt19937 rnd;
static bool trace;
static void tracef(const char* fmt, ...) __attribute__((format(printf, 1, 2)));

static int rndPct() { return rnd() % 100; }

// ---------------------------------------------------------------- geometry

static int16_t hx() { return hero.x >> 4; }
static int16_t hy() { return hero.y >> 4; }
static int16_t hcx() { return hx() + 3; }
static int16_t hcy() { return hy() + 3; }
static int16_t ecx(const Enemy& e) { return (e.x >> 4) + 3; }
static int16_t ecy(const Enemy& e) { return (e.y >> 4) + 3; }
static int16_t bcx() { return (boss.x >> 4) + 6; }
static int16_t bcy() { return (boss.y >> 4) + 6; }
static int16_t iabs(int16_t v) { return v < 0 ? -v : v; }
static int16_t cheb(int16_t dx, int16_t dy) { return iabs(dx) > iabs(dy) ? iabs(dx) : iabs(dy); }

#define DIR_BTN BTN_OF_DIR
static const int8_t DYQ[4] = { -1, 0, 1, 0 };
static const char* DIR_NAME = "URDL";

static uint8_t tileOf(int16_t px, int16_t py) {
  int16_t tx = px >> 3, ty = py >> 3;
  if (tx < 0) tx = 0;
  if (ty < 0) ty = 0;
  if (tx >= ROOM_W) tx = ROOM_W - 1;
  if (ty >= ROOM_H) ty = ROOM_H - 1;
  return ty * ROOM_W + tx;
}
static uint8_t heroTile() { return tileOf(hcx(), hcy()); }

// Buttons that move the hero's top left toward (x, y) in FP.
static uint8_t steerTo(int16_t x, int16_t y) {
  uint8_t b = 0;
  int16_t dx = x - hero.x, dy = y - hero.y;
  // Within half a step counts as there (Dexterity makes steps up to 2 px).
  int16_t tol = (HERO_SPEED + statBonus(game.stat[S_DEX], HERO_SPEED)) / 2 + 1;
  if (dx > tol) b |= BTN_RIGHT; else if (dx < -tol) b |= BTN_LEFT;
  if (dy > tol) b |= BTN_DOWN; else if (dy < -tol) b |= BTN_UP;
  return b;
}
static uint8_t steerTile(uint8_t t) { return steerTo(((t % ROOM_W) * 8 + 1) * FP, ((t / ROOM_W) * 8 + 1) * FP); }

// ---------------------------------------------------------------- room BFS

static uint8_t parentOf[ROOM_TILES];
static bool blockedT[ROOM_TILES];

// Tiles near enemies (and the Warden) count as blocked for walking, so
// paths go around them.
static void markBlocked(int16_t margin) {
  // Border tiles (the doorways) too: only takeDoor() walks out on purpose.
  for (uint8_t t = 0; t < ROOM_TILES; t++) {
    uint8_t x = t % ROOM_W, y = t / ROOM_W;
    blockedT[t] = getTile(x, y) != T_FLOOR || !x || !y || x == ROOM_W - 1 || y == ROOM_H - 1;
  }
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type) continue;
    for (int16_t y = ecy(e) - margin; y <= ecy(e) + margin; y += 4)
      for (int16_t x = ecx(e) - margin; x <= ecx(e) + margin; x += 4) blockedT[tileOf(x, y)] = true;
  }
  if (bossAlive() && boss.state != BS_STAGGER)
    for (int16_t y = bcy() - 7; y <= bcy() + 7; y += 7)
      for (int16_t x = bcx() - 7; x <= bcx() + 7; x += 7) blockedT[tileOf(x, y)] = true;
  blockedT[heroTile()] = false;
}

// Breadth-first search from the hero's tile to the nearest tile where
// goal(t) holds. Returns the first tile to step to (the start tile if it is
// already a goal), or NONE.
template <class F> static uint8_t bfs(F goal, uint8_t* reached = 0) {
  uint8_t queue[ROOM_TILES];
  uint8_t head = 0, tail = 0, start = heroTile();
  memset(parentOf, NONE, sizeof(parentOf));
  parentOf[start] = start;
  queue[tail++] = start;
  while (head < tail) {
    uint8_t t = queue[head++];
    if (goal(t)) {
      if (reached) *reached = t;
      while (parentOf[t] != start && t != start) t = parentOf[t];
      return t;
    }
    int8_t x = t % ROOM_W, y = t / ROOM_W;
    for (uint8_t d = 0; d < 4; d++) {
      int8_t nx = x + DX[d], ny = y + DYQ[d];
      if (!inRoom(nx, ny)) continue;
      uint8_t n = ny * ROOM_W + nx;
      if (parentOf[n] != NONE || blockedT[n]) continue;
      parentOf[n] = t;
      queue[tail++] = n;
    }
  }
  return NONE;
}

// Walks toward the nearest goal tile; NONE-safe: 0 buttons if unreachable.
template <class F> static uint8_t walkTo(F goal, bool* ok = 0) {
  uint8_t step = bfs(goal);
  if (ok) *ok = step != NONE;
  return step == NONE ? 0 : steerTile(step);
}

// ---------------------------------------------------------------- bot state

struct Bot {
  uint8_t room;
  uint8_t teleSeen[MAX_ENEMIES], prevState[MAX_ENEMIES];
  bool noticed[MAX_ENEMIES];
  uint8_t bossSeen, bossPrev;
  bool bossNoticed;
  uint8_t shotSeen[MAX_SHOTS];
  bool shotNoticed[MAX_SHOTS];
  uint8_t fumble, fumbleBtn;
  uint8_t bombPhase, bombTile;
  bool prevA;
  uint16_t targetFrames[MAX_ENEMIES];   // frames spent fighting each enemy
  uint16_t ignore;         // enemy slots given up on in this room (bits)
  const char* doing;
};
static Bot bot;
// Frames since the last sign of progress (a kill, damage dealt, a pickup, a
// new room); past UNSTICK the bot moves at random for a moment, as a person
// would try something else. Counted, as a measure of the bot's own limits.
#define UNSTICK 600
static uint16_t idleFrames;
static uint32_t unsticks;
static bool gaveUp[GRID_N];   // rooms the bot couldn't clear (this dungeon)

static void botNewRoom() {
  uint8_t keepFumble = bot.fumble;
  memset(&bot, 0, sizeof(bot));
  bot.room = game.room;
  bot.fumble = keepFumble;
}

static void perceive() {
  if (bot.room != game.room) botNewRoom();
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type) { bot.teleSeen[i] = 0; bot.prevState[i] = 0; continue; }
    if (e.state == ES_TELEGRAPH) {
      if (bot.prevState[i] != ES_TELEGRAPH) { bot.teleSeen[i] = 0; bot.noticed[i] = rndPct() >= opt.skill->missPct; }
      if (bot.teleSeen[i] < 255) bot.teleSeen[i]++;
    } else if (e.state != ES_LUNGE) {
      bot.noticed[i] = false;
    }
    bot.prevState[i] = e.state;
  }
  if (boss.state == BS_TELE) {
    if (bot.bossPrev != BS_TELE) { bot.bossSeen = 0; bot.bossNoticed = rndPct() >= opt.skill->missPct; }
    if (bot.bossSeen < 255) bot.bossSeen++;
  } else if (boss.state != BS_CHARGE && boss.state != BS_SLAM && boss.state != BS_FAN) {
    bot.bossNoticed = false;
  }
  bot.bossPrev = boss.state;
  for (uint8_t s = 0; s < MAX_SHOTS; s++) {
    if (!shots[s].life) { bot.shotSeen[s] = 0; continue; }
    if (!bot.shotSeen[s]) bot.shotNoticed[s] = rndPct() >= opt.skill->missPct;
    if (bot.shotSeen[s] < 255) bot.shotSeen[s]++;
  }
}

// The enemy's warning or attack has been seen (after the reaction delay).
static bool aware(uint8_t i) {
  const Enemy& e = enemies[i];
  if (!bot.noticed[i]) return false;
  return e.state == ES_LUNGE || (e.state == ES_TELEGRAPH && bot.teleSeen[i] >= opt.skill->react);
}
// Seen, and about to land: the last 20 frames of a wind-up, or the attack
// itself. Defending earlier only costs attacks.
static bool urgent(uint8_t i) {
  const Enemy& e = enemies[i];
  return aware(i) && (e.state == ES_LUNGE || e.timer <= 20);
}
static bool bossAware() {
  if (!bot.bossNoticed) return false;
  return boss.state != BS_TELE || bot.bossSeen >= opt.skill->react;
}

// Turns to face d without walking far: one frame of the direction.
static uint8_t face(uint8_t d) { return hero.dir == d ? 0 : DIR_BTN[d]; }

// ---------------------------------------------------------------- threats

// Moves to the nearest tile at least r px (Chebyshev, centre to centre)
// from (cx, cy).
// Next to a doorway (or on the border): a knockback there, or a step too
// far, takes the hero out of the room.
static bool nearDoor(uint8_t tx, uint8_t ty) {
  if (tx < 1 || ty < 1 || tx > ROOM_W - 2 || ty > ROOM_H - 2) return true;
  return (ty == DOOR_EW_Y && (tx <= 2 || tx >= ROOM_W - 3)) ||
         ((tx == DOOR_NS_X || tx == DOOR_NS_X + 1) && (ty <= 1 || ty >= ROOM_H - 2));
}

static uint8_t fleeFrom(int16_t cx, int16_t cy, int16_t r) {
  markBlocked(4);
  bool ok;
  uint8_t b = walkTo([&](uint8_t t) {
    uint8_t tx = t % ROOM_W, ty = t / ROOM_W;
    if (nearDoor(tx, ty)) return false;
    int16_t x = tx * 8 + 4, y = ty * 8 + 4;
    if (cheb(x - cx, y - cy) < r) return false;
    // Not into another awake Clinker's slam either.
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
      const Enemy& e = enemies[i];
      if (e.type == E_CLINKER && e.state != ES_REST && cheb(x - ecx(e), y - ecy(e)) < 20) return false;
    }
    return true;
  }, &ok);
  if (ok && b) return b;
  // Nowhere to go by the map: the open step (of 8) that gains the most
  // distance, so a cornered hero slides along the wall instead of pushing
  // into it.
  static const int8_t SX[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, SY[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
  uint8_t best = 0;
  int16_t bestD = -1;
  for (uint8_t d = 0; d < 8; d++) {
    int16_t nx = hx() + SX[d] * 3, ny = hy() + SY[d] * 3;
    if (boxBlocked(nx, ny, HERO_W, HERO_W)) continue;
    int16_t dist = cheb(nx + 3 - cx, ny + 3 - cy);
    if (dist > bestD) { bestD = dist; best = d; }
  }
  if (bestD < 0) {
    int16_t dx = hcx() - cx, dy = hcy() - cy;
    return (dx >= 0 ? BTN_RIGHT : BTN_LEFT) | (dy >= 0 ? BTN_DOWN : BTN_UP);
  }
  return (SX[best] > 0 ? BTN_RIGHT : SX[best] < 0 ? BTN_LEFT : 0) |
         (SY[best] > 0 ? BTN_DOWN : SY[best] < 0 ? BTN_UP : 0);
}

// Would a swing now reach enemy e? (Its box within the swing's middle box,
// 8 px ahead, plus a little.)
static bool inReach(const Enemy& e) {
  int16_t dx = ecx(e) - hcx(), dy = ecy(e) - hcy();
  int16_t along = iabs(dx) >= iabs(dy) ? iabs(dx) : iabs(dy);
  int16_t side = iabs(dx) >= iabs(dy) ? iabs(dy) : iabs(dx);
  return along <= 14 && side <= 6;
}

// Reacts to warnings, attacks and sparks it has seen. Returns true and the
// buttons in b if something needed a reaction.
static bool threats(uint8_t& b) {
  // The Warden.
  if (bossAlive() && boss.state != BS_STAGGER) {
    int16_t dx = bcx() - hcx(), dy = bcy() - hcy();
    bool seen = bossAware();
    uint8_t attack = boss.state == BS_TELE ? boss.attack : boss.state;
    if (seen && attack == BS_SLAM && cheb(dx, dy) < 30) { bot.doing = "flee slam"; b = fleeFrom(bcx(), bcy(), 32); return true; }
    if (seen && boss.state == BS_CHARGE) {
      // Out of its line, to the side with more room.
      static const int8_t X8[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, Y8[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
      int16_t vx = X8[boss.dir8], vy = Y8[boss.dir8];
      int16_t cross = -dx * vy + dy * vx;   // which side of its line the hero is on
      int16_t lateral = iabs(cross);
      if (lateral < 14 * (vx && vy ? 1 : 1)) {
        int16_t px = -vy, py = vx;          // perpendicular
        if (cross > 0) { px = -px; py = -py; }   // toward the side the hero is already on
        b = (px > 0 ? BTN_RIGHT : px < 0 ? BTN_LEFT : 0) | (py > 0 ? BTN_DOWN : py < 0 ? BTN_UP : 0);
        bot.doing = "dodge charge";
        return true;
      }
    }
    if (seen && attack == BS_FAN) { bot.doing = "block fan"; b = face(dirOf(dx, dy)); return true; }
    // A charge is coming: sidestep across its line while it warns, so its
    // aim (taken when the warning ends) is already behind the hero.
    if (seen && boss.state == BS_TELE && attack == BS_CHARGE) {
      bool horiz = iabs(dx) >= iabs(dy);   // its line is mostly horizontal: step up or down
      uint8_t d;
      if (horiz) d = hcy() < ROOM_PX_H / 2 ? D_DOWN : D_UP;
      else d = hcx() < ROOM_PX_W / 2 ? D_RIGHT : D_LEFT;
      // Keep going the same way once started, unless a wall is close.
      static uint8_t strafe = NONE;
      if (strafe != NONE && (strafe & 1) == (d & 1)) d = strafe;
      int16_t nx = hcx() + DX[d] * 6, ny = hcy() + DYQ[d] * 6;
      if (!inRoom(nx >> 3, ny >> 3) || getTile(nx >> 3, ny >> 3) != T_FLOOR) d = (d + 2) & 3;
      strafe = d;
      bot.doing = "sidestep charge";
      b = DIR_BTN[d];
      return true;
    }
    if (cheb(dx, dy) < 24) { bot.doing = "keep away"; b = fleeFrom(bcx(), bcy(), 28); return true; }
  }
  // Sparks heading for the hero.
  for (uint8_t s = 0; s < MAX_SHOTS; s++) {
    const Shot& sh = shots[s];
    if (!sh.life || !bot.shotNoticed[s] || bot.shotSeen[s] < opt.skill->react / 2) continue;
    int16_t dx = hcx() - ((sh.x >> 4) + 2), dy = hcy() - ((sh.y >> 4) + 2);
    if (dx * sh.vx + dy * sh.vy <= 0 || cheb(dx, dy) > 24) continue;   // moving away or not close yet
    int16_t lateral = iabs(dx * sh.vy - dy * sh.vx) / (iabs(sh.vx) > iabs(sh.vy) ? iabs(sh.vx) : iabs(sh.vy));
    if (lateral > 7) continue;
    bot.doing = "block spark";
    b = hero.swing ? 0 : face(dirOf(-dx, -dy));
    return true;
  }
  // A winding-up enemy in reach: hit it (a hit breaks a wind-up) before
  // defending against anything else. Enemies die in one or two hits.
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || e.state != ES_TELEGRAPH || !aware(i) || !inReach(e)) continue;
    int16_t dx = ecx(e) - hcx(), dy = ecy(e) - hcy();
    if (enemyArmoured(e, dirOf(-dx, -dy))) continue;
    bot.doing = "break warning";
    uint8_t want = dirOf(dx, dy);
    b = hero.dir != want ? DIR_BTN[want] : (bot.prevA || hero.swing) ? 0 : BTN_A;
    return true;
  }
  // Enemy warnings and attacks.
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || !urgent(i)) continue;
    int16_t dx = ecx(e) - hcx(), dy = ecy(e) - hcy();
    if (e.type == E_CLINKER) {
      // Winding up, in reach and not facing the hero: a hit breaks the
      // wind-up, which beats running. Otherwise (its armour toward the
      // hero, or the slam already falling) get out of the ring.
      if (e.state == ES_TELEGRAPH && inReach(e) && !enemyArmoured(e, dirOf(-dx, -dy))) {
        bot.doing = "break slam";
        uint8_t want = dirOf(dx, dy);
        b = hero.dir != want ? DIR_BTN[want] : (bot.prevA || hero.swing) ? 0 : BTN_A;
        return true;
      }
      if (cheb(dx, dy) < 20) { bot.doing = "flee slam"; b = fleeFrom(ecx(e), ecy(e), 22); return true; }
      continue;
    }
    // Flickers and Ashmaws attack with sparks: those are blocked as they come.
    if (e.type == E_FLICKER || e.type == E_MAW) continue;
    // A Cinderling lunges along a line, 48 px; an Emberwing dives from close.
    if (e.type == E_CINDER && ((iabs(dx) > 6 && iabs(dy) > 6) || cheb(dx, dy) > 56)) continue;
    // Time to walk in and hit it before it lunges? Then the fight goes on.
    if (e.type == E_CINDER && e.state == ES_TELEGRAPH) {
      int16_t walk = cheb(dx, dy) - 12;
      int16_t speed = (HERO_SPEED + statBonus(game.stat[S_DEX], HERO_SPEED)) / 16;
      if (walk / (speed ? speed : 1) + 10 < e.timer) continue;
    }
    // An Emberwing is fought while it hovers; the shield only for its dive.
    if (e.type == E_WING && (e.state != ES_LUNGE || cheb(dx, dy) > 48)) continue;
    // In reach and still warning: hit it, which cancels the attack.
    if (e.state == ES_TELEGRAPH && inReach(e)) {
      bot.doing = "interrupt";
      uint8_t want = dirOf(dx, dy);
      b = hero.dir != want ? DIR_BTN[want] : (bot.prevA || hero.swing) ? 0 : BTN_A;
      return true;
    }
    bot.doing = "shield";
    b = hero.swing ? 0 : face(dirOf(dx, dy));
    return true;
  }
  return false;
}

// ---------------------------------------------------------------- fighting

static bool fightWanted() {
  if (bossAlive()) return true;
  if (!enemiesAlive()) return false;
  if (roomKind(game.room) == K_BOSS) return true;
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || (bot.ignore & (1u << i))) continue;
    if (!opt.rush || cheb(ecx(e) - hcx(), ecy(e) - hcy()) < 40) return true;
  }
  return false;
}

// Attacks the nearest enemy (or the staggered Warden): line up next to it,
// face it, swing.
static uint8_t fight() {
  int16_t tx, ty, tw;   // target top left (px) and size
  uint8_t pick = NONE;
  if (bossAlive()) {
    // Go in only while the daze lasts long enough to get there and swing,
    // and back off before it wakes up.
    int16_t dist = cheb(bcx() - hcx(), bcy() - hcy()) - 14;
    int16_t speed = (HERO_SPEED + statBonus(game.stat[S_DEX], HERO_SPEED)) / 16;
    int16_t need = (dist > 0 ? dist : 0) / (speed ? speed : 1) + heroSwingLen() + 4;
    if (boss.state != BS_STAGGER || boss.timer < need) {
      bot.doing = "wait for stagger";
      return fleeFrom(bcx(), bcy(), 28);
    }
    tx = boss.x >> 4; ty = boss.y >> 4; tw = BOSS_W;
  } else {
    int16_t best = 32767;
    for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
      const Enemy& e = enemies[i];
      if (!e.type || (bot.ignore & (1u << i))) continue;
      int16_t d = cheb(ecx(e) - hcx(), ecy(e) - hcy());
      if (d < best) { best = d; pick = i; }
    }
    if (pick == NONE) return 0;
    if (++bot.targetFrames[pick] > 900) {   // 15 s on it: over a pit, or the bot can't reach it
      bot.ignore |= 1u << pick;
      gaveUp[game.room] = true;
      return 0;
    }
    tx = enemies[pick].x >> 4; ty = enemies[pick].y >> 4; tw = ENEMY_W;
  }
  int16_t cx = tx + tw / 2, cy = ty + tw / 2;
  int16_t dx = cx - hcx(), dy = cy - hcy();
  // The spot: next to it with a 4 px gap, on the side the hero is on.
  const int16_t GAP = 4;
  int16_t sx, sy;
  // The side of the target the hero attacks from (D_*: where the hero
  // stands): the side it is on, unless that is an awake Clinker's armoured
  // front. Then go round to the nearer flank (a clang there knocks the hero
  // back, out of a door if one is behind).
  // The spot must also be inside the room and clear of the doorways, or
  // walking there leaves the room (and its enemies reset).
  uint8_t near = dirOf(-dx, -dy), side8 = near;
  bool flank = false;
  {
    uint8_t a = (near + 1) & 3, c = (near + 3) & 3;
    if ((DX[a] * -dx + DYQ[a] * -dy) < (DX[c] * -dx + DYQ[c] * -dy)) { uint8_t t = a; a = c; c = t; }
    const uint8_t order[4] = { near, a, c, (uint8_t)((near + 2) & 3) };
    for (uint8_t k = 0; k < 4; k++) {
      uint8_t s = order[k];
      if (pick != NONE) {
        const Enemy& e = enemies[pick];
        if (e.type == E_CLINKER && e.state != ES_REST && s == e.dir) continue;   // its armoured front
      }
      int16_t px, py;
      if (s == D_LEFT) { px = tx - GAP - HERO_W; py = cy - 3; }
      else if (s == D_RIGHT) { px = tx + tw + GAP; py = cy - 3; }
      else if (s == D_UP) { py = ty - GAP - HERO_W; px = cx - 3; }
      else { py = ty + tw + GAP; px = cx - 3; }
      if (px < 0 || py < 0 || nearDoor((px + 3) >> 3, (py + 3) >> 3)) continue;
      side8 = s;
      break;
    }
    flank = side8 != near;
  }
  if (side8 == D_LEFT) { sx = tx - GAP - HERO_W; sy = cy - 3; }
  else if (side8 == D_RIGHT) { sx = tx + tw + GAP; sy = cy - 3; }
  else if (side8 == D_UP) { sy = ty - GAP - HERO_W; sx = cx - 3; }
  else { sy = ty + tw + GAP; sx = cx - 3; }
  uint8_t want = (side8 + 2) & 3;
  // In reach of the swing's middle box (8 px ahead, 8 x 8) from here?
  int16_t along = iabs(dx) >= iabs(dy) ? iabs(dx) : iabs(dy);
  int16_t side = iabs(dx) >= iabs(dy) ? iabs(dy) : iabs(dx);
  bool there = (iabs(sx - hx()) <= 2 && iabs(sy - hy()) <= 3) ||
               (!flank && along <= 11 + tw / 2 && along >= tw / 2 + 4 && side <= 4 + tw / 2 - 1);
  if (there) {
    bot.doing = "swing";
    if (hero.dir != want) return DIR_BTN[want];
    if (bot.prevA || hero.swing) return 0;
    return BTN_A;
  }
  bot.doing = "approach";
  uint8_t spot = tileOf(sx + 3, sy + 3);
  if (heroTile() != spot) {
    markBlocked(2);
    bool ok;
    uint8_t b = walkTo([&](uint8_t t) { return t == spot; }, &ok);
    if (ok && b) return b;
  }
  return steerTo(sx * FP, sy * FP);
}

// ---------------------------------------------------------------- navigation

// Can the hero go through door d of room i now (gates included)?
static bool canPass(uint8_t i, uint8_t d) {
  if (!roomDoor(i, d)) return false;
  uint8_t g = edgeGate(i, d);
  if (g == GATE_LOCK) return game.keys > 0;
  if (g == GATE_BOSS) return game.bigKey;
  if (g == GATE_CRACK) return game.bombs > 0;
  return true;
}

static bool contentLeft(uint8_t i) {
  uint8_t k = roomKind(i);
  return (k == K_KEY || k == K_ITEM || k == K_BIGKEY) && !(roomFlags[i] & RF_TAKEN);
}

// The first door to take toward the room the bot wants next, or NONE.
static uint8_t nextDoor(uint8_t* goalRoom) {
  uint8_t dist[GRID_N], first[GRID_N], queue[GRID_N];
  memset(dist, NONE, sizeof(dist));
  uint8_t head = 0, tail = 0;
  dist[game.room] = 0;
  first[game.room] = NONE;
  queue[tail++] = game.room;
  uint8_t best = NONE, bestRank = 9, boss = NONE;
  while (head < tail) {
    uint8_t r = queue[head++];
    uint8_t flags = roomFlags[r], k = roomKind(r);
    uint8_t rank = 9;
    if (r != game.room) {
      if (contentLeft(r)) rank = 0;
      else if (!(flags & RF_VISITED)) rank = 1;
      else if (!opt.rush && !(flags & RF_CLEARED) && !gaveUp[r] && k != K_START && k != K_BOSS) rank = 2;
      if (k == K_BOSS) boss = r;
    }
    if (rank < bestRank) { bestRank = rank; best = r; if (rank == 0) break; }
    if (k == K_BOSS && r != game.room) continue;   // the boss room is a dead end
    for (uint8_t d = 0; d < 4; d++) {
      if (!canPass(r, d)) continue;
      uint8_t n = roomNext(r, d);
      if (dist[n] != NONE) continue;
      dist[n] = dist[r] + 1;
      first[n] = r == game.room ? d : first[r];
      queue[tail++] = n;
    }
  }
  // Rushing: the boss as soon as it can be reached.
  if (boss != NONE && (opt.rush || best == NONE || bestRank > 1)) {
    if (opt.rush || best == NONE) best = boss;
  }
  if (best == NONE) return NONE;
  if (goalRoom) *goalRoom = best;
  return first[best];
}

// Tiles of door d: the edge tile and the one just inside.
static uint8_t doorTile(uint8_t d, bool inside, uint8_t k) {
  int8_t x = DOOR_NS_X + k, y = DOOR_EW_Y;
  if (d == D_UP) y = inside ? 1 : 0;
  else if (d == D_DOWN) y = inside ? ROOM_H - 2 : ROOM_H - 1;
  else { x = d == D_LEFT ? (inside ? 1 : 0) : (inside ? ROOM_W - 2 : ROOM_W - 1); }
  return y * ROOM_W + x;
}

// Leaves through door d: walk to it, then push outward (which also opens a
// locked gate with a key), or bomb a cracked wall.
static uint8_t takeDoor(uint8_t d) {
  uint8_t t = heroTile();
  bool atDoor = false;
  for (uint8_t k = 0; k < 2; k++)
    for (uint8_t in = 0; in < 2; in++)
      if (t == doorTile(d, in, (d & 1) ? 0 : k)) atDoor = true;
  if (!atDoor) {
    markBlocked(4);
    bool ok;
    uint8_t b = walkTo([&](uint8_t x) {
      return x == doorTile(d, true, 0) || (!(d & 1) && x == doorTile(d, true, 1));
    }, &ok);
    if (!ok) { markBlocked(-100); b = walkTo([&](uint8_t x) { return x == doorTile(d, true, 0); }); }
    bot.doing = "to door";
    return b;
  }
  // At the door: line up with its middle, then push out.
  int16_t ax = (DOOR_NS_X * 8 + 5) * FP, ay = (DOOR_EW_Y * 8 + 1) * FP;
  uint8_t b = (d & 1) ? steerTo(hero.x, ay) : steerTo(ax, hero.y);
  if (edgeGate(game.room, d) == GATE_CRACK && game.bombs && !game.bombFuse) {
    if (b) return b;
    bot.bombPhase = 1;
    bot.doing = "bomb wall";
    return BTN_B;
  }
  bot.doing = "through door";
  return b | DIR_BTN[d];
}

static uint8_t bombStep() {
  if (bot.bombPhase == 1) {   // B was down for a frame: release it to drop
    bot.bombPhase = 2;
    bot.bombTile = heroTile();
    return 0;
  }
  if (!game.bombFuse && !game.blast) { bot.bombPhase = 0; return 0; }
  bot.doing = "wait for blast";
  uint8_t bt = bot.bombTile;
  return fleeFrom((bt % ROOM_W) * 8 + 4, (bt / ROOM_W) * 8 + 4, 22);
}

static bool pickupWanted(const Pickup& p) {
  switch (p.type) {
    case P_HEART: return game.hp < gameFullHp();
    case P_BOMBS: return game.item && game.bombs < MAX_BOMBS;
    case P_NONE: return false;
    default: return true;
  }
}

static uint8_t collect() {
  for (uint8_t i = 0; i < MAX_PICKUPS; i++) {
    const Pickup& p = pickups[i];
    if (!pickupWanted(p)) continue;
    uint8_t goal = tileOf(p.x + 4, p.y + 4);
    markBlocked(4);
    bool ok;
    uint8_t b = walkTo([&](uint8_t t) { return t == goal; }, &ok);
    if (!ok) continue;
    bot.doing = "pickup";
    if (heroTile() == goal) b = steerTo((p.x + 1) * FP, (p.y + 1) * FP);
    if (!b) b = steerTo((p.x + 1) * FP, (p.y + 1) * FP);
    return b ? b : BTN_DOWN;
  }
  return NONE;
}

// ---------------------------------------------------------------- one frame

static uint8_t botFrame() {
  perceive();
  bot.doing = "idle";
  uint8_t b = 0;
  if (++idleFrames > UNSTICK && !bot.fumble) {
    idleFrames = 0;
    unsticks++;
    bot.fumble = 20 + rnd() % 40;
    bot.fumbleBtn = DIR_BTN[rnd() % 4] | (rnd() % 2 ? DIR_BTN[rnd() % 4] : 0);
  }
  if (bot.fumble) { bot.fumble--; bot.doing = "fumble"; b = bot.fumbleBtn; }
  else if (opt.skill->fumblePermille && (int)(rnd() % 1000) < opt.skill->fumblePermille) {
    bot.fumble = 6 + rnd() % 12;
    bot.fumbleBtn = DIR_BTN[rnd() % 4] | (rnd() % 3 ? 0 : BTN_A);
    b = bot.fumbleBtn;
    bot.doing = "fumble";
  } else if (bot.bombPhase) {
    b = bombStep();
  } else if (threats(b)) {
  } else if (bossAlive() || fightWanted()) {
    // Grab a heart first when low.
    uint8_t c = game.hp * 3 <= gameFullHp() ? collect() : NONE;
    b = c != NONE ? c : fight();
  } else {
    uint8_t c = collect();
    if (c != NONE) b = c;
    else {
      uint8_t d = nextDoor(0);
      b = d == NONE ? 0 : takeDoor(d);
      if (d == NONE) bot.doing = "lost";
    }
  }
  bot.prevA = b & BTN_A;
  return b;
}

// ---------------------------------------------------------------- runs

struct DungeonStats {
  uint8_t dungeon, rooms, visited, cleared, full;
  uint32_t frames, bossFrames;
  uint16_t kills, hits, heartsLost, blocks, unsticks;   // heartsLost in quarters
  uint16_t heartsStart; uint8_t maxHearts;            // heartsStart in quarters
  uint8_t stat[S_COUNT];
  const char* end;      // "next", "dead", "stuck", "maxdepth"
  const char* cause;    // what dealt the killing hit
};

static FILE* runsCsv;
static FILE* dungeonsCsv;

static const char* TYPE_NAMES[] = { "none", "cinderling", "flicker", "emberwing", "clinker", "ashmaw" };

// What is likely to hurt the hero this frame (looked at before the update).
static const char* likelyCause() {
  int16_t x = hx(), y = hy();
  if (game.bombFuse == 1) return "own_bomb";
  for (uint8_t s = 0; s < MAX_SHOTS; s++)
    if (shots[s].life && cheb((shots[s].x >> 4) - x, (shots[s].y >> 4) - y) < 10)
      return bossAlive() ? "warden_fan" : "spark";
  if (bossAlive()) {
    if (boss.state == BS_SLAM || (boss.state == BS_TELE && boss.timer <= 1 && boss.attack == BS_SLAM)) return "warden_slam";
    if (boss.state == BS_CHARGE) return "warden_charge";
    if (cheb(bcx() - hcx(), bcy() - hcy()) < 14) return "warden_touch";
  }
  const char* best = "unknown";
  int16_t bd = 32767;
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type) continue;
    int16_t d = cheb(ecx(e) - hcx(), ecy(e) - hcy());
    if (e.type == E_CLINKER && e.state == ES_LUNGE && d < 18) return "clinker";
    if (d < bd) { bd = d; best = TYPE_NAMES[e.type]; }
  }
  return bd < 14 ? best : "unknown";
}

static void spendPoints() {
  while (game.points) {
    uint8_t s = NONE;
    if (!strcmp(opt.build->name, "random")) {
      for (int tries = 0; tries < 20 && s == NONE; tries++) { uint8_t c = rnd() % S_COUNT; if (game.stat[c] < STAT_MAX) s = c; }
    } else {
      // The stat furthest behind its share of the weights.
      uint16_t best = 65535;
      for (uint8_t k = 0; k < S_COUNT; k++) {
        uint8_t w = opt.build->w[k];
        if (!w || game.stat[k] >= STAT_MAX) continue;
        uint16_t r = game.stat[k] / w;
        if (r < best) { best = r; s = k; }
      }
    }
    if (s == NONE) break;   // every chosen stat is maxed: points stay unspent
    gameRaiseStat(s);
  }
}

static void writeDungeon(uint16_t seed, const DungeonStats& d) {
  if (!dungeonsCsv) return;
  fprintf(dungeonsCsv, "%u,%s,%s,%s,%d,%d,%d,%d,%d,%u,%u,%d,%d,%.2f,%d,%d,%.2f,%d,%d,%d,%d,%d,%s,%s\n", seed,
          opt.skill->name, opt.build->name, opt.rush ? "rush" : "clear", d.dungeon, d.rooms, d.visited, d.cleared,
          d.full, d.frames, d.bossFrames, d.kills, d.hits, d.heartsLost / 4.0, d.blocks, d.unsticks, d.heartsStart / 4.0, d.maxHearts,
          d.stat[0], d.stat[1], d.stat[2], d.stat[3], d.end, d.cause);
}

static void tracef(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
static void tracef(const char* fmt, ...) {
  if (!trace) return;
  va_list ap;
  va_start(ap, fmt);
  vprintf(fmt, ap);
  va_end(ap);
}

static void playRun(uint16_t seed) {
  rnd.seed(seed * 2654435761u + 12345);
  gameNewRun(seed);
  game.dungeon = opt.start;
  if (opt.maxed)
    for (uint8_t s = 0; s < S_COUNT; s++)
      while (game.points = 1, gameRaiseStat(s)) {}
  game.points = 0;
  game.hp = gameFullHp();
  memset(&bot, 0, sizeof(bot));
  const char* end = "dead";
  const char* cause = "";
  uint32_t total = 0;
  int kills0 = fbKills;
  for (;;) {
    DungeonInfo info;
    generateDungeon(game.dungeonSeed, game.dungeon, info);   // for the room count only
    gameEnterDungeon();
    botNewRoom();
    memset(gaveUp, 0, sizeof(gaveUp));
    DungeonStats d = {};
    d.dungeon = game.dungeon;
    d.rooms = info.count;
    d.heartsStart = game.hp;
    d.maxHearts = game.maxHearts;
    memcpy(d.stat, game.stat, sizeof(d.stat));
    int k0 = fbKills, h0 = fbHurts, b0 = fbBlocks;
    uint32_t u0 = unsticks;
    idleFrames = 0;
    uint32_t cap = (uint32_t)opt.capMin * 3600;
    uint8_t r = PLAY_NONE, lastRoom = NONE;
    const char* lastCause = "";
    while (r == PLAY_NONE && d.frames < cap) {
      if (game.room != lastRoom) {
        tracef("  [%u] D%d room %d (%s)\n", d.frames, game.dungeon, game.room,
               roomKind(game.room) == K_BOSS ? "boss" : roomKind(game.room) == K_KEY ? "key" :
               roomKind(game.room) == K_ITEM ? "item" : roomKind(game.room) == K_BIGKEY ? "big key" : "room");
        lastRoom = game.room;
      }
      uint8_t buttons = botFrame();
      if (trace && getenv("MC_BOSS") && bossAlive())
        tracef("    f%u boss %d,%d st%d atk%d t%d dir8 %d | hero %d,%d btn %02x %s\n", d.frames, boss.x >> 4, boss.y >> 4,
               boss.state, boss.attack, boss.timer, boss.dir8, hx(), hy(), buttons, bot.doing);
      const char* why = likelyCause();
      uint16_t hearts = game.hp; uint8_t room = game.room;
      int kills = fbKills, hits = fbHits, picks = fbPickups;
      r = gameUpdate(buttons);
      d.frames++;
      if (roomKind(game.room) == K_BOSS) d.bossFrames++;
      if (game.hp < hearts) {
        d.heartsLost += hearts - game.hp;
        lastCause = why;
        tracef("  [%u] hurt by %s: %.2f/%d hearts (doing: %s)\n", d.frames, why, game.hp / 4.0, game.maxHearts, bot.doing);
      }
      if (fbKills > kills) tracef("  [%u] kill\n", d.frames);
      if (fbKills > kills || fbHits > hits || fbPickups > picks || game.room != room) idleFrames = 0;
      if (trace && d.frames % 60 == 0)
        tracef("  [%u] hero %d,%d %c hearts %.2f enemies %d keys %d big %d bombs %d boss %d/%d st%d: %s\n", d.frames,
               hx(), hy(), DIR_NAME[hero.dir], game.hp / 4.0, enemiesAlive(), game.keys, game.bigKey, game.bombs,
               boss.hp, boss.maxHp, boss.state, bot.doing);
      if (trace && d.frames % 60 == 0)
        for (uint8_t i = 0; i < MAX_ENEMIES; i++)
          if (enemies[i].type)
            tracef("      %d %s %d,%d st%d hp%d%s\n", i, TYPE_NAMES[enemies[i].type], enemies[i].x >> 4, enemies[i].y >> 4,
                   enemies[i].state, enemies[i].hp, bot.ignore & (1u << i) ? " ignored" : "");
      if (opt.immortal && r == PLAY_DEAD) { game.hp = gameFullHp(); r = PLAY_NONE; }
    }
    d.kills = fbKills - k0;
    d.hits = fbHurts - h0;
    d.blocks = fbBlocks - b0;
    d.unsticks = unsticks - u0;
    for (uint8_t i = 0; i < GRID_N; i++) {
      if (!rooms[i]) continue;
      if (roomFlags[i] & RF_VISITED) d.visited++;
      if (roomFlags[i] & RF_CLEARED) d.cleared++;
    }
    total += d.frames;
    if (r == PLAY_NEXT) {
      d.full = gamePointsEarned() > POINTS_DUNGEON;
      d.end = "next";
      d.cause = "";
      writeDungeon(seed, d);
      tracef("D%d done in %.1f min, %d kills, %d hits\n", game.dungeon, d.frames / 3600.0, d.kills, d.hits);
      if (game.points < 250) game.points += gamePointsEarned();
      if (game.dungeon < 255) game.dungeon++;
      spendPoints();
      game.hp = gameFullHp();
      if (game.dungeon > opt.maxDepth) { end = "maxdepth"; break; }
      continue;
    }
    d.end = r == PLAY_DEAD ? "dead" : "stuck";
    d.cause = r == PLAY_DEAD ? lastCause : bot.doing;
    end = d.end;
    cause = d.cause;
    writeDungeon(seed, d);
    tracef("D%d: %s (%s)\n", game.dungeon, end, cause);
    break;
  }
  if (runsCsv)
    fprintf(runsCsv, "%u,%s,%s,%s,%d,%s,%s,%u,%d,%d,%d,%d,%d\n", seed, opt.skill->name, opt.build->name,
            opt.rush ? "rush" : "clear", game.dungeon, end, cause, total, fbKills - kills0, game.stat[0],
            game.stat[1], game.stat[2], game.stat[3]);
}

// ---------------------------------------------------------------- main

int main(int argc, char** argv) {
  for (int i = 1; i < argc; i++) {
    std::string a = argv[i];
    auto next = [&]() -> const char* {
      if (i + 1 >= argc) { fprintf(stderr, "missing value for %s\n", a.c_str()); exit(2); }
      return argv[++i];
    };
    if (a == "--runs") opt.runs = atoi(next());
    else if (a == "--seed") opt.seed = strtoul(next(), 0, 0);
    else if (a == "--bot") {
      const char* n = next();
      opt.skill = 0;
      for (const BotSkill& s : SKILLS) if (!strcmp(s.name, n)) opt.skill = &s;
      if (!opt.skill) { fprintf(stderr, "unknown bot %s\n", n); return 2; }
    } else if (a == "--build") {
      const char* n = next();
      opt.build = 0;
      for (const Build& b : BUILDS) if (!strcmp(b.name, n)) opt.build = &b;
      if (!opt.build) { fprintf(stderr, "unknown build %s\n", n); return 2; }
    } else if (a == "--rush") opt.rush = true;
    else if (a == "--immortal") opt.immortal = true;
    else if (a == "--max-depth") opt.maxDepth = atoi(next());
    else if (a == "--start") opt.start = atoi(next());
    else if (a == "--maxed") opt.maxed = true;
    else if (a == "--cap") opt.capMin = atoi(next());
    else if (a == "--replay") opt.replay = strtoul(next(), 0, 0);
    else if (a == "--out") opt.out = next();
    else {
      fprintf(stderr, "usage: mc [--runs N] [--seed S] [--bot novice|average|expert] [--build NAME]\n"
                      "          [--rush] [--immortal] [--start N] [--maxed] [--max-depth N] [--cap MIN] [--out PREFIX] | --replay SEED\n");
      return 2;
    }
  }
  if (opt.replay >= 0) {
    trace = true;
    runsCsv = stdout;
    playRun((uint16_t)opt.replay);
    return 0;
  }
  if (!opt.out.empty()) {
    runsCsv = fopen((opt.out + ".runs.csv").c_str(), "w");
    dungeonsCsv = fopen((opt.out + ".dungeons.csv").c_str(), "w");
    if (!runsCsv || !dungeonsCsv) { perror(opt.out.c_str()); return 1; }
  } else {
    runsCsv = stdout;
  }
  fprintf(runsCsv, "seed,bot,build,policy,depth,end,cause,frames,kills,str,dex,vit,grd\n");
  if (dungeonsCsv)
    fprintf(dungeonsCsv, "seed,bot,build,policy,dungeon,rooms,visited,cleared,full,frames,boss_frames,kills,hits,"
                         "hearts_lost,blocks,unsticks,hearts_start,max_hearts,str,dex,vit,grd,end,cause\n");
  for (int n = 0; n < opt.runs; n++) playRun((uint16_t)(opt.seed + n * 7919u));
  if (runsCsv != stdout) fclose(runsCsv);
  if (dungeonsCsv) fclose(dungeonsCsv);
  return 0;
}
