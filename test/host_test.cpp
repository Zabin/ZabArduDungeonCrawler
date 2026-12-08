// Desktop unit tests for the game logic (no Arduboy headers).
// Build and run with:  make -C test
#include "../Emberdeep/dungeon.h"
#include "../Emberdeep/game.h"
#include <stdio.h>
#include <string.h>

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
  int floors = 0;
  for (int y = 0; y < ROOM_H; y++)
    for (int x = 0; x < ROOM_W; x++) floors += getTile(x, y) == T_FLOOR;
  CHECK(roomReach(ROOM_W / 2, ROOM_H / 2, reached) == floors, "room not fully reachable");
  CHECK(bitsGet(reached, 3 * ROOM_W + 0), "west door not reached");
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

int main() {
  testRng();
  testFloorSeed();
  testTiles();
  testReach();
  testRun();
  if (failures) { printf("%d FAILURES\n", failures); return 1; }
  printf("host tests PASSED\n");
  return 0;
}
