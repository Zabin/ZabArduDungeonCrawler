#include "game.h"
#include "dungeon.h"
#include "hero.h"
#include "enemies.h"
#include "boss.h"
#include "feedback.h"
#include <string.h>

Game game;

void gameNewRun(uint16_t seed) {
  memset(&game, 0, sizeof(game));
  game.runSeed = seed;
  game.dungeon = 1;
  game.maxHearts = MAX_HEARTS;
  game.hp = MAX_HEARTS * HP_HEART;
}

uint8_t statBonus(uint8_t s, uint8_t full) { return (uint16_t)full * s / (s + 24); }
uint8_t statFast(uint8_t s, uint8_t full) { return (uint16_t)full * s / (s + 8); }

uint16_t heroDamage(uint8_t base) {
  uint16_t d = (uint16_t)base * (8 + game.stat[S_STR]) / 2;
  if (hasSkill(SK_LAST) && game.hp <= HP_HEART) d += d >> 1;   // Last Stand
  return d;
}

// Points per stat a hero who spreads them evenly has by now with full
// clears: 4 a dungeon, so one per stat per dungeon. Not capped at the
// hero's STAT_MAX: past dungeon 100 enemies keep growing and runs end.
uint8_t gameExpected() { return game.dungeon - 1; }

void gameHeal(uint8_t q) {
  game.hp += q;
  if (game.hp > gameFullHp()) game.hp = gameFullHp();
}

uint16_t enemyScale() { return 8 + gameExpected() + game.dungeon / 2; }

uint16_t enemyDamage(uint8_t base) {
  // Quarter hearts: the type's base grows with depth (6 per expected point
  // q, over 32) and each Guard point takes back 3 of that, so a Guard that
  // keeps pace with an even build cancels half the growth and twice that
  // much Guard all of it.
  int16_t n = 32 + 6 * gameExpected() - 3 * game.stat[S_GRD];
  if (n < 32) n = 32;
  uint16_t d = base * (uint16_t)n;
#if TUNE_ENEMY_DMG != 100
  d = (uint32_t)d * TUNE_ENEMY_DMG / 100;   // Monte Carlo knob only
#endif
  d = (d + 16) / 32;
  return d ? d : 1;
}

uint8_t gamePointsEarned() {
  uint8_t p = POINTS_DUNGEON + 1;   // one more for a full clear
  for (uint8_t i = 0; i < GRID_N; i++) {
    uint8_t k = roomKind(i);
    if (k && k != K_START && !(roomFlags[i] & RF_CLEARED)) p = POINTS_DUNGEON;
  }
  return p;
}

bool gameRaiseStat(uint8_t s) {
  if (!game.points || game.stat[s] >= STAT_MAX) return false;
  game.points--;
  game.stat[s]++;
  if (s == S_VIT && !(game.stat[s] & 1) && game.maxHearts < 255) {   // a heart every 2 points
    game.maxHearts++; game.hp += HP_HEART; }
  return true;
}

void gameEnterDungeon() {
  DungeonInfo info;
  game.dungeonSeed = floorSeed(game.runSeed, game.dungeon);
  generateDungeon(game.dungeonSeed, game.dungeon, info);
  game.keys = game.bigKey = game.windUsed = 0;
  hero.dir = D_UP;
  gameEnterRoom(info.start, NONE);
}

// Enemies per room template (hall, pillars, pits, arena).
static const uint8_t TEMPLATE_ENEMIES[T_COUNT] ROM = { 4, 5, 4, 6 };

// Spawns n enemies on floor tiles the hero can walk to, at least 5 tiles
// (Manhattan) from the hero.
static void spawnEnemies(uint8_t n) {
  uint8_t* reached = scratch + 144;   // after roomReach's queue
  uint8_t hx = ((hero.x >> 4) + 3) >> 3, hy = ((hero.y >> 4) + 3) >> 3;
  roomReach(hx, hy, reached);
  for (uint8_t tries = 0; n && tries < 60; tries++) {
    uint8_t x = 1 + rngRange(ROOM_W - 2), y = 1 + rngRange(ROOM_H - 2);
    uint8_t d = (x > hx ? x - hx : hx - x) + (y > hy ? y - hy : hy - y);
    if (d < 5 || !bitsGet(reached, y * ROOM_W + x)) continue;
    // Dungeons 1-3: Cinderlings, Flickers, Emberwings; Clinkers from 4,
    // Ashmaws from 7.
    uint8_t types = game.dungeon < 7 ? (game.dungeon + 8) / 3 : E_MAW;
    if (enemySpawn(1 + rngRange(types), x, y) == NONE) return;
    n--;
  }
}

// Hero positions (hitbox top left, px) just inside each door.
static void doorSpot(uint8_t d, uint8_t& x, uint8_t& y) {
  x = DOOR_NS_X * 8 + 5;   // centred on the two door tiles
  y = DOOR_EW_Y * 8 + 1;
  if (d == D_UP) y = 9;
  else if (d == D_DOWN) y = (ROOM_H - 2) * 8 + 1;
  else if (d == D_LEFT) x = 9;
  else if (d == D_RIGHT) x = (ROOM_W - 2) * 8 + 1;
}

static uint8_t contentPickup(uint8_t kind) {
  if (kind == K_KEY) return P_KEY;
  if (kind == K_ITEM) return P_ITEM;
  if (kind == K_BIGKEY) return P_BIGKEY;
  return P_NONE;
}

// A pickup in the middle of the room (room contents and the boss stairs).
static void dropMid(uint8_t t) { pickupDrop(t, DOOR_NS_X * 8 + 4, DOOR_EW_Y * 8); }

void gameEnterRoom(uint8_t i, uint8_t at) {
  uint8_t tpl = buildRoom(game.dungeonSeed, i);   // seeds the PRNG for the room
  game.room = i;
  game.hitstop = game.push = game.bombFuse = game.blast = 0;
  uint8_t dir = hero.dir;
  uint8_t x = DOOR_NS_X * 8 + 5, y = DOOR_EW_Y * 8 + 1;
  if (at != NONE) doorSpot(at, x, y);
  heroReset(x * FP, y * FP);
  hero.dir = dir;
  enemiesClear();
  bossClear();
  uint8_t kind = roomKind(i), flags = roomFlags[i];
  roomFlags[i] = flags | RF_VISITED;
  uint8_t p = contentPickup(kind);
  if (p && !(flags & RF_TAKEN)) dropMid(p);
  if (flags & RF_CLEARED) {
    if (kind == K_BOSS) dropMid(P_EXIT);
    return;
  }
  if (kind == K_START) return;
  if (kind == K_BOSS) {
    // The door shuts behind the hero until the Warden falls, so a knockback
    // can't throw the hero out (which would reset the fight).
    if (at != NONE) setDoor(at, T_BLOCK);
    bossSpawn(at);
    fbJingle(JG_BOSS);
    return;
  }
  uint8_t n = romU8(TEMPLATE_ENEMIES[tpl]) + game.dungeon / 3 + TUNE_EXTRA_ENEMIES;
  spawnEnemies(n < MAX_ENEMIES ? n : MAX_ENEMIES);
}

static bool overlap(int16_t ax, int16_t ay, uint8_t aw, uint8_t ah,
                    int16_t bx, int16_t by, uint8_t bw, uint8_t bh) {
  return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

// Does the shield cover an attack coming from 8-direction from8? It covers
// the facing and the two diagonals next to it, while the sword is down.
static bool shieldCovers(uint8_t from8) {
  uint8_t w = hasSkill(SK_BASTION);   // Bastion: the sides too (5 of 8 directions)
  return !hero.swing && !hero.spin && (uint8_t)((from8 - hero.dir * 2 + 1 + w) & 7) <= 2 + 2 * w;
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
      uint8_t toHero = dirOf(hx - ex, hy - ey);
      if (enemyArmoured(e, toHero) && !hasSkill(SK_SUNDER)) {
        // Clang: the armour turns the blade; the hero bounces off.
        e.iframes = ENEMY_IFRAMES;
        knockVel(hero.kbx, hero.kby, toHero, KNOCK / 2);
        fbClang();
      } else {
        enemyHit(i, heroDamage(dmg), toHero);
        game.hitstop = HITSTOP;
      }
      continue;
    }
    uint8_t from = dirOf(ex - hx, ey - hy);   // hero -> enemy
    // Dashing: nothing touches the hero; Barge shoves what it meets.
    if (hero.dash) {
      if (hasSkill(SK_BARGE) && overlap(hx, hy, HERO_W, HERO_W, ex, ey, ENEMY_W, ENEMY_W)) enemyShove(e, (from + 2) & 3);
      continue;
    }
    // A Clinker's slam hits everything around it; the shield can't stop it.
    if (e.type == E_CLINKER && e.state == ES_LUNGE &&
        overlap(hx, hy, HERO_W, HERO_W, ex + 3 - SLAM_R, ey + 3 - SLAM_R, 2 * SLAM_R, 2 * SLAM_R)) {
      heroHurt(from, enemyDamage(2));
      continue;
    }
    if (!overlap(hx, hy, HERO_W, HERO_W, ex, ey, ENEMY_W, ENEMY_W)) continue;
    // The shield blocks a lunge or a dive from the front while the sword is down.
    // A dive is judged by where it comes from, so a diagonal one is covered too.
    uint8_t from8 = e.type == E_WING ? (e.dir + 4) & 7 : from * 2;
    if (e.state == ES_LUNGE && e.type != E_CLINKER && shieldCovers(from8)) {
      knockVel(e.kbx, e.kby, from, KNOCK);
      knockVel(hero.kbx, hero.kby, (from + 2) & 3, KNOCK / 2);
      // Guard: a block dazes the attacker longer and strikes back (a
      // riposte: half a sword hit at 8 points, 3/4 at most).
      e.state = ES_REST;
      e.timer = CINDER_REST + statFast(game.stat[S_GRD], 60);
      fbBlock();
      if (uint8_t r = statFast(game.stat[S_GRD], 4)) enemyHit(i, heroDamage(r) / 4, (from + 2) & 3);
      continue;
    }
    if (heroHurt(from, enemyDamage(1 + (e.type == E_CLINKER))) && e.state == ES_LUNGE && e.type != E_CLINKER) { e.state = ES_REST; e.timer = CINDER_REST; }
  }
  // The Warden: the sword only bites while it staggers; touching it hurts
  // (the shield can't stop it), and so does its slam.
  if (bossAlive()) {
    int16_t bx = boss.x >> 4, by = boss.y >> 4;
    uint8_t from = dirOf(bx + 3 - hx, by + 3 - hy);
    bool touch = overlap(hx, hy, HERO_W, HERO_W, bx, by, BOSS_W, BOSS_W);
    if (hero.dash) {
      // Too heavy to barge: the hero bounces off.
      if (touch && hasSkill(SK_BARGE)) { hero.dash = 0; knockVel(hero.kbx, hero.kby, (from + 2) & 3, KNOCK / 2); fbClang(); }
    } else if (attacking && overlap(ax, ay, aw, ah, bx, by, BOSS_W, BOSS_W) && !boss.iframes) {
      if (bossHit(heroDamage(dmg), false)) game.hitstop = HITSTOP;
      else { boss.iframes = ENEMY_IFRAMES; knockVel(hero.kbx, hero.kby, (from + 2) & 3, KNOCK / 2); fbClang(); }
    } else if (boss.state != BS_STAGGER &&
               (touch ||
                (boss.state == BS_SLAM && overlap(hx, hy, HERO_W, HERO_W, bx + 6 - BOSS_SLAM_R, by + 6 - BOSS_SLAM_R,
                                                  2 * BOSS_SLAM_R, 2 * BOSS_SLAM_R)))) {
      heroHurt(from, enemyDamage(2));
    }
  }
  // Sparks: the sword knocks them out; the shield blocks them from the front.
  // Reflect: a blocked spark flies back as the hero's (life above
  // SHOT_OURS) and burns what it meets, a sword hit's worth.
  for (uint8_t i = 0; i < MAX_SHOTS; i++) {
    Shot& s = shots[i];
    if (!s.life) continue;
    int16_t sx = s.x >> 4, sy = s.y >> 4;
    if (s.life > SHOT_OURS) {
      for (uint8_t j = 0; j < MAX_ENEMIES; j++) {
        Enemy& e = enemies[j];
        if (e.type && !e.iframes && overlap(sx, sy, SHOT_W, SHOT_W, e.x >> 4, e.y >> 4, ENEMY_W, ENEMY_W)) {
          enemyHit(j, heroDamage(1), dirOf(-s.vx, -s.vy));
          s.life = 0;
          break;
        }
      }
      if (bossAlive() && overlap(sx, sy, SHOT_W, SHOT_W, boss.x >> 4, boss.y >> 4, BOSS_W, BOSS_W) &&
          bossHit(heroDamage(1), false)) s.life = 0;
      continue;
    }
    if (attacking && overlap(ax, ay, aw, ah, sx, sy, SHOT_W, SHOT_W)) { s.life = 0; fbParry(); continue; }
    if (!overlap(hx, hy, HERO_W, HERO_W, sx, sy, SHOT_W, SHOT_W)) continue;
    s.life = 0;
    // Spark Ward: while charging, sparks are blocked from every side.
    if ((hero.charge && hasSkill(SK_WARD)) || shieldCovers(aim8(-s.vx, -s.vy))) {
      fbBlock();
      if (hasSkill(SK_REFLECT)) { s.vx = -s.vx; s.vy = -s.vy; s.life = 255; }
    } else {
      heroHurt(dirOf(-s.vx, -s.vy), enemyDamage(1));
    }
  }
}

// Returns PLAY_NEXT when the hero takes the exit.
static uint8_t updatePickups() {
  bool age = !(game.tick & 3);
  int16_t hx = hero.x >> 4, hy = hero.y >> 4;
  for (uint8_t i = 0; i < MAX_PICKUPS; i++) {
    Pickup& p = pickups[i];
    if (!p.type) continue;
    if (overlap(hx, hy, HERO_W, HERO_W, p.x + 1, p.y + 1, 6, 6)) {
      uint8_t t = p.type;
      p.type = P_NONE;
      if (t == P_EXIT) return PLAY_NEXT;
      if (t == P_HEART) gameHeal(hasSkill(SK_FEAST) ? 2 * HP_HEART : HP_HEART);
      else if (t == P_BOMBS) game.bombs = game.bombs + 3 < MAX_BOMBS ? game.bombs + 3 : MAX_BOMBS;
      else {
        if (t == P_KEY) game.keys++;
        else if (t == P_ITEM) { game.item = 1; if (game.bombs < 5) game.bombs = 5; }
        else game.bigKey = 1;
        roomFlags[game.room] |= RF_TAKEN;
      }
      fbPickup(t);
      continue;
    }
    if ((p.type == P_HEART || p.type == P_BOMBS) && age && !--p.life) p.type = P_NONE;
  }
  return PLAY_NONE;
}

// Opens a closed gate on side d of the room on screen.
static void openGate(uint8_t d) {
  setEdgeGate(game.room, d, GATE_NONE);
  setDoor(d, T_FLOOR);
}

// Pushing into a closed gate for PUSH_OPEN frames opens it, if the hero
// has what it needs: a small key (used up) or the big key. A cracked wall
// only thuds: it takes a bomb.
static void pushGates(uint8_t buttons) {
  uint8_t d = hero.dir;
  int16_t cx = (hero.x >> 4) + 3 + dirX(d) * 5, cy = (hero.y >> 4) + 3 + dirY(d) * 5;
  if (!(buttons & dirBtn(d)) || cx < 0 || cy < 0 || !inRoom(cx >> 3, cy >> 3) ||
      getTile(cx >> 3, cy >> 3) != T_BLOCK) {
    game.push = 0;
    return;
  }
  if (++game.push != PUSH_OPEN) return;
  uint8_t g = edgeGate(game.room, d);
  bool ok = (g == GATE_LOCK && game.keys) || (g == GATE_BOSS && game.bigKey);
  fbDoor(ok);
  if (!ok) { game.push = 0; return; }   // thud again while pushing
  if (g == GATE_LOCK) game.keys--;
  openGate(d);
}

// Walking out through a door: the next room, entered at the opposite door.
static void checkExit() {
  int16_t px = hero.x >> 4, py = hero.y >> 4;
  uint8_t d;
  if (px <= 0) d = D_LEFT;
  else if (px >= ROOM_PX_W - HERO_W) d = D_RIGHT;
  else if (py <= 0) d = D_UP;
  else if (py >= ROOM_PX_H - HERO_W) d = D_DOWN;
  else return;
  if (!roomDoor(game.room, d)) return;   // can't happen: the room has walls
  gameEnterRoom(roomNext(game.room, d), (d + 2) & 3);
}

// The bomb: a B tap (released before the pause) drops one at the hero's
// feet; it blows up after BOMB_FUSE frames, hurting everything in reach
// (the hero takes 1 heart) and opening a cracked wall it touches.
static void updateBomb(uint8_t buttons) {
  if (buttons & BTN_B) {
    if (game.bHeld < 255) game.bHeld++;
  } else {
    if (game.bHeld && game.bHeld < HOLD_PAUSE && game.bombs && !game.bombFuse) {
      game.bombs--;
      game.bombX = (hero.x >> 4) - 1;
      game.bombY = (hero.y >> 4) - 1;
      game.bombFuse = BOMB_FUSE;
      fbBomb();
      // Out of bombs with a cracked wall still shut: the bag comes back.
      if (!game.bombs)
        for (uint8_t i = 0; i < GRID_N; i++)
          if (roomKind(i) == K_ITEM) roomFlags[i] &= ~RF_TAKEN;
    }
    game.bHeld = 0;
  }
  if (game.blast) game.blast--;
  if (!game.bombFuse || --game.bombFuse) return;
  // Boom.
  game.blast = 10;
  fbBlast();
  int16_t bx = game.bombX + 4 - BOMB_R, by = game.bombY + 4 - BOMB_R;
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    Enemy& e = enemies[i];
    if (e.type && overlap(bx, by, 2 * BOMB_R, 2 * BOMB_R, e.x >> 4, e.y >> 4, ENEMY_W, ENEMY_W))
      enemyHit(i, heroDamage(BOMB_DAMAGE), dirOf(game.bombX - (e.x >> 4), game.bombY - (e.y >> 4)));
  }
  if (bossAlive() && overlap(bx, by, 2 * BOMB_R, 2 * BOMB_R, boss.x >> 4, boss.y >> 4, BOSS_W, BOSS_W))
    bossHit(heroDamage(BOMB_DAMAGE), true);
  int16_t hx = hero.x >> 4, hy = hero.y >> 4;
  if (overlap(bx, by, 2 * BOMB_R, 2 * BOMB_R, hx, hy, HERO_W, HERO_W))
    heroHurt(dirOf(game.bombX - hx, game.bombY - hy), HP_HEART);
  // Cracked walls in reach: the door tiles of each side.
  for (uint8_t d = 0; d < 4; d++) {
    if (!roomDoor(game.room, d) || edgeGate(game.room, d) != GATE_CRACK) continue;
    int16_t tx = d == D_LEFT ? 0 : d == D_RIGHT ? ROOM_PX_W - 8 : DOOR_NS_X * 8;
    int16_t ty = d == D_UP ? 0 : d == D_DOWN ? ROOM_PX_H - 8 : DOOR_EW_Y * 8;
    if (overlap(bx, by, 2 * BOMB_R, 2 * BOMB_R, tx, ty, (d & 1) ? 8 : 16, 8)) { openGate(d); fbDoor(true); }
  }
}

uint8_t gameUpdate(uint8_t buttons) {
  game.tick++;
  if (game.hitstop) { game.hitstop--; return PLAY_NONE; }
  // Vitality: slow regeneration, a quarter heart every 4 s from 8 points.
  if (!game.tick) gameHeal(statFast(game.stat[S_VIT], 2));
  heroUpdate(buttons);
  pushGates(buttons);
  updateBomb(buttons);
  enemiesUpdate();
  bossUpdate();
  combat();
  if (updatePickups() == PLAY_NEXT) return PLAY_NEXT;
  if (!game.hp) return PLAY_DEAD;
  if (!enemiesAlive() && !bossAlive() && !(roomFlags[game.room] & RF_CLEARED)) {
    roomFlags[game.room] |= RF_CLEARED;
    if (roomKind(game.room) == K_BOSS) {
      for (uint8_t d = 0; d < 4; d++)
        if (roomDoor(game.room, d)) setDoor(d, T_FLOOR);
      dropMid(P_EXIT);
      fbDoor(true);
      fbJingle(JG_WIN);
    }
  }
  checkExit();
  return PLAY_NONE;
}
