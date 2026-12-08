#include "dungeon.h"
#include <string.h>

const int8_t DX[4] = { 0, 1, 0, -1 };
const int8_t DY[4] = { -1, 0, 1, 0 };

uint8_t roomData[(ROOM_TILES + 3) / 4];
uint8_t scratch[ROOM_TILES];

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

bool boxBlocked(int16_t px, int16_t py, uint8_t w, uint8_t h) {
  if (px < 0 || py < 0 || px + w > ROOM_PX_W || py + h > ROOM_PX_H) return true;
  uint8_t x0 = px >> 3, x1 = (px + w - 1) >> 3;
  uint8_t y0 = py >> 3, y1 = (py + h - 1) >> 3;
  for (uint8_t ty = y0; ty <= y1; ty++)
    for (uint8_t tx = x0; tx <= x1; tx++)
      if (getTile(tx, ty) != T_FLOOR) return true;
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
