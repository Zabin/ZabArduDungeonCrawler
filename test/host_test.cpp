// Desktop unit tests for the game logic (no Arduboy headers).
// Build and run with:  make -C test
#include "../Emberdeep/dungeon.h"
#include "../Emberdeep/game.h"
#include "../Emberdeep/hero.h"
#include "../Emberdeep/enemies.h"
#include "../Emberdeep/boss.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int fbBlasts, fbDoors, fbBlocks, fbHurts, fbHits, fbKills, fbChargeds, fbSpins;

static int failures = 0;
#define CHECK(cond, ...) do { if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); \
  printf(__VA_ARGS__); printf("\n"); } } while (0)

// The map PRNG: same seed, same sequence; full period; never stuck at 0.
static void testRng() {
  uint16_t a[64];
  rngSeed(0x1234);
  for (int i = 0; i < 64; i++) a[i] = rngNext();
  rngSeed(0x1234);
  for (int i = 0; i < 64; i++) CHECK(rngNext() == a[i], "rng not deterministic at %d", i);

  rngSeed(1);
  uint16_t first = rngNext();
  long period = 1;
  while (rngNext() != first && period < 70000) period++;
  CHECK(period == 65535, "rng period %ld", period);

  rngSeed(0);
  CHECK(rngNext() != 0, "seed 0 gives a stuck rng");

  // rngRange stays in range and hits every value.
  rngSeed(77);
  int seen[7] = {0};
  for (int i = 0; i < 7000; i++) {
    uint8_t r = rngRange(7);
    CHECK(r < 7, "rngRange out of range: %d", r);
    if (r < 7) seen[r]++;
  }
  for (int i = 0; i < 7; i++) CHECK(seen[i] > 700, "rngRange(7) value %d seen %d times", i, seen[i]);
  CHECK(rngRange(0) == 0, "rngRange(0)");
}

// floorSeed: never 0, and different dungeons of one run get different seeds.
static void testFloorSeed() {
  for (uint32_t s = 1; s < 65536; s += 97) {
    for (uint8_t d = 1; d <= 16; d++) {
      CHECK(floorSeed(s, d) != 0, "floorSeed(%u, %d) is 0", s, d);
      if (d > 1) CHECK(floorSeed(s, d) != floorSeed(s, d - 1), "floorSeed repeats for %u", s);
    }
  }
}

// 2-bit tiles: every tile keeps its own value.
static void testTiles() {
  rngSeed(99);
  uint8_t ref[ROOM_H][ROOM_W];
  for (int y = 0; y < ROOM_H; y++)
    for (int x = 0; x < ROOM_W; x++) { ref[y][x] = rngRange(4); setTile(x, y, ref[y][x]); }
  for (int y = 0; y < ROOM_H; y++)
    for (int x = 0; x < ROOM_W; x++) CHECK(getTile(x, y) == ref[y][x], "tile %d,%d", x, y);
  fillRoom(T_PIT);
  for (int y = 0; y < ROOM_H; y++)
    for (int x = 0; x < ROOM_W; x++) CHECK(getTile(x, y) == T_PIT, "fillRoom %d,%d", x, y);
  CHECK(!inRoom(-1, 0) && !inRoom(0, -1) && !inRoom(ROOM_W, 0) && !inRoom(0, ROOM_H) && inRoom(15, 6), "inRoom");
}

// The phase 2 hand-made room (walls, four pillars, no doors) as room 0 of
// an otherwise empty dungeon, already cleared, with the hero in the middle.
static void handRoom() {
  memset(rooms, 0, sizeof(rooms));
  memset(roomFlags, 0, sizeof(roomFlags));
  rooms[0] = K_NORMAL << 4;
  roomFlags[0] = RF_VISITED | RF_CLEARED;
  game.room = 0;
  game.keys = game.bigKey = game.item = game.hitstop = game.push = 0;
  fillRoom(T_FLOOR);
  for (uint8_t x = 0; x < ROOM_W; x++) { setTile(x, 0, T_WALL); setTile(x, ROOM_H - 1, T_WALL); }
  for (uint8_t y = 0; y < ROOM_H; y++) { setTile(0, y, T_WALL); setTile(ROOM_W - 1, y, T_WALL); }
  setTile(4, 2, T_WALL); setTile(11, 2, T_WALL); setTile(4, 4, T_WALL); setTile(11, 4, T_WALL);
  rngSeed(0xBEEF);
  heroReset((ROOM_W / 2 * 8 + 1) * FP, (ROOM_H / 2 * 8 + 1) * FP);
  enemiesClear();
}

// BFS: the hand-made room is all reachable from the middle; a wall line cuts it.
static void testReach() {
  uint8_t reached[(ROOM_TILES + 7) / 8];
  gameNewRun(0xBEEF);
  handRoom();
  setTile(ROOM_W / 2, 0, T_FLOOR);   // a door gap
  int floors = 0;
  for (int y = 0; y < ROOM_H; y++)
    for (int x = 0; x < ROOM_W; x++) floors += getTile(x, y) == T_FLOOR;
  CHECK(roomReach(ROOM_W / 2, ROOM_H / 2, reached) == floors, "room not fully reachable");
  CHECK(bitsGet(reached, ROOM_W / 2), "door not reached");
  CHECK(roomReach(0, 0, reached) == 0, "BFS from a wall");

  for (int y = 0; y < ROOM_H; y++) setTile(7, y, T_WALL);
  int n = roomReach(3, 3, reached);
  CHECK(n > 0 && n < floors, "wall line did not cut the room (%d)", n);
  CHECK(!bitsGet(reached, 3 * ROOM_W + 12), "reached past the wall");
}

static void testRun() {
  gameNewRun(0x1234);
  CHECK(game.runSeed == 0x1234 && game.dungeon == 1, "new run");
  CHECK(game.hp == gameFullHp() && game.maxHearts == MAX_HEARTS, "new run hearts");
  CHECK(sizeof(roomData) == 28, "room is %d bytes", (int)sizeof(roomData));
}

// ---------------------------------------------------------------- phase 2

static uint8_t frames(int n, uint8_t buttons) {
  uint8_t r = PLAY_NONE;
  for (int i = 0; i < n && r == PLAY_NONE; i++) r = gameUpdate(buttons);
  return r;
}

// A room with only the hero in it (no enemies), facing `dir`, at tile (tx, ty).
static void emptyRoom(uint8_t tx, uint8_t ty, uint8_t dir) {
  gameNewRun(0x5EED);
  handRoom();
  heroReset((tx * 8 + 1) * FP, (ty * 8 + 1) * FP);
  hero.dir = dir;
}

// A Cinderling at a pixel offset from the hero, resting (still) for a long time.
static uint8_t restingEnemy(int dx, int dy) {
  uint8_t i = enemySpawn(E_CINDER, 1, 1);
  enemies[i].x = hero.x + dx * FP;
  enemies[i].y = hero.y + dy * FP;
  enemies[i].state = ES_REST;
  enemies[i].timer = 255;
  return i;
}

static bool heroInWall() { return boxBlocked(hero.x >> 4, hero.y >> 4, HERO_W, HERO_W); }

static void testMovement() {
  // Walking left into the wall stops flush against it (wall tile 0 ends at x 8).
  emptyRoom(3, 3, D_LEFT);
  frames(60, BTN_LEFT);
  CHECK((hero.x >> 4) == 8 && !heroInWall(), "left wall: hero x %d", hero.x >> 4);
  // 1 px a frame: 20 frames right moves 20 px.
  int16_t x0 = hero.x;
  frames(20, BTN_RIGHT);
  CHECK(hero.x - x0 == 20 * FP, "speed: moved %d", (hero.x - x0) / FP);
  CHECK(hero.dir == D_RIGHT, "facing follows the d-pad");
  // Diagonals are not faster (open floor, away from the pillars).
  emptyRoom(6, 3, D_RIGHT);
  x0 = hero.x;
  int16_t y0 = hero.y;
  frames(10, BTN_RIGHT | BTN_DOWN);
  CHECK(hero.x - x0 == 10 * HERO_DIAG && hero.y - y0 == 10 * HERO_DIAG, "diagonal speed");

  // Corner nudge: a one-tile gap in a wall line, approached 2 px off line.
  emptyRoom(3, 4, D_UP);
  for (uint8_t x = 1; x < ROOM_W - 1; x++) setTile(x, 2, x == 3 ? T_FLOOR : T_WALL);
  hero.x = (3 * 8 + 1 + 2) * FP;   // 2 px right of the gap's line (gap x 24..31, hero 27..32)
  frames(40, BTN_UP);
  CHECK((hero.y >> 4) < 16 && !heroInWall(), "nudge did not get through the gap (y %d x %d)", hero.y >> 4, hero.x >> 4);
}

static void testSword() {
  // In front: hit. Behind: not hit.
  emptyRoom(7, 3, D_RIGHT);
  uint8_t front = restingEnemy(9, 0);
  uint8_t back = restingEnemy(-12, 0);
  enemies[front].hp = enemies[back].hp = 2 * CINDER_HP;   // survives one swing
  frames(1, BTN_A);
  frames(SWING_FRAMES + 2, 0);
  CHECK(enemies[front].hp == 2 * CINDER_HP - 4, "front enemy not hit (hp %d)", enemies[front].hp);
  CHECK(enemies[back].hp == 2 * CINDER_HP, "enemy behind was hit");
  CHECK(enemies[front].kbx > 0 || enemies[front].x > hero.x + 9 * FP, "no knockback on the enemy");
  // A second swing kills it (after its i-frames).
  emptyRoom(7, 3, D_UP);
  uint8_t up = restingEnemy(0, -9);
  enemies[up].hp = 2 * CINDER_HP;
  int kills = fbKills;
  frames(1, BTN_A); frames(30, 0);
  enemies[up].x = hero.x; enemies[up].y = hero.y - 9 * FP;   // back in reach
  frames(1, BTN_A); frames(30, 0);
  CHECK(!enemies[up].type && fbKills == kills + 1, "two swings did not kill");

  // Charge and spin: hits all 8 directions.
  emptyRoom(7, 3, D_DOWN);
  static const int OX[8] = { 0, 9, 9, 9, 0, -9, -9, -9 }, OY[8] = { -9, -9, 0, 9, 9, 9, 0, -9 };
  uint8_t idx[8];
  for (int k = 0; k < 8; k++) idx[k] = restingEnemy(OX[k], OY[k]);
  for (int k = 0; k < 8; k++) enemies[idx[k]].hp = 20;   // survive the swing
  int charged = fbChargeds, spins = fbSpins;
  frames(SWING_FRAMES + CHARGE_FULL + 5, BTN_A);
  CHECK(heroCharged() && fbChargeds == charged + 1, "not charged");
  for (int k = 0; k < 8; k++) {   // the first swing knocked some away: put them back
    Enemy& e = enemies[idx[k]];
    e.x = hero.x + OX[k] * FP; e.y = hero.y + OY[k] * FP; e.kbx = e.kby = 0; e.hp = 12;
  }
  frames(SPIN_FRAMES + 1, 0);
  CHECK(fbSpins == spins + 1, "no spin");
  for (int k = 0; k < 8; k++) CHECK(enemies[idx[k]].hp == 4, "spin missed direction %d (hp %d)", k, enemies[idx[k]].hp);
}

static void testShieldAndHurt() {
  // A lunge from the front is blocked; from behind it hurts.
  for (int behind = 0; behind < 2; behind++) {
    emptyRoom(7, 3, behind ? D_LEFT : D_RIGHT);
    uint8_t i = restingEnemy(20, 0);
    enemies[i].state = ES_LUNGE;
    enemies[i].dir = D_LEFT;
    enemies[i].timer = CINDER_LUNGE_T;
    int blocks = fbBlocks;
    frames(20, 0);
    if (behind) CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(1) && hero.iframes, "lunge from behind did not hurt");
    else CHECK(game.hp == MAX_HEARTS * HP_HEART && fbBlocks == blocks + 1, "front lunge not blocked");
  }
  // I-frames: touching an enemy hurts once, not again within HERO_IFRAMES.
  emptyRoom(7, 3, D_UP);
  uint8_t i = restingEnemy(4, 0);
  frames(1, 0);
  CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(1), "contact did not hurt");
  enemies[i].x = hero.x; enemies[i].y = hero.y; enemies[i].kbx = enemies[i].kby = 0;
  frames(HERO_IFRAMES - 10, 0);
  CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(1), "hurt again during i-frames");
  // Death: three hearts and it's over.
  emptyRoom(7, 3, D_UP);
  game.hp = 1;
  restingEnemy(3, 0);
  CHECK(frames(2, 0) == PLAY_DEAD, "no death at 0 hearts");
}

static int fuzzRooms, fuzzStairs;
static uint8_t fuzzRoom;

// Random play: the hero and enemies never end up inside a wall, a lunge
// always follows a full telegraph, and the same inputs replay exactly.
static uint32_t fuzz(uint16_t seed, int nframes, bool check) {
  srand(seed);
  gameNewRun(seed);
  gameEnterDungeon();
  // Plenty of keys and everything, so random play wanders far; random stats.
  game.keys = 9; game.item = game.bigKey = 1; game.bombs = 9;
  for (int k = 0; k < S_COUNT; k++) game.stat[k] = rand() % 3 ? rand() % 40 : rand() % 256;
  game.maxHearts = MAX_HEARTS + game.stat[S_VIT] / 2; game.hp = gameFullHp();
  uint8_t buttons = 0;
  int teleFrames[MAX_ENEMIES] = {0};
  uint8_t prevState[MAX_ENEMIES] = {0};
  uint32_t hash = 2166136261u;
  for (int f = 0; f < nframes; f++) {
    if (rand() % 12 == 0) {
      static const uint8_t DIRS[] = { 0, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
      buttons = DIRS[rand() % 7] | (rand() % 3 == 0 ? BTN_A : 0) | (rand() % 10 == 0 ? BTN_B : 0);
    }
    uint8_t r = gameUpdate(buttons);
    if (r == PLAY_DEAD) game.hp = gameFullHp();
    if (!game.bombs) game.bombs = 9;
    if (r == PLAY_NEXT) { game.dungeon++; gameEnterDungeon(); game.keys = 9; game.item = game.bigKey = 1; fuzzStairs++; }
    if (game.room != fuzzRoom || r == PLAY_NEXT) {
      // New room: new enemies in the slots.
      fuzzRoom = game.room; fuzzRooms++;
      memset(prevState, 0, sizeof(prevState)); memset(teleFrames, 0, sizeof(teleFrames));
    }
    if (!check) continue;
    if (heroInWall()) { CHECK(0, "seed %u frame %d: hero in a wall", seed, f); return 0; }
    for (int i = 0; i < MAX_ENEMIES; i++) {
      Enemy& e = enemies[i];
      if (!e.type) { prevState[i] = 0; teleFrames[i] = 0; continue; }
      moveFly = enemyFlies(e.type);   // flyers may hover over pits
      bool inWall = boxBlocked(e.x >> 4, e.y >> 4, ENEMY_W, ENEMY_W);
      moveFly = 0;
      if (inWall) { CHECK(0, "seed %u frame %d: enemy type %d in a wall", seed, f, e.type); return 0; }
      if (e.state == ES_TELEGRAPH) teleFrames[i]++;
      if (e.state == ES_LUNGE && prevState[i] != ES_LUNGE)
        CHECK(prevState[i] == ES_TELEGRAPH, "seed %u: type %d attacked without a telegraph", seed, e.type);
      // Every attack (a lunge, a dive, a slam, a shot) ends a full telegraph;
      // only a hit (i-frames) may cut it short.
      if (prevState[i] == ES_TELEGRAPH && e.state != ES_TELEGRAPH && !e.iframes) {
        static const int MIN_TELE[E_TYPES] = { 0, CINDER_TELEGRAPH, FLICKER_TELEGRAPH, WING_TELEGRAPH,
                                               CLINKER_TELEGRAPH, MAW_TELEGRAPH };
        CHECK(teleFrames[i] >= MIN_TELE[e.type], "seed %u: type %d attacked after %d telegraph frames",
              seed, e.type, teleFrames[i]);
      }
      if (e.state != ES_TELEGRAPH) teleFrames[i] = 0;
      prevState[i] = e.state;
    }
    const uint8_t* p = (const uint8_t*)&hero;
    for (size_t k = 0; k < sizeof(hero); k++) hash = (hash ^ p[k]) * 16777619u;
    p = (const uint8_t*)enemies;
    for (size_t k = 0; k < sizeof(enemies); k++) hash = (hash ^ p[k]) * 16777619u;
  }
  return hash;
}

static void testFuzz() {
  int kills0 = fbKills, hurts0 = fbHurts;
  for (uint16_t s = 1; s <= 40; s++) fuzz(s, 5000, true);
  CHECK(fbKills > kills0 && fbHurts > hurts0, "random play never killed or got hurt");
  CHECK(fuzz(77, 5000, true) == fuzz(77, 5000, true), "same inputs did not replay the same");
  CHECK(fuzzRooms > 100, "random play rarely changed rooms (%d)", fuzzRooms);
  printf("  fuzz: 200 000 frames, %d kills, %d hurts, %d room changes, %d stairs\n",
         fbKills - kills0, fbHurts - hurts0, fuzzRooms, fuzzStairs);
}

// ---------------------------------------------------------------- phase 4

// An enemy of `type` at a pixel offset from the hero, in `state` for a long time.
static uint8_t placeEnemy(uint8_t type, int dx, int dy, uint8_t state, uint8_t dir) {
  uint8_t i = enemySpawn(type, 1, 1);
  Enemy& e = enemies[i];
  e.x = hero.x + dx * FP; e.y = hero.y + dy * FP;
  e.state = state; e.timer = 255; e.dir = dir;
  return i;
}

static int shotsLive() { int n = 0; for (int i = 0; i < MAX_SHOTS; i++) n += shots[i].life != 0; return n; }

static void testEnemies() {
  // Clinker armour: a swing at its front clangs; at its back it hurts.
  emptyRoom(7, 3, D_RIGHT);
  uint8_t i = placeEnemy(E_CLINKER, 9, 0, ES_WANDER, D_LEFT);   // faces the hero
  enemies[i].timer = 255;
  int blocks0 = fbBlocks;
  uint16_t hp0 = enemies[i].hp;
  frames(1, BTN_A); frames(SWING_FRAMES, 0);
  CHECK(enemies[i].hp == hp0 && fbBlocks > blocks0, "Clinker armour: hp %d -> %d", hp0, enemies[i].hp);
  emptyRoom(7, 3, D_RIGHT);
  i = placeEnemy(E_CLINKER, 9, 0, ES_WANDER, D_RIGHT);          // back to the hero
  hp0 = enemies[i].hp;
  frames(1, BTN_A); frames(SWING_FRAMES, 0);
  CHECK(enemies[i].hp < hp0, "Clinker back not hurt");
  // Stunned: the armour is down, the front can be hit.
  emptyRoom(7, 3, D_RIGHT);
  i = placeEnemy(E_CLINKER, 9, 0, ES_REST, D_LEFT);
  hp0 = enemies[i].hp;
  frames(1, BTN_A); frames(SWING_FRAMES, 0);
  CHECK(enemies[i].hp < hp0, "stunned Clinker not hurt");

  // The slam hurts within reach even with the shield up, then it is stunned.
  emptyRoom(7, 3, D_RIGHT);
  i = placeEnemy(E_CLINKER, 11, 0, ES_TELEGRAPH, D_LEFT);
  enemies[i].timer = 2;
  frames(4, 0);
  CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(2), "slam did not hurt");
  frames(CLINKER_SLAM_T, 0);
  CHECK(enemies[i].state == ES_REST, "Clinker not stunned after the slam");

  // A Flicker's spark: blocked by the shield from the front, hurts from behind.
  for (int facing = 0; facing < 2; facing++) {
    emptyRoom(3, 3, facing ? D_LEFT : D_RIGHT);
    i = placeEnemy(E_FLICKER, 40, 0, ES_TELEGRAPH, D_LEFT);
    enemies[i].timer = 1;
    blocks0 = fbBlocks;
    frames(2, 0);
    CHECK(shotsLive() == 1, "Flicker did not fire");
    frames(60, 0);
    CHECK(shotsLive() == 0, "spark still flying");
    if (facing) CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(1), "spark from behind did not hurt");
    else CHECK(game.hp == MAX_HEARTS * HP_HEART && fbBlocks > blocks0, "shield did not block the spark");
  }
  // The sword knocks a spark out.
  emptyRoom(3, 3, D_RIGHT);
  i = placeEnemy(E_FLICKER, 40, 0, ES_TELEGRAPH, D_LEFT);
  enemies[i].timer = 1;
  frames(18, 0);
  frames(1, BTN_A); frames(SWING_FRAMES, 0); frames(30, 0);
  CHECK(shotsLive() == 0 && game.hp == MAX_HEARTS * HP_HEART, "sword did not stop the spark");

  // An Ashmaw spits four sparks.
  emptyRoom(3, 3, D_UP);
  i = placeEnemy(E_MAW, 40, 0, ES_TELEGRAPH, D_LEFT);
  enemies[i].timer = 1;
  frames(2, 0);
  CHECK(shotsLive() == 4, "Ashmaw fired %d sparks", shotsLive());

  // An Emberwing dives at the hero (diagonal too) and the shield stops it.
  for (int facing = 0; facing < 2; facing++) {
    emptyRoom(7, 3, facing ? D_RIGHT : D_LEFT);   // the bat comes from the right
    i = placeEnemy(E_WING, 20, 12, ES_TELEGRAPH, D_LEFT);
    enemies[i].timer = 1;
    frames(30, 0);
    if (facing) CHECK(game.hp == MAX_HEARTS * HP_HEART, "shield did not stop the dive");
    else CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(1), "dive did not hurt");
  }

  // Flyers cross pits; walkers don't.
  emptyRoom(7, 3, D_UP);
  for (uint8_t y = 1; y < ROOM_H - 1; y++) setTile(10, y, T_PIT);
  uint8_t w = placeEnemy(E_FLICKER, 32, 0, ES_REST, D_LEFT);   // right of the pit
  uint8_t c = placeEnemy(E_CINDER, 32, 0, ES_REST, D_LEFT);
  hero.y -= 8 * FP;   // out of their way
  moveFly = 1;
  CHECK(!boxBlocked(10 * 8, 25, ENEMY_W, ENEMY_W), "pit blocks a flyer");
  moveFly = 0;
  CHECK(boxBlocked(10 * 8, 25, ENEMY_W, ENEMY_W), "pit lets a walker through");
  for (int k = 0; k < 40; k++) {   // push both left over the pit
    enemies[w].kbx = enemies[c].kbx = -16; enemies[w].kby = enemies[c].kby = 0;
    enemiesUpdate();
  }
  CHECK((enemies[w].x >> 4) < 10 * 8 && (enemies[c].x >> 4) >= 11 * 8, "flyer %d / walker %d over the pit",
        enemies[w].x >> 4, enemies[c].x >> 4);

  // Spawning mixes types by dungeon: the first three up to dungeon 3,
  // Clinkers from 4, Ashmaws from 7.
  int seen[E_TYPES] = {0};
  for (uint16_t sd = 1; sd <= 40; sd++) {
    for (uint8_t d = 1; d <= 7; d += 3) {
      gameNewRun(sd); game.dungeon = d; gameEnterDungeon();
      for (int r = 0; r < GRID_N; r++) {
        if (!roomKind(r) || roomKind(r) == K_START) continue;
        uint8_t at = 0; while (!roomDoor(r, at)) at++;
        gameEnterRoom(r, at);
        for (int e = 0; e < MAX_ENEMIES; e++) {
          if (!enemies[e].type) continue;
          CHECK(d > 1 || enemies[e].type <= E_WING, "dungeon 1 has type %d", enemies[e].type);
          CHECK(d > 4 || enemies[e].type <= E_CLINKER, "dungeon 4 has type %d", enemies[e].type);
          seen[enemies[e].type]++;
        }
      }
    }
  }
  for (int t = 1; t < E_TYPES; t++) CHECK(seen[t] > 0, "type %d never spawned", t);
  printf("  spawns: cinder %d, flicker %d, wing %d, clinker %d, maw %d\n", seen[1], seen[2], seen[3], seen[4], seen[5]);
}

// ---------------------------------------------------------------- phase 5

static void testStats() {
  gameNewRun(1);
  CHECK(statBonus(0, 16) == 0 && statBonus(24, 16) == 8 && statBonus(255, 16) == 14, "statBonus curve");
  CHECK(heroDamage(1) == 4 && heroDamage(2) == 8, "base damage");
  game.stat[S_STR] = 1; CHECK(heroDamage(1) == 4 && heroDamage(2) == 9, "every point of Strength counts");
  game.stat[S_STR] = 8; CHECK(heroDamage(1) == 8, "Strength 8 doubles damage");
  game.stat[S_STR] = 255; CHECK(heroDamage(3) == 394, "Strength 255: %d", heroDamage(3));
  game.stat[S_STR] = 0;
  CHECK(enemyDamage(1) == 1 && enemyDamage(2) == 2, "dungeon 1 damage %d %d", enemyDamage(1), enemyDamage(2));
  game.dungeon = 10; CHECK(enemyDamage(1) == 3, "dungeon 10, no Guard: %d", enemyDamage(1));
  game.stat[S_GRD] = gameExpected(); CHECK(enemyDamage(1) == 2, "dungeon 10, even Guard: %d", enemyDamage(1));
  game.dungeon = 30; game.stat[S_GRD] = 0; CHECK(enemyDamage(1) == 6, "dungeon 30, no Guard: %d", enemyDamage(1));
  game.stat[S_GRD] = gameExpected(); CHECK(enemyDamage(1) == 4, "dungeon 30, even Guard: %d", enemyDamage(1));
  game.stat[S_GRD] = 2 * gameExpected(); CHECK(enemyDamage(1) == 1, "dungeon 30, double Guard: %d", enemyDamage(1));
  game.stat[S_GRD] = 255; game.dungeon = 255; CHECK(enemyDamage(1) >= 1, "damage at least 1");
  // Enemy HP grows with depth.
  gameNewRun(1); game.dungeon = 9;
  enemiesClear();
  uint8_t e = enemySpawn(E_CINDER, 1, 1);
  CHECK(enemyScale() == 20 && enemies[e].hp == 10, "dungeon 9 Cinderling hp %d", enemies[e].hp);
  game.dungeon = 255; e = enemySpawn(E_CLINKER, 1, 1);
  CHECK(enemyScale() == 389 && enemies[e].hp == 389, "dungeon 255 Clinker hp %d", enemies[e].hp);
  // Balance band: a hero who spread the expected points evenly kills a
  // Cinderling in 1-2 swings and survives 5+ hits at every depth until
  // its stats are all at STAT_MAX (dungeon 100); after that it falls behind.
  for (int n = 1; n <= 100; n++) {
    gameNewRun(1); game.dungeon = n;
    uint8_t q = gameExpected();
    for (int k = 0; k < S_COUNT; k++) game.stat[k] = q;
    uint16_t hp = CINDER_HP * enemyScale() / 8, hit = heroDamage(1);
    uint16_t full = (3 + q / 2) * HP_HEART;
    uint16_t swings = (hp + hit - 1) / hit, toDie = (full + enemyDamage(2) - 1) / enemyDamage(2);
    CHECK(swings >= 1 && swings <= 2, "dungeon %d: %d swings for a Cinderling", n, swings);
    CHECK(toDie >= (n < 5 ? 3 : 5), "dungeon %d: dies in %d hits", n, toDie);
  }
  // Spending points.
  gameNewRun(1);
  CHECK(!gameRaiseStat(S_STR), "raised with no points");
  game.points = 2;
  CHECK(gameRaiseStat(S_VIT) && game.maxHearts == MAX_HEARTS, "the first Vitality point adds no heart");
  CHECK(gameRaiseStat(S_VIT) && game.maxHearts == MAX_HEARTS + 1 && game.hp == (MAX_HEARTS + 1) * HP_HEART, "the second adds a heart");
  game.points = 1;
  game.stat[S_GRD] = STAT_MAX - 1;
  CHECK(gameRaiseStat(S_GRD) && game.stat[S_GRD] == STAT_MAX, "raised to the cap");
  game.points = 1;
  CHECK(!gameRaiseStat(S_GRD) && game.points == 1, "raised past %d", STAT_MAX);
  // Past the cap the hero falls behind: dungeon 200 needs 3+ swings.
  gameNewRun(1); game.dungeon = 200;
  for (int k = 0; k < S_COUNT; k++) game.stat[k] = STAT_MAX;
  CHECK(CINDER_HP * enemyScale() / 8 > 2 * heroDamage(1), "dungeon 200 still 2 swings");
  // Points per dungeon: 3, +1 for a full clear, at any depth.
  gameNewRun(7); gameEnterDungeon();
  CHECK(gamePointsEarned() == 3, "dungeon 1 points %d", gamePointsEarned());
  for (int i = 0; i < GRID_N; i++) if (roomKind(i)) roomFlags[i] |= RF_CLEARED;
  CHECK(gamePointsEarned() == 4, "full clear points %d", gamePointsEarned());
  game.dungeon = 40; CHECK(gamePointsEarned() == 4, "dungeon 40 full clear points %d", gamePointsEarned());
  // Dexterity: faster walking and a quicker charge.
  emptyRoom(3, 3, D_RIGHT);
  int16_t x0 = hero.x;
  frames(20, BTN_RIGHT);
  int slow = hero.x - x0;
  emptyRoom(3, 3, D_RIGHT);
  game.stat[S_DEX] = 255;
  x0 = hero.x;
  frames(20, BTN_RIGHT);
  CHECK(hero.x - x0 > slow * 3 / 2 && !heroInWall(), "Dexterity speed %d vs %d", hero.x - x0, slow);
  CHECK(heroChargeFull() < CHARGE_FULL, "Dexterity charge");
  // Guard: longer i-frames.
  emptyRoom(7, 3, D_UP);
  game.stat[S_GRD] = 24;
  heroHurt(D_LEFT, 1);
  CHECK(hero.iframes == HERO_IFRAMES + 30, "Guard i-frames %d", hero.iframes);
}

// Tap B: a bomb at the hero's feet.
static void tapB() { frames(3, BTN_B); frames(1, 0); }

static void testBombs() {
  emptyRoom(7, 3, D_UP);
  tapB();
  CHECK(!game.bombFuse, "a bomb without the bag");
  game.item = 1; game.bombs = 2;
  tapB();
  CHECK(game.bombFuse && game.bombs == 1, "no bomb dropped");
  tapB();
  CHECK(game.bombs == 1, "a second bomb while one is ticking");
  // Holding B (pausing) drops nothing.
  frames(BOMB_FUSE, 0);
  frames(HOLD_PAUSE + 5, BTN_B); frames(1, 0);
  CHECK(game.bombs == 1 && !game.bombFuse, "holding B dropped a bomb");
  // The blast: hurts an enemy in reach (Strength scales it), the hero 1 heart.
  emptyRoom(7, 3, D_UP);
  game.item = 1; game.bombs = 3; game.stat[S_STR] = 8;
  uint8_t near = placeEnemy(E_CLINKER, 10, 0, ES_REST, D_LEFT);
  uint8_t far = placeEnemy(E_CLINKER, 40, 0, ES_REST, D_LEFT);
  uint16_t hpNear = enemies[near].hp, hpFar = enemies[far].hp;
  int blasts0 = fbBlasts;
  tapB();
  frames(BOMB_FUSE + 2, 0);
  CHECK(fbBlasts == blasts0 + 1, "no blast");
  CHECK(!enemies[near].type || enemies[near].hp <= hpNear - 24, "bomb hit %d -> %d", hpNear, enemies[near].hp);
  CHECK(enemies[far].hp == hpFar, "bomb hit a far enemy");
  CHECK(game.hp == (MAX_HEARTS - 1) * HP_HEART, "bomb did not hurt the hero (hearts %d)", game.hp);

  // Cracked walls: pushing doesn't open them; a bomb does. Out of bombs,
  // the bag comes back to the item room.
  int tested = 0;
  for (uint16_t sd = 1; sd <= 100 && tested < 30; sd++) {
    gameNewRun(sd); gameEnterDungeon();
    for (int i = 0; i < GRID_N && tested < 30; i++) {
      uint8_t d = 0;
      while (d < 4 && !(roomKind(i) && roomDoor(i, d) && edgeGate(i, d) == GATE_CRACK)) d++;
      if (d == 4) continue;
      roomFlags[i] |= RF_CLEARED;
      gameEnterRoom(i, d);
      enemiesClear();
      hero.dir = d;
      static const uint8_t BTN[4] = { BTN_UP, BTN_RIGHT, BTN_DOWN, BTN_LEFT };
      frames(PUSH_OPEN * 2, BTN[d]);
      CHECK(edgeGate(i, d) == GATE_CRACK, "seed %u: pushed a cracked wall open", sd);
      game.item = 1; game.bombs = 1;
      for (int k = 0; k < GRID_N; k++) if (roomKind(k) == K_ITEM) roomFlags[k] |= RF_TAKEN;
      tapB();
      bool bagBack = false;
      for (int k = 0; k < GRID_N; k++) if (roomKind(k) == K_ITEM) bagBack = !(roomFlags[k] & RF_TAKEN);
      CHECK(bagBack, "seed %u: the bag did not come back", sd);
      frames(BOMB_FUSE + 2, 0);
      CHECK(edgeGate(i, d) == GATE_NONE && getTile(d == D_LEFT ? 0 : d == D_RIGHT ? ROOM_W - 1 : DOOR_NS_X,
                                                    d == D_UP ? 0 : d == D_DOWN ? ROOM_H - 1 : DOOR_EW_Y) == T_FLOOR,
            "seed %u: the bomb did not open the cracked wall", sd);
      tested++;
      break;
    }
  }
  CHECK(tested == 30, "only %d cracked walls tested", tested);
}

// ---------------------------------------------------------------- phase 3

// Plays a dungeon's graph: explore through open doors, pick up what lies
// in reach, then open one reachable gate the player can open (chosen at
// random, so any order is tried). Returns false on a softlock. Gates are
// restored afterwards.
static bool solveGraph(const DungeonInfo& info, unsigned order, int* opened) {
  uint8_t savedFlags[GRID_N];
  memcpy(savedFlags, roomFlags, sizeof(savedFlags));
  srand(order);
  bool seen[GRID_N] = {false}, taken[GRID_N] = {false};
  int keys = 0, gatesOpened = 0;
  bool item = false, bigKey = false, ok = false;
  for (int step = 0; step < 64; step++) {
    // Explore.
    int q[GRID_N], h = 0, t = 0;
    memset(seen, 0, sizeof(seen));
    q[t++] = info.start; seen[info.start] = true;
    while (h < t) {
      int i = q[h++];
      for (int d = 0; d < 4; d++) {
        if (!roomDoor(i, d) || edgeGate(i, d)) continue;
        int n = roomNext(i, d);
        if (!seen[n]) { seen[n] = true; q[t++] = n; }
      }
    }
    if (seen[info.boss]) { ok = true; break; }
    for (int k = 0; k < t; k++) {
      int i = q[k];
      if (taken[i]) continue;
      uint8_t kind = roomKind(i);
      if (kind == K_KEY) keys++;
      if (kind == K_ITEM) item = true;
      if (kind == K_BIGKEY) bigKey = true;
      taken[i] = true;
    }
    // Gates in reach that can be opened.
    int cand[32][2], nc = 0;
    for (int k = 0; k < t; k++) {
      int i = q[k];
      for (int d = 0; d < 4; d++) {
        if (!roomDoor(i, d)) continue;
        uint8_t g = edgeGate(i, d);
        if ((g == GATE_LOCK && keys) || (g == GATE_CRACK && item) || (g == GATE_BOSS && bigKey)) {
          cand[nc][0] = i; cand[nc][1] = d; nc++;
        }
      }
    }
    if (!nc) break;
    int c = rand() % nc;
    if (edgeGate(cand[c][0], cand[c][1]) == GATE_LOCK) keys--;
    setEdgeGate(cand[c][0], cand[c][1], GATE_NONE);
    gatesOpened++;
  }
  memcpy(roomFlags, savedFlags, sizeof(savedFlags));
  if (opened) *opened = gatesOpened;
  return ok;
}

static void testGenerator() {
  const int SEEDS = 3000;
  int fails = 0, minRooms = 99, maxRooms = 0, totalPath = 0, totalLoops = 0;
  uint8_t snap[GRID_N * 2];
  for (int s = 1; s <= SEEDS; s++) {
    static const uint8_t DEEP[4] = { 20, 85, 170, 255 };   // a byte overflowed here once
    uint8_t dungeon = s % 10 < 6 ? 1 + s % 6 : DEEP[s % 10 - 6];
    uint16_t seed = floorSeed(s * 7919u, dungeon);
    DungeonInfo info;
    generateDungeon(seed, dungeon, info);
    memcpy(snap, rooms, GRID_N);
    memcpy(snap + GRID_N, roomFlags, GRID_N);

    // Determinism.
    DungeonInfo again;
    generateDungeon(seed, dungeon, again);
    if (memcmp(snap, rooms, GRID_N) || memcmp(snap + GRID_N, roomFlags, GRID_N) || again.boss != info.boss) {
      CHECK(0, "seed %u: not deterministic", seed); fails++; continue;
    }

    // Shape: room count, doors match on both sides, contents present.
    int count = 0, keyRooms = 0, items = 0, bigKeys = 0, bosses = 0, doors = 0, locks = 0, cracks = 0, bossGates = 0;
    for (int i = 0; i < GRID_N; i++) {
      if (!roomKind(i)) { CHECK(!(rooms[i] & 15), "seed %u: doors on an empty cell", seed); continue; }
      count++;
      for (int d = 0; d < 4; d++) {
        if (!roomDoor(i, d)) continue;
        doors++;
        int n = roomNext(i, d);
        CHECK(n >= 0 && n < GRID_N && roomKind(n) && roomDoor(n, (d + 2) & 3), "seed %u: one-sided door", seed);
        if (d == D_RIGHT || d == D_DOWN) {
          uint8_t g = edgeGate(i, d);
          locks += g == GATE_LOCK; cracks += g == GATE_CRACK; bossGates += g == GATE_BOSS;
        }
      }
      uint8_t k = roomKind(i);
      keyRooms += k == K_KEY; items += k == K_ITEM; bigKeys += k == K_BIGKEY; bosses += k == K_BOSS;
    }
    CHECK(count == info.count && count >= 10 && count <= MAX_ROOMS, "seed %u: %d rooms", seed, count);
    CHECK(dungeon < 5 || count >= MAX_ROOMS - 4, "seed %u dungeon %d: only %d rooms", seed, dungeon, count);
    CHECK(keyRooms == info.locks && locks == info.locks, "seed %u: %d keys for %d locks", seed, keyRooms, locks);
    CHECK(items == 1 && cracks == 1 && bigKeys == 1 && bosses == 1 && bossGates == 1,
          "seed %u: item %d crack %d bigkey %d boss %d", seed, items, cracks, bigKeys, bosses);
    CHECK(roomKind(info.start) == K_START, "seed %u: no start", seed);
    int bossDoors = 0;
    for (int d = 0; d < 4; d++) bossDoors += roomDoor(info.boss, d);
    CHECK(bossDoors == 1, "seed %u: boss room has %d doors", seed, bossDoors);

    // Solvable in any order of opening gates, and every room reachable at the end.
    for (unsigned o = 0; o < 4; o++) {
      int opened = 0;
      if (!solveGraph(info, s * 4 + o, &opened)) { CHECK(0, "seed %u dungeon %d: softlock (order %u)", seed, dungeon, o); fails++; break; }
    }

    // Every room: from the centre, all its doors are reachable on foot.
    uint8_t reached[(ROOM_TILES + 7) / 8];
    for (int i = 0; i < GRID_N; i++) {
      if (!roomKind(i)) continue;
      buildRoom(seed, i);
      roomReach(DOOR_NS_X, DOOR_EW_Y, reached);
      for (int d = 0; d < 4; d++) {
        if (!roomDoor(i, d)) continue;
        int x = d == D_LEFT ? 1 : d == D_RIGHT ? ROOM_W - 2 : DOOR_NS_X;
        int y = d == D_UP ? 1 : d == D_DOWN ? ROOM_H - 2 : DOOR_EW_Y;
        CHECK(bitsGet(reached, y * ROOM_W + x), "seed %u room %d: door %d cut off", seed, i, d);
      }
    }
    if (count < minRooms) minRooms = count;
    if (count > maxRooms) maxRooms = count;
    totalPath += info.pathLen;
    totalLoops += doors / 2 - (count - 1);
  }
  CHECK(!fails, "%d bad dungeons", fails);
  printf("  generator: %d dungeons, %d-%d rooms, path %.1f doors, %.1f loops on average\n",
         SEEDS, minRooms, maxRooms, (double)totalPath / SEEDS, (double)totalLoops / SEEDS);
}

static bool heroInWall2() { return boxBlocked(hero.x >> 4, hero.y >> 4, HERO_W, HERO_W); }

// Entering every room at every door: the hero lands on floor, and from
// there every door and the room's pick-up are reachable on foot.
static void testRoomEntry() {
  uint8_t* reached = scratch + 144;
  int entries = 0;
  for (uint16_t s = 1; s <= 300; s++) {
    gameNewRun(s * 31337u);
    game.dungeon = 1 + s % 6;
    gameEnterDungeon();
    CHECK(roomKind(game.room) == K_START && enemiesAlive() == 0, "seed %u: start room", s);
    for (int i = 0; i < GRID_N; i++) {
      if (!roomKind(i)) continue;
      for (int at = 0; at < 4; at++) {
        if (!roomDoor(i, at)) continue;
        roomFlags[i] &= ~RF_CLEARED;
        gameEnterRoom(i, at);
        entries++;
        if (heroInWall2()) { CHECK(0, "seed %u room %d door %d: hero in a wall", s, i, at); continue; }
        uint8_t hx = ((hero.x >> 4) + 3) >> 3, hy = ((hero.y >> 4) + 3) >> 3;
        roomReach(hx, hy, reached);
        for (int d = 0; d < 4; d++) {
          if (!roomDoor(i, d)) continue;
          int x = d == D_LEFT ? 1 : d == D_RIGHT ? ROOM_W - 2 : DOOR_NS_X;
          int y = d == D_UP ? 1 : d == D_DOWN ? ROOM_H - 2 : DOOR_EW_Y;
          CHECK(bitsGet(reached, y * ROOM_W + x), "seed %u room %d: door %d cut off from door %d", s, i, d, at);
        }
        CHECK(bitsGet(reached, DOOR_EW_Y * ROOM_W + DOOR_NS_X), "seed %u room %d: centre cut off", s, i);
        for (int e = 0; e < MAX_ENEMIES; e++) {
          if (!enemies[e].type) continue;
          int ex = (enemies[e].x >> 4) >> 3, ey = (enemies[e].y >> 4) >> 3;
          int dist = abs(ex - hx) + abs(ey - hy);
          CHECK(dist >= 5 && bitsGet(reached, ey * ROOM_W + ex), "seed %u room %d: enemy spawned %d tiles away", s, i, dist);
        }
      }
    }
  }
  printf("  room entry: %d entries\n", entries);
}

// Gates open by pushing with the right thing; walking out of a door goes to
// the room behind it.
static void testGatesAndDoors() {
  int tested = 0;
  for (uint16_t s = 1; s <= 200 && tested < 50; s++) {
    gameNewRun(s);
    gameEnterDungeon();
    // Find a lock on an east or south door edge.
    for (int i = 0; i < GRID_N; i++) {
      for (int d = 0; d < 4; d++) {
        if (!roomKind(i) || !roomDoor(i, d) || edgeGate(i, d) != GATE_LOCK) continue;
        roomFlags[i] |= RF_CLEARED;
        gameEnterRoom(i, d);   // arrive right in front of that door
        enemiesClear();
        hero.dir = d;
        static const uint8_t BTN[4] = { BTN_UP, BTN_RIGHT, BTN_DOWN, BTN_LEFT };
        game.keys = 0;
        frames(PUSH_OPEN + 20, BTN[d]);
        CHECK(edgeGate(i, d) == GATE_LOCK && game.room == i, "seed %u: lock opened without a key", s);
        game.keys = 1;
        int doors0 = fbDoors;
        uint8_t next = roomNext(i, d);
        frames(PUSH_OPEN, BTN[d]);
        CHECK(edgeGate(i, d) == GATE_NONE && game.keys == 0 && fbDoors > doors0, "seed %u: lock did not open", s);
        frames(40, BTN[d]);
        CHECK(game.room == next, "seed %u: did not walk through the door (room %d, want %d)", s, game.room, next);
        CHECK(roomFlags[next] & RF_VISITED, "seed %u: next room not visited", s);
        tested++;
        goto nextSeed;
      }
    }
  nextSeed:;
  }
  CHECK(tested == 50, "only %d locks tested", tested);

  // Boss room: the Warden; once it is beaten, stairs; the stairs end the
  // dungeon. Re-entering a cleared room spawns nothing.
  for (uint16_t s = 1; s <= 200; s++) {
    gameNewRun(s);
    gameEnterDungeon();
    uint8_t bossRoom = 0;
    while (roomKind(bossRoom) != K_BOSS) bossRoom++;
    uint8_t d = 0;
    while (!roomDoor(bossRoom, d)) d++;
    gameEnterRoom(bossRoom, d);
    CHECK(bossAlive() && enemiesAlive() == 0 && boss.hp == 40, "seed %u: boss room (hp %d)", s, boss.hp);
    CHECK(!heroInWall() && abs((boss.x - hero.x) >> 4) + abs((boss.y - hero.y) >> 4) >= 16, "seed %u: Warden on the hero", s);
    // The door shuts behind the hero until the Warden falls.
    uint8_t ex = d == D_LEFT ? 0 : d == D_RIGHT ? ROOM_W - 1 : DOOR_NS_X;
    uint8_t ey = d == D_UP ? 0 : d == D_DOWN ? ROOM_H - 1 : DOOR_EW_Y;
    CHECK(getTile(ex, ey) == T_BLOCK, "seed %u: boss room door open during the fight", s);
    // Standing still at the door, the hero has 2 s before the Warden hurts.
    uint16_t hp0 = game.hp;
    for (int f = 0; f < 120; f++) frames(1, 0);
    CHECK(game.hp == hp0, "seed %u: Warden hurt the hero at the door %d", s, d);
    bossClear();
    CHECK(frames(1, 0) == PLAY_NONE && (roomFlags[bossRoom] & RF_CLEARED), "seed %u: boss room not cleared", s);
    CHECK(getTile(ex, ey) == T_FLOOR, "seed %u: boss room door still shut", s);
    bool stairs = false;
    for (int p = 0; p < MAX_PICKUPS; p++) stairs |= pickups[p].type == P_EXIT;
    CHECK(stairs, "seed %u: no stairs", s);
    gameEnterRoom(bossRoom, d);
    CHECK(enemiesAlive() == 0 && !bossAlive(), "seed %u: cleared room respawned", s);
    hero.x = (DOOR_NS_X * 8 + 5) * FP; hero.y = (DOOR_EW_Y * 8 + 1) * FP;
    CHECK(frames(1, 0) == PLAY_NEXT, "seed %u: stairs did not end the dungeon", s);
  }
}

// ---------------------------------------------------------------- phase 6

// The Warden in the hand-made room, `dx` px right of the hero, in `state`.
static void placeBoss(int dx, uint8_t state, uint8_t attack) {
  bossSpawn();
  boss.x = hero.x + dx * FP - 3 * FP; boss.y = hero.y - 3 * FP;
  boss.state = state; boss.attack = attack; boss.timer = state == BS_TELE ? 1 : 200;
  boss.chain = 1;
}

static void testBoss() {
  gameNewRun(1); game.dungeon = 10;
  bossSpawn();
  CHECK(boss.hp == 110 && boss.maxHp == 110, "dungeon 10 Warden hp %d", boss.hp);
  game.dungeon = 255; bossSpawn();
  CHECK(boss.hp == 1945, "dungeon 255 Warden hp %d", boss.hp);

  // The sword clangs until it staggers; then it bites. Bombs always hurt.
  emptyRoom(5, 3, D_RIGHT);
  placeBoss(12, BS_WALK, 0);
  boss.timer = 200;
  int blocks0 = fbBlocks;
  frames(1, BTN_A); frames(SWING_FRAMES, 0);
  CHECK(boss.hp == 40 && fbBlocks > blocks0, "sword hurt a Warden that wasn't staggered");
  emptyRoom(5, 3, D_RIGHT);
  placeBoss(12, BS_STAGGER, 0);
  game.stat[S_STR] = 8;
  frames(1, BTN_A); frames(SWING_FRAMES, 0);
  CHECK(boss.hp == 32, "staggered Warden hp %d", boss.hp);
  boss.iframes = 0;
  CHECK(bossHit(12, true) && boss.hp == 20, "bomb");
  boss.state = BS_WALK; boss.iframes = 0;
  CHECK(bossHit(12, true) && boss.hp == 8, "bomb outside the stagger");
  boss.iframes = 0; boss.hp = 2;
  CHECK(bossHit(5, true) && !bossAlive(), "Warden not beaten at 0 hp");

  // Touching it hurts (the shield doesn't help).
  emptyRoom(5, 3, D_RIGHT);
  placeBoss(8, BS_WALK, 0);
  boss.timer = 200;
  frames(2, 0);
  CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(2), "touching the Warden did not hurt");

  // Charge: dashes at the hero until a wall, then (chain of 1) staggers.
  emptyRoom(3, 3, D_UP);
  setTile(4, 2, T_FLOOR); setTile(4, 4, T_FLOOR);   // nothing between them
  placeBoss(40, BS_TELE, BS_CHARGE);
  frames(2, 0);
  CHECK(boss.state == BS_CHARGE && boss.dir8 == 6, "charge heading %d", boss.dir8);
  frames(50, 0);
  CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(2), "charge did not hurt");
  CHECK(boss.state == BS_STAGGER, "no stagger after the charge (state %d)", boss.state);
  // Fan: 3 sparks; 5 from dungeon 9.
  emptyRoom(3, 3, D_RIGHT);
  placeBoss(40, BS_TELE, BS_FAN);
  frames(2, 0);
  CHECK(shotsLive() == 3, "fan of %d", shotsLive());
  emptyRoom(3, 3, D_RIGHT);
  game.dungeon = 9;
  placeBoss(40, BS_TELE, BS_FAN);
  frames(2, 0);
  CHECK(shotsLive() == 5, "deep fan of %d", shotsLive());
  // Slam: hurts within reach, through the shield.
  emptyRoom(5, 3, D_RIGHT);
  placeBoss(22, BS_TELE, BS_SLAM);
  frames(4, 0);
  CHECK(game.hp == MAX_HEARTS * HP_HEART - enemyDamage(2), "slam did not hurt");
  emptyRoom(3, 3, D_RIGHT);
  placeBoss(40, BS_TELE, BS_SLAM);
  frames(20, 0);
  CHECK(game.hp == MAX_HEARTS * HP_HEART, "slam hurt from far away");

  // A long fight: every attack follows a full telegraph; chains are
  // 1 + dungeon / 8 long (at most 3); it never ends up in a wall.
  for (uint8_t dg = 1; dg <= 24; dg += 7) {
    emptyRoom(1, 1, D_DOWN);
    game.dungeon = dg;
    game.maxHearts = 255; game.hp = gameFullHp();
    bossSpawn();
    uint8_t prev = boss.state, tele = 0, chain = 0, maxChain = 0, attacks = 0;
    for (int f = 0; f < 6000; f++) {
      frames(1, 0);
      hero.iframes = 0; game.hp = 4000;
      CHECK(!boxBlocked(boss.x >> 4, boss.y >> 4, BOSS_W, BOSS_W), "dungeon %d: Warden in a wall", dg);
      if (boss.state == BS_TELE) tele++;
      if (prev == BS_TELE && boss.state != BS_TELE) {
        CHECK(tele >= bossTelegraph(), "dungeon %d: attack after %d telegraph frames", dg, tele);
        chain++; attacks++;
      }
      if (boss.state == BS_STAGGER && prev != BS_STAGGER) {
        if (chain > maxChain) maxChain = chain;
        chain = 0;
      }
      if (boss.state != BS_TELE) tele = 0;
      prev = boss.state;
    }
    uint8_t want = dg < 16 ? 1 + dg / 8 : 3;
    CHECK(attacks > 10 && maxChain == want, "dungeon %d: %d attacks, chains of %d (want %d)", dg, attacks, maxChain, want);
  }
}

// Each stat's own perks.
static void testStatPerks() {
  // Dexterity: a shorter swing, and about one hit in four dodged at 8 points.
  gameNewRun(1);
  CHECK(heroSwingLen() == SWING_FRAMES, "swing %d", heroSwingLen());
  game.stat[S_DEX] = 24;
  CHECK(heroSwingLen() == SWING_FRAMES - 3, "Dexterity 24 swing %d", heroSwingLen());
  game.stat[S_DEX] = 8;
  game.maxHearts = 255; game.hp = gameFullHp();
  int hurt = 0;
  for (int k = 0; k < 800; k++) { hero.iframes = 0; hurt += heroHurt(D_LEFT, 1); }
  CHECK(hurt >= 560 && hurt <= 640, "Dexterity 8 dodged %d of 800", 800 - hurt);
  game.stat[S_DEX] = 0; game.hp = gameFullHp(); hurt = 0;
  for (int k = 0; k < 100; k++) { hero.iframes = 0; hurt += heroHurt(D_LEFT, 1); }
  CHECK(hurt == 100, "Dexterity 0 dodged %d of 100", 100 - hurt);

  // Strength: further knockback, a longer daze, and kills heal.
  for (int str = 0; str <= 8; str += 8) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_STR] = str;
    uint8_t i = restingEnemy(9, 0);
    enemies[i].hp = 100;
    enemies[i].state = ES_TELEGRAPH;
    enemyHit(i, 4, D_LEFT);
    int kb = abs(enemies[i].kbx) + abs(enemies[i].kby);
    CHECK(enemies[i].state == ES_REST && enemies[i].timer == CINDER_REST + (str ? 30 : 0), "Strength %d daze %d", str, enemies[i].timer);
    CHECK(str ? kb > KNOCK : kb == KNOCK, "Strength %d knockback %d", str, kb);
    game.hp = 4;
    enemies[i].hp = 1; enemies[i].iframes = 0;
    enemyHit(i, 4, D_LEFT);
    CHECK(!enemies[i].type && game.hp == (str ? 5u : 4u), "Strength %d kill heal: hp %d", str, game.hp);
  }

  // Vitality: a quarter heart every 256 frames at 8 points.
  emptyRoom(7, 3, D_RIGHT);
  game.stat[S_VIT] = 8; game.maxHearts = MAX_HEARTS + 8; game.hp = 4;
  frames(256, 0);
  CHECK(game.hp == 5, "Vitality regeneration: hp %d", game.hp);

  // Guard: a block strikes back.
  emptyRoom(7, 3, D_RIGHT);
  game.stat[S_GRD] = 8;
  uint8_t i = restingEnemy(20, 0);
  enemies[i].hp = 100;
  enemies[i].state = ES_LUNGE; enemies[i].dir = D_LEFT; enemies[i].timer = CINDER_LUNGE_T;
  frames(20, 0);
  CHECK(game.hp == gameFullHp() && enemies[i].hp == 98, "Guard riposte: enemy hp %d", enemies[i].hp);
}


// ---------------------------------------------------------------- skills

// Dash: two presses of `btn` a frame apart.
static void doubleTap(uint8_t btn) { frames(1, btn); frames(1, 0); frames(1, btn); }

static void testSkills() {
  // Unlocked at 3, 8, 16 and 24 points of their stat.
  bossClear();   // an earlier test's Warden
  gameNewRun(1);
  game.stat[S_DEX] = 2;  CHECK(!hasSkill(SK_DASH), "Dash at 2");
  game.stat[S_DEX] = 3;  CHECK(hasSkill(SK_DASH) && !hasSkill(SK_QUICK), "Dexterity 3");
  game.stat[S_DEX] = 8;  CHECK(hasSkill(SK_QUICK) && !hasSkill(SK_WHIRL), "Dexterity 8");
  game.stat[S_DEX] = 16; CHECK(hasSkill(SK_WHIRL) && !hasSkill(SK_FLURRY), "Dexterity 16");
  game.stat[S_DEX] = 24; CHECK(hasSkill(SK_FLURRY) && !hasSkill(SK_SUNDER), "Dexterity 24");

  // Sunder: the sword bites through a Clinker's armour.
  for (int str = 2; str <= 3; str++) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_STR] = str;
    uint8_t i = enemySpawn(E_CLINKER, 1, 1);
    enemies[i].x = hero.x + 9 * FP; enemies[i].y = hero.y;
    enemies[i].dir = D_LEFT; enemies[i].state = ES_TELEGRAPH; enemies[i].timer = 255;
    uint8_t hp = enemies[i].hp;
    frames(1, BTN_A); frames(SWING_FRAMES, 0);
    CHECK(str == 3 ? enemies[i].hp < hp || !enemies[i].type : enemies[i].hp == hp,
          "Sunder at Strength %d: hp %d of %d", str, enemies[i].hp, hp);
  }

  // Quake: a 40 px spin box instead of 24.
  for (int str = 7; str <= 8; str++) {
    gameNewRun(1); game.stat[S_STR] = str;
    heroReset(40 * FP, 24 * FP); hero.spin = 10;
    int16_t x, y; uint8_t w, h, d;
    CHECK(heroAttackBox(x, y, w, h, &d) && w == (str == 8 ? 40 : 24), "Quake at %d: spin box %d", str, w);
  }

  // Dash: a double tap moves 24 px, and nothing hurts the hero meanwhile.
  for (int dex = 2; dex <= 3; dex++) {
    emptyRoom(3, 3, D_UP);
    game.stat[S_DEX] = dex;
    int16_t x0 = hero.x;
    doubleTap(BTN_RIGHT);
    bool dashing = hero.dash;
    CHECK(dashing == (dex == 3), "Dash at %d: dash %d", dex, hero.dash);
    if (dashing) CHECK(!heroHurt(D_LEFT, 4), "Dash at %d: hurt while dashing", dex);
    frames(DASH_FRAMES, 0);
    int16_t dx = hero.x - x0;
    CHECK(dex == 3 ? dx > 20 * FP && hero.dir == D_RIGHT : dx < 6 * FP, "Dash at %d: moved %d", dex, dx);
    doubleTap(BTN_RIGHT);
    CHECK(!hero.dash, "Dash at %d: again before the cool-down", dex);
  }

  // Barge (Strength 16, with Dash): the dash shoves a telegraphing enemy
  // and breaks its attack, without hurting it.
  for (int str = 15; str <= 16; str++) {
    emptyRoom(3, 3, D_RIGHT);
    game.stat[S_STR] = str; game.stat[S_DEX] = 3;
    uint8_t i = restingEnemy(16, 0);
    enemies[i].state = ES_TELEGRAPH;
    uint8_t hp = enemies[i].hp;
    doubleTap(BTN_RIGHT);
    frames(4, 0);
    CHECK(enemies[i].hp == hp, "Barge at %d: enemy hurt", str);
    CHECK((enemies[i].state == ES_REST) == (str == 16), "Barge at %d: enemy state %d", str, enemies[i].state);
  }
  memset(enemies, 0, sizeof(enemies));

  // Shockwave: releasing a full spin fires four sparks of the hero's own.
  for (int str = 23; str <= 24; str++) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_STR] = str;
    hero.charge = heroChargeFull(); hero.fromSwing = true; hero.prevButtons = BTN_A;
    frames(1, 0);
    int ours = 0;
    for (int k = 0; k < MAX_SHOTS; k++) ours += shots[k].life > SHOT_OURS;
    CHECK(hero.spin && ours == (str == 24 ? 4 : 0), "Shockwave at %d: %d sparks", str, ours);
  }
  memset(shots, 0, sizeof(shots));

  // Quickstep: full speed while charging. Whirl: moves while spinning.
  for (int dex = 7; dex <= 8; dex++) {
    emptyRoom(3, 3, D_RIGHT);
    game.stat[S_DEX] = dex;
    hero.charge = 1; hero.fromSwing = true; hero.prevButtons = BTN_A | BTN_RIGHT;
    int16_t x0 = hero.x;
    frames(10, BTN_A | BTN_RIGHT);
    int16_t dx = hero.x - x0;
    CHECK(dex == 8 ? dx > 170 : dx < 120, "Quickstep at %d: moved %d", dex, dx);
  }
  for (int dex = 15; dex <= 16; dex++) {
    emptyRoom(3, 3, D_UP);
    game.stat[S_DEX] = dex;
    hero.spin = SPIN_FRAMES;
    int16_t x0 = hero.x;
    frames(8, BTN_RIGHT);
    CHECK(dex == 16 ? hero.x > x0 && hero.dir == D_UP : hero.x == x0, "Whirl at %d: moved %d", dex, hero.x - x0);
  }

  // Flurry: a press in the second half of a swing starts the next one.
  for (int dex = 23; dex <= 24; dex++) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_DEX] = dex;
    uint8_t len = heroSwingLen();
    frames(1, BTN_A); frames(len - 3, 0);
    uint8_t left = hero.swing;
    frames(1, BTN_A);
    CHECK(dex == 24 ? hero.swing == len : hero.swing == left - 1, "Flurry at %d: swing %d (len %d)", dex, hero.swing, len);
  }

  // Hearty: about twice the drops.
  int drops[2] = { 0, 0 };
  for (int vit = 2; vit <= 3; vit++) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_VIT] = vit;
    for (int k = 0; k < 400; k++) {
      memset(pickups, 0, sizeof(pickups));
      uint8_t i = restingEnemy(30, 0);
      enemies[i].hp = 1;
      enemyHit(i, 4, D_LEFT);
      for (int p = 0; p < MAX_PICKUPS; p++) drops[vit - 2] += pickups[p].type != P_NONE;
    }
  }
  CHECK(drops[1] > drops[0] * 3 / 2, "Hearty: %d drops, %d without", drops[1], drops[0]);

  // Last Stand: half as much damage again on the last heart.
  for (int vit = 7; vit <= 8; vit++) {
    gameNewRun(1); game.stat[S_VIT] = vit; game.stat[S_STR] = 0;
    game.hp = 2 * HP_HEART;
    CHECK(heroDamage(1) == 4, "Last Stand at %d with two hearts: %d", vit, heroDamage(1));
    game.hp = HP_HEART;
    CHECK(heroDamage(1) == (vit == 8 ? 6 : 4), "Last Stand at %d: %d", vit, heroDamage(1));
  }

  // Second Wind: a fatal hit leaves a quarter heart, once a dungeon.
  gameNewRun(1); heroReset(40 * FP, 24 * FP); game.stat[S_VIT] = 15; game.hp = 3;
  CHECK(heroHurt(D_LEFT, 8) && game.hp == 0, "Second Wind at 15");
  gameNewRun(1); heroReset(40 * FP, 24 * FP); game.stat[S_VIT] = 16; game.hp = 3;
  CHECK(heroHurt(D_LEFT, 8) && game.hp == 1 && game.windUsed, "Second Wind: hp %d", game.hp);
  hero.iframes = 0;
  CHECK(heroHurt(D_LEFT, 8) && game.hp == 0, "Second Wind twice in a dungeon");

  // Feast: a heart heals two.
  for (int vit = 23; vit <= 24; vit++) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_VIT] = vit; game.maxHearts = 20; game.hp = 4;
    pickupDrop(P_HEART, (hero.x >> 4) - 1, (hero.y >> 4) - 1);
    frames(2, 0);
    CHECK(game.hp == (vit == 24 ? 12u : 8u), "Feast at %d: hp %d", vit, game.hp);
  }

  // Reflect: a blocked spark flies back and burns an enemy behind it.
  for (int grd = 2; grd <= 3; grd++) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_GRD] = grd;
    uint8_t i = restingEnemy(40, 0);
    enemies[i].hp = 100;
    fireShot(hero.x + 20 * FP, hero.y + FP, 6);   // flying left, at the hero's front
    frames(60, 0);
    CHECK(grd == 3 ? enemies[i].hp < 100 : enemies[i].hp == 100, "Reflect at %d: enemy hp %d", grd, enemies[i].hp);
    CHECK(game.hp == gameFullHp(), "Reflect at %d: hero hurt", grd);
  }

  // Spark Ward: while charging, a spark from behind is blocked.
  for (int grd = 7; grd <= 8; grd++) {
    emptyRoom(7, 3, D_RIGHT);
    game.stat[S_GRD] = grd;
    hero.charge = 1; hero.fromSwing = true; hero.prevButtons = BTN_A;
    fireShot(hero.x - 20 * FP, hero.y + FP, 2);   // flying right, at the hero's back
    frames(30, BTN_A);
    CHECK((game.hp == gameFullHp()) == (grd == 8), "Spark Ward at %d: hp %d", grd, game.hp);
  }

  // Steadfast: no knockback.
  for (int grd = 15; grd <= 16; grd++) {
    gameNewRun(1); game.stat[S_GRD] = grd; heroReset(40 * FP, 24 * FP);
    heroHurt(D_LEFT, 1);
    CHECK((hero.kbx || hero.kby) == (grd == 15), "Steadfast at %d: knockback %d,%d", grd, hero.kbx, hero.kby);
  }

  // Bastion: the shield covers the sides.
  for (int grd = 23; grd <= 24; grd++) {
    emptyRoom(7, 3, D_UP);
    game.stat[S_GRD] = grd;
    uint8_t i = restingEnemy(20, 0);
    enemies[i].hp = 100;
    enemies[i].state = ES_LUNGE; enemies[i].dir = D_LEFT; enemies[i].timer = CINDER_LUNGE_T;
    frames(20, 0);
    CHECK((game.hp == gameFullHp()) == (grd == 24), "Bastion at %d: hp %d", grd, game.hp);
  }
}

int main() {
  testRng();
  testFloorSeed();
  testTiles();
  testReach();
  testRun();
  testMovement();
  testStatPerks();
  testSword();
  testShieldAndHurt();
  testEnemies();
  testStats();
  testBombs();
  testBoss();
  testSkills();
  testFuzz();
  testGenerator();
  testRoomEntry();
  testGatesAndDoors();
  if (failures) { printf("%d FAILURES\n", failures); return 1; }
  printf("host tests PASSED\n");
  return 0;
}
