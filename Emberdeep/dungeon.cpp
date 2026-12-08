#include "dungeon.h"
#include <string.h>

const int8_t DX[4] = { 0, 1, 0, -1 };
const int8_t DY[4] = { -1, 0, 1, 0 };

uint8_t roomData[(ROOM_TILES + 3) / 4];
uint8_t scratch[SCRATCH_SIZE];
uint8_t rooms[GRID_N];
uint8_t roomFlags[GRID_N];

static uint16_t rngState = 1;

// ---------------------------------------------------------------- storage

uint8_t getTile(uint8_t x, uint8_t y) {
  uint8_t i = y * ROOM_W + x;
  return (roomData[i >> 2] >> ((i & 3) * 2)) & 3;
}

void setTile(uint8_t x, uint8_t y, uint8_t t) {
  uint8_t i = y * ROOM_W + x;
  uint8_t shift = (i & 3) * 2;
  roomData[i >> 2] = (roomData[i >> 2] & ~(3 << shift)) | ((t & 3) << shift);
}

bool inRoom(int8_t x, int8_t y) {
  return x >= 0 && y >= 0 && x < ROOM_W && y < ROOM_H;
}

void fillRoom(uint8_t t) {
  t &= 3;
  memset(roomData, t | (t << 2) | (t << 4) | (t << 6), sizeof(roomData));
}

bool bitsGet(const uint8_t* bits, uint16_t i) { return bits[i >> 3] & (1 << (i & 7)); }
void bitsSet(uint8_t* bits, uint16_t i) { bits[i >> 3] |= (1 << (i & 7)); }

// ---------------------------------------------------------------- PRNG

void rngSeed(uint16_t s) { rngState = s ? s : 0xACE1; }

uint16_t rngNext() {
  // 16-bit xorshift (7, 9, 8): full period of 65535.
  rngState ^= rngState << 7;
  rngState ^= rngState >> 9;
  rngState ^= rngState << 8;
  return rngState;
}

uint8_t rngRange(uint8_t n) { return n ? rngNext() % n : 0; }

uint16_t floorSeed(uint16_t runSeed, uint8_t dungeon) {
  uint16_t s = runSeed + (uint16_t)dungeon * 40503u;
  return s ? s : 1;
}

// ---------------------------------------------------------------- movement

uint8_t moveFly;

bool boxBlocked(int16_t px, int16_t py, uint8_t w, uint8_t h) {
  if (px < 0 || py < 0 || px + w > ROOM_PX_W || py + h > ROOM_PX_H) return true;
  uint8_t x0 = px >> 3, x1 = (px + w - 1) >> 3;
  uint8_t y0 = py >> 3, y1 = (py + h - 1) >> 3;
  for (uint8_t ty = y0; ty <= y1; ty++)
    for (uint8_t tx = x0; tx <= x1; tx++)
      if (getTile(tx, ty) != T_FLOOR && !(moveFly && getTile(tx, ty) == T_PIT)) return true;
  return false;
}

#define NUDGE_PX 3

// One axis. a is the moving coordinate, b the other one; horiz says which
// is x. Returns true if it hit something.
static bool moveAxis(int16_t& a, int16_t& b, int16_t d, uint8_t w, uint8_t h, bool horiz, bool nudge) {
  while (d) {
    int16_t step = d > FP ? FP : (d < -FP ? -FP : d);
    int16_t na = a + step;
    int16_t ax = horiz ? na : b, ay = horiz ? b : na;
    if (!boxBlocked(ax >> 4, ay >> 4, w, h)) {
      a = na;
      d -= step;
      continue;
    }
    if (nudge) {
      // Blocked by a corner: if the box would be free a few pixels to one
      // side, slide 1 px that way instead (only if that pixel is free now).
      for (int8_t k = 1; k <= NUDGE_PX; k++) {
        for (int8_t s = -1; s <= 1; s += 2) {
          int16_t nb = b + s * k * FP;
          int16_t fx = horiz ? na : nb, fy = horiz ? nb : na;
          int16_t ob = b + s * FP;
          int16_t sx = horiz ? a : ob, sy = horiz ? ob : a;
          if (!boxBlocked(fx >> 4, fy >> 4, w, h) && !boxBlocked(sx >> 4, sy >> 4, w, h)) {
            b = ob;
            return true;
          }
        }
      }
    }
    return true;
  }
  return false;
}

uint8_t moveBody(int16_t& x, int16_t& y, int16_t dx, int16_t dy, uint8_t w, uint8_t h, bool nudge) {
  uint8_t hit = 0;
  if (dx && moveAxis(x, y, dx, w, h, true, nudge && !dy)) hit |= MOVE_HIT_X;
  if (dy && moveAxis(y, x, dy, w, h, false, nudge && !dx)) hit |= MOVE_HIT_Y;
  return hit;
}

// ---------------------------------------------------------------- BFS

// Breadth-first search with the queue in scratch: every tile enters it at
// most once, so ROOM_TILES entries are enough and it never wraps.
uint8_t roomReach(uint8_t sx, uint8_t sy, uint8_t* reached) {
  memset(reached, 0, (ROOM_TILES + 7) / 8);
  if (!inRoom(sx, sy) || getTile(sx, sy) != T_FLOOR) return 0;
  uint8_t head = 0, tail = 0;
  scratch[tail++] = sy * ROOM_W + sx;
  bitsSet(reached, scratch[0]);
  while (head < tail) {
    uint8_t i = scratch[head++];
    uint8_t x = i % ROOM_W, y = i / ROOM_W;
    for (uint8_t d = 0; d < 4; d++) {
      int8_t nx = x + DX[d], ny = y + DY[d];
      if (!inRoom(nx, ny) || getTile(nx, ny) != T_FLOOR) continue;
      uint8_t n = ny * ROOM_W + nx;
      if (bitsGet(reached, n)) continue;
      bitsSet(reached, n);
      scratch[tail++] = n;
    }
  }
  return tail;
}

// ---------------------------------------------------------------- dungeon graph

uint8_t roomNext(uint8_t i, uint8_t d) {
  static const int8_t STEP[4] = { -GRID_W, 1, GRID_W, -1 };
  return i + STEP[d];
}

// Is there a cell in direction d of cell i (inside the grid)?
static bool cellNext(uint8_t i, uint8_t d, uint8_t& n) {
  uint8_t x = i % GRID_W, y = i / GRID_W;
  if ((d == D_UP && !y) || (d == D_DOWN && y == GRID_H - 1) ||
      (d == D_LEFT && !x) || (d == D_RIGHT && x == GRID_W - 1)) return false;
  n = roomNext(i, d);
  return true;
}

// Gates live on the east and south edge of the room west / north of them.
uint8_t edgeGate(uint8_t i, uint8_t d) {
  if (d == D_LEFT) { i--; d = D_RIGHT; }
  else if (d == D_UP) { i -= GRID_W; d = D_DOWN; }
  return (roomFlags[i] >> (d == D_RIGHT ? 0 : 2)) & 3;
}

void setEdgeGate(uint8_t i, uint8_t d, uint8_t g) {
  if (d == D_LEFT) { i--; d = D_RIGHT; }
  else if (d == D_UP) { i -= GRID_W; d = D_DOWN; }
  uint8_t sh = d == D_RIGHT ? 0 : 2;
  roomFlags[i] = (roomFlags[i] & ~(3 << sh)) | (g << sh);
}

static void connect(uint8_t a, uint8_t d, uint8_t b) {
  rooms[a] |= 1 << d;
  rooms[b] |= 1 << ((d + 2) & 3);
}

static void setKind(uint8_t i, uint8_t k) { rooms[i] = (rooms[i] & 0x0F) | (k << 4); }

// Working arrays in scratch.
#define G_DIST   (scratch)          // tree distance from the start, 0xFF = not in the dungeon
#define G_REGION (scratch + 64)     // gates crossed from the start
#define G_LIST   (scratch + 128)    // rooms in the order they were added, then the path

// The neighbour one step closer to the start (in the tree).
static uint8_t parentOf(uint8_t i, uint8_t& dir) {
  for (uint8_t d = 0; d < 4; d++) {
    if (!roomDoor(i, d)) continue;
    uint8_t n = roomNext(i, d);
    if (G_DIST[n] + 1 == G_DIST[i]) { dir = d; return n; }
  }
  dir = 0;
  return i;
}

// One attempt; false if the path to the boss is too short for the gates.
static bool tryGenerate(uint8_t dungeon, DungeonInfo& info) {
  memset(rooms, 0, sizeof(rooms));
  memset(roomFlags, 0, sizeof(roomFlags));
  memset(G_DIST, 0xFF, 64);
  memset(G_REGION, 0, 64);
  uint8_t want = 10 + 3 * dungeon;
  if (want > MAX_ROOMS) want = MAX_ROOMS;

  // Tree: grow from the start, half the time from one of the newest
  // rooms, which makes longer corridors of rooms and a longer main path.
  uint8_t start = (GRID_H - 1) * GRID_W + 2 + rngRange(4);
  uint8_t count = 1;
  G_DIST[start] = 0;
  G_LIST[0] = start;
  for (uint16_t tries = 0; count < want && tries < 600; tries++) {
    uint8_t base = rngRange(2) ? G_LIST[count - 1 - rngRange(count < 3 ? count : 3)]
                               : G_LIST[rngRange(count)];
    uint8_t d = rngRange(4), n;
    if (!cellNext(base, d, n) || G_DIST[n] != 0xFF) continue;
    connect(base, d, n);
    G_DIST[n] = G_DIST[base] + 1;
    G_LIST[count++] = n;
  }

  // Boss: the farthest room (in a tree that is always a dead end).
  uint8_t boss = start;
  for (uint8_t i = 0; i < GRID_N; i++)
    if (G_DIST[i] != 0xFF && G_DIST[i] > G_DIST[boss]) boss = i;
  uint8_t len = G_DIST[boss];

  // Gates: `gates` small locks and the cracked wall on path doors 1 .. len-2
  // (door k joins path room k and k+1), the boss door is the last one.
  uint8_t locks = 1 + dungeon / 2;
  if (locks > 3) locks = 3;
  if (len < 3) return false;
  if (locks + 1 > len - 2) locks = len - 3;
  uint8_t gates = locks + 1;

  // The path, start to boss, into G_LIST.
  for (uint8_t i = boss, k = len;; k--) {
    G_LIST[k] = i;
    if (!k) break;
    uint8_t d;
    i = parentOf(i, d);
  }
  // Choose `gates` of the doors 1 .. len-2, each with the right odds.
  uint8_t slots = len - 2, need = gates, cracked = rngRange(gates), g = 0;
  for (uint8_t k = 1; k <= len - 2; k++, slots--) {
    if (rngRange(slots) >= need) continue;
    uint8_t b = G_LIST[k + 1], d;
    parentOf(b, d);   // d: from b back toward path room k
    setEdgeGate(b, d, g == cracked ? GATE_CRACK : GATE_LOCK);
    need--;
    g++;
  }
  {
    uint8_t d;
    parentOf(boss, d);
    setEdgeGate(boss, d, GATE_BOSS);
  }

  // Regions: the gates crossed on the way from the start, room by room in
  // order of distance.
  for (uint8_t dist = 1; dist <= len + MAX_ROOMS; dist++) {
    for (uint8_t i = 0; i < GRID_N; i++) {
      if (G_DIST[i] != dist) continue;
      uint8_t d, p = parentOf(i, d);
      G_REGION[i] = G_REGION[p] + (edgeGate(i, d) ? 1 : 0);
    }
  }

  // Contents: start, boss, then for each region before a gate the thing
  // that opens it (key, item, or the big key before the boss door): the
  // deepest room in that region, off the main path if possible.
  for (uint8_t i = 0; i < GRID_N; i++) if (G_DIST[i] != 0xFF) setKind(i, K_NORMAL);
  setKind(start, K_START);
  setKind(boss, K_BOSS);
  uint8_t onPath[8];
  memset(onPath, 0, sizeof(onPath));
  for (uint8_t k = 0; k <= len; k++) bitsSet(onPath, G_LIST[k]);
  for (uint8_t r = 0; r <= gates; r++) {
    uint8_t best = NONE, bestScore = 0;
    for (uint8_t i = 0; i < GRID_N; i++) {
      if (G_REGION[i] != r || roomKind(i) != K_NORMAL) continue;
      uint8_t score = 1 + G_DIST[i] + (bitsGet(onPath, i) ? 0 : 8) + rngRange(4);
      if (score > bestScore) { bestScore = score; best = i; }
    }
    if (best == NONE) return false;
    // Which gate closes region r? Walk the path to the first gate past it.
    uint8_t kind = K_BIGKEY;
    if (r < gates) {
      uint8_t seen = 0;
      for (uint8_t k = 1; k <= len; k++) {
        uint8_t d, gt;
        parentOf(G_LIST[k], d);
        gt = edgeGate(G_LIST[k], d);
        if (gt && seen++ == r) { kind = gt == GATE_CRACK ? K_ITEM : K_KEY; break; }
      }
    }
    setKind(best, kind);
  }

  // Loops: a few extra doors between neighbouring rooms of the same region.
  uint8_t loops = 1 + count / 8;
  for (uint8_t tries = 0; loops && tries < 60; tries++) {
    uint8_t a = rngRange(GRID_N), d = rngRange(4), b;
    if (G_DIST[a] == 0xFF || !cellNext(a, d, b) || G_DIST[b] == 0xFF || roomDoor(a, d)) continue;
    if (G_REGION[a] != G_REGION[b] || a == boss || b == boss) continue;
    connect(a, d, b);
    loops--;
  }

  info.start = start;
  info.boss = boss;
  info.count = count;
  info.locks = locks;
  info.pathLen = len;
  return true;
}

void generateDungeon(uint16_t seed, uint8_t dungeon, DungeonInfo& info) {
  rngSeed(seed);
  while (!tryGenerate(dungeon, info)) {}   // the PRNG moves on each try
}

// ---------------------------------------------------------------- room tiles

uint16_t roomSeed(uint16_t dungeonSeed, uint8_t room) {
  uint16_t s = dungeonSeed ^ (uint16_t)(room * 0x9E37u);
  return s ? s : 1;
}

// A feature tile, unless it is on the middle row or columns.
static void feature(uint8_t x, uint8_t y, uint8_t t) {
  if (x < 1 || x > ROOM_W - 2 || y < 1 || y > ROOM_H - 2) return;
  if (y == DOOR_EW_Y || x == DOOR_NS_X || x == DOOR_NS_X + 1) return;
  setTile(x, y, t);
}

// The same feature in all four quarters (mirrored).
static void feature4(uint8_t x, uint8_t y, uint8_t t) {
  feature(x, y, t);
  feature(ROOM_W - 1 - x, y, t);
  feature(x, ROOM_H - 1 - y, t);
  feature(ROOM_W - 1 - x, ROOM_H - 1 - y, t);
}

void setDoor(uint8_t d, uint8_t t) {
  if (d == D_UP || d == D_DOWN) {
    uint8_t y = d == D_UP ? 0 : ROOM_H - 1;
    setTile(DOOR_NS_X, y, t);
    setTile(DOOR_NS_X + 1, y, t);
  } else {
    setTile(d == D_LEFT ? 0 : ROOM_W - 1, DOOR_EW_Y, t);
  }
}

uint8_t buildRoom(uint16_t dungeonSeed, uint8_t i) {
  rngSeed(roomSeed(dungeonSeed, i));
  uint8_t kind = roomKind(i);
  uint8_t tpl = (kind == K_START || kind == K_BOSS) ? (uint8_t)T_HALL : (uint8_t)rngRange(T_COUNT);
  fillRoom(T_FLOOR);
  for (uint8_t x = 0; x < ROOM_W; x++) { setTile(x, 0, T_WALL); setTile(x, ROOM_H - 1, T_WALL); }
  for (uint8_t y = 0; y < ROOM_H; y++) { setTile(0, y, T_WALL); setTile(ROOM_W - 1, y, T_WALL); }
  if (tpl == T_PILLARS) {
    feature4(2 + rngRange(4), 1 + rngRange(2), T_WALL);
    if (rngRange(2)) feature4(5, 2, T_WALL);
  } else if (tpl == T_PITS) {
    // Pit pools in two opposite corners, the other two get a pillar.
    uint8_t w = 2 + rngRange(3), x0 = 1 + rngRange(2);
    for (uint8_t x = x0; x < x0 + w; x++)
      for (uint8_t y = 1; y <= 2; y++) {
        feature(x, y, T_PIT);
        feature(ROOM_W - 1 - x, ROOM_H - 1 - y, T_PIT);
      }
    feature(ROOM_W - 3, 1, T_WALL);
    feature(2, ROOM_H - 2, T_WALL);
  } else if (tpl == T_ARENA) {
    feature4(3, 2, T_WALL);
    feature4(4, 2, T_WALL);
  }
  // Doors: open, or a closed gate (T_BLOCK) until it is opened.
  for (uint8_t d = 0; d < 4; d++)
    if (roomDoor(i, d)) setDoor(d, edgeGate(i, d) ? T_BLOCK : T_FLOOR);
  return tpl;
}
