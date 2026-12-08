// Desktop unit tests for the game logic (no Arduboy headers).
// Build and run with:  make -C test
#include "../Emberdeep/dungeon.h"
#include "../Emberdeep/game.h"
#include "../Emberdeep/hero.h"
#include "../Emberdeep/enemies.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int fbBlocks, fbHurts, fbHits, fbKills, fbChargeds, fbSpins;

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

// BFS: the hand-made room is all reachable from the middle; a wall line cuts it.
static void testReach() {
  uint8_t reached[(ROOM_TILES + 7) / 8];
  gameNewRun(0xBEEF);
  gameEnterRoom();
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
  CHECK(game.hearts == game.maxHearts && game.maxHearts == MAX_HEARTS, "new run hearts");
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
  gameEnterRoom();
  enemiesClear();
  game.waveTimer = 250;            // no wave for a while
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
  frames(1, BTN_A);
  frames(SWING_FRAMES + 2, 0);
  CHECK(enemies[front].hp == CINDER_HP - 1, "front enemy not hit (hp %d)", enemies[front].hp);
  CHECK(enemies[back].hp == CINDER_HP, "enemy behind was hit");
  CHECK(enemies[front].kbx > 0 || enemies[front].x > hero.x + 9 * FP, "no knockback on the enemy");
  // A second swing kills it (after its i-frames).
  emptyRoom(7, 3, D_UP);
  uint8_t up = restingEnemy(0, -9);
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
  for (int k = 0; k < 8; k++) enemies[idx[k]].hp = 5;   // survive the swing
  int charged = fbChargeds, spins = fbSpins;
  frames(SWING_FRAMES + CHARGE_FULL + 5, BTN_A);
  CHECK(heroCharged() && fbChargeds == charged + 1, "not charged");
  for (int k = 0; k < 8; k++) {   // the first swing knocked some away: put them back
    Enemy& e = enemies[idx[k]];
    e.x = hero.x + OX[k] * FP; e.y = hero.y + OY[k] * FP; e.kbx = e.kby = 0; e.hp = 4;
  }
  frames(SPIN_FRAMES + 1, 0);
  CHECK(fbSpins == spins + 1, "no spin");
  for (int k = 0; k < 8; k++) CHECK(enemies[idx[k]].hp == 2, "spin missed direction %d (hp %d)", k, enemies[idx[k]].hp);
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
    frames(12, 0);
    if (behind) CHECK(game.hearts == MAX_HEARTS - 1 && hero.iframes, "lunge from behind did not hurt");
    else CHECK(game.hearts == MAX_HEARTS && fbBlocks == blocks + 1, "front lunge not blocked");
  }
  // I-frames: touching an enemy hurts once, not again within HERO_IFRAMES.
  emptyRoom(7, 3, D_UP);
  uint8_t i = restingEnemy(4, 0);
  frames(1, 0);
  CHECK(game.hearts == MAX_HEARTS - 1, "contact did not hurt");
  enemies[i].x = hero.x; enemies[i].y = hero.y; enemies[i].kbx = enemies[i].kby = 0;
  frames(HERO_IFRAMES - 10, 0);
  CHECK(game.hearts == MAX_HEARTS - 1, "hurt again during i-frames");
  // Death: three hearts and it's over.
  emptyRoom(7, 3, D_UP);
  game.hearts = 1;
  restingEnemy(3, 0);
  CHECK(frames(2, 0) == PLAY_DEAD, "no death at 0 hearts");
}

// Random play: the hero and enemies never end up inside a wall, a lunge
// always follows a full telegraph, and the same inputs replay exactly.
static uint32_t fuzz(uint16_t seed, int nframes, bool check) {
  srand(seed);
  gameNewRun(seed);
  gameEnterRoom();
  uint8_t buttons = 0;
  int teleFrames[MAX_ENEMIES] = {0};
  uint8_t prevState[MAX_ENEMIES] = {0};
  uint32_t hash = 2166136261u;
  for (int f = 0; f < nframes; f++) {
    if (rand() % 12 == 0) {
      static const uint8_t DIRS[] = { 0, BTN_UP, BTN_DOWN, BTN_LEFT, BTN_RIGHT, BTN_UP | BTN_LEFT, BTN_DOWN | BTN_RIGHT };
      buttons = DIRS[rand() % 7] | (rand() % 3 == 0 ? BTN_A : 0);
    }
    if (gameUpdate(buttons) == PLAY_DEAD) game.hearts = MAX_HEARTS;
    if (!check) continue;
    if (heroInWall()) { CHECK(0, "seed %u frame %d: hero in a wall", seed, f); return 0; }
    for (int i = 0; i < MAX_ENEMIES; i++) {
      Enemy& e = enemies[i];
      if (!e.type) { prevState[i] = 0; teleFrames[i] = 0; continue; }
      if (boxBlocked(e.x >> 4, e.y >> 4, ENEMY_W, ENEMY_W)) { CHECK(0, "seed %u frame %d: enemy in a wall", seed, f); return 0; }
      if (e.state == ES_TELEGRAPH) teleFrames[i]++;
      if (e.state == ES_LUNGE && prevState[i] != ES_LUNGE) {
        CHECK(prevState[i] == ES_TELEGRAPH && teleFrames[i] >= CINDER_TELEGRAPH,
              "seed %u: lunge after %d telegraph frames", seed, teleFrames[i]);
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
  printf("  fuzz: 200 000 frames, %d kills, %d hurts\n", fbKills - kills0, fbHurts - hurts0);
}

int main() {
  testRng();
  testFloorSeed();
  testTiles();
  testReach();
  testRun();
  testMovement();
  testSword();
  testShieldAndHurt();
  testFuzz();
  if (failures) { printf("%d FAILURES\n", failures); return 1; }
  printf("host tests PASSED\n");
  return 0;
}
