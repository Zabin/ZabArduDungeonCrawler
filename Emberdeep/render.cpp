// Drawing: the room on screen, entities and the HUD.
#include <Arduboy2.h>
#include "render.h"
#include "game.h"
#include "dungeon.h"
#include "feedback.h"
#include "sprites.h"
#include "logo.h"

extern Arduboy2 arduboy;
// Placeholder hero position in tiles (phase 2 replaces it with fixed-point
// movement in the game logic).
extern uint8_t heroX, heroY;

#define HUD_Y 56   // 7 rows of room, the 8th row of the screen is the HUD

static void sprite(int8_t x, int8_t y, const uint8_t* bmp) {
  arduboy.drawBitmap(x, y, bmp, 8, 8, WHITE);
}

// Entities get a black backing so they read clearly over tiles.
static void entity(int8_t x, int8_t y, const uint8_t* bmp) {
  arduboy.fillRect(x, y, 8, 8, BLACK);
  sprite(x, y, bmp);
}

// Two-frame actors: frame 2 every other 16 frames (about 4 Hz at 60 fps),
// offset by position so a group of enemies doesn't move in lockstep.
static bool altFrame(uint8_t x, uint8_t y) {
  return ((arduboy.frameCount >> 4) + x + y) & 1;
}

void printHex4(uint16_t v) {
  for (int8_t s = 12; s >= 0; s -= 4) {
    uint8_t n = (v >> s) & 0xF;
    arduboy.print((char)(n < 10 ? '0' + n : 'A' + n - 10));
  }
}

// HUD: hearts on the left, the dungeon number on the right.
static void drawHud() {
  for (uint8_t i = 0; i < game.maxHearts; i++)
    sprite(i * 8, HUD_Y, i < game.hearts ? SPR_HEART : SPR_HEART_EMPTY);
  arduboy.setCursor(104, HUD_Y + 1);
  arduboy.print('D');
  arduboy.print(game.dungeon);
}

void drawRoom() {
  int8_t ox = fbShakeX(), oy = fbShakeY();
  for (uint8_t y = 0; y < ROOM_H; y++)
    for (uint8_t x = 0; x < ROOM_W; x++) {
      uint8_t t = getTile(x, y);
      if (t == T_WALL) sprite(x * 8 + ox, y * 8 + oy, SPR_WALL);
      else if (t == T_FLOOR && ((x ^ y) & 3) == 1) sprite(x * 8 + ox, y * 8 + oy, SPR_FLOOR);
    }
  entity(heroX * 8 + ox, heroY * 8 + oy, altFrame(heroX, heroY) ? SPR_HERO_2 : SPR_HERO);
  drawHud();
}

void drawPause() {
  arduboy.setCursor(46, 4);
  arduboy.print(F("PAUSED"));
  arduboy.setCursor(16, 20);
  arduboy.print(F("DUNGEON "));
  arduboy.print(game.dungeon);
  arduboy.setCursor(16, 30);
  arduboy.print(F("SEED    "));
  printHex4(game.runSeed);
  arduboy.setCursor(0, 57);
  arduboy.print(F("A+B: QUIT RUN"));
}

// The logo, and a spark flickering over the ember: a plus and an x,
// alternating every 4 frames.
void drawLogo() {
  arduboy.drawBitmap(0, 0, LOGO, LOGO_W, LOGO_H, WHITE);
  uint8_t sx = LOGO_SPARK_X, sy = LOGO_SPARK_Y;
  if (arduboy.frameCount & 4) {
    arduboy.drawPixel(sx, sy - 1, WHITE);
    arduboy.drawPixel(sx - 1, sy, WHITE);
    arduboy.drawPixel(sx + 1, sy, WHITE);
    arduboy.drawPixel(sx, sy + 1, WHITE);
  } else {
    arduboy.drawPixel(sx - 1, sy - 1, WHITE);
    arduboy.drawPixel(sx + 1, sy - 1, WHITE);
    arduboy.drawPixel(sx - 1, sy + 1, WHITE);
    arduboy.drawPixel(sx + 1, sy + 1, WHITE);
  }
}
