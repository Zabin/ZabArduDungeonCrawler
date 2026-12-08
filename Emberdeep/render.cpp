// Drawing: the room on screen, entities and the HUD.
#include <Arduboy2.h>
#include "render.h"
#include "game.h"
#include "dungeon.h"
#include "hero.h"
#include "enemies.h"
#include "feedback.h"
#include "sprites.h"
#include "logo.h"

extern Arduboy2 arduboy;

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
// offset by index so a group of enemies doesn't move in lockstep.
static bool altFrame(uint8_t a, uint8_t b) {
  return ((arduboy.frameCount >> 4) + a + b) & 1;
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

static const uint8_t* blade(uint8_t kind) {
  if (kind == 4) return SPR_BLADE_DL;
  if (kind == 5) return SPR_BLADE_DR;
  return (const uint8_t*)pgm_read_ptr(&BLADE_SPRITES[kind]);
}

static void drawHero(int8_t ox, int8_t oy) {
  int16_t bx, by;
  uint8_t kind;
  bool charged = heroCharged();
  // The blade blinks once the spin is charged.
  if (heroBlade(bx, by, kind) && !(charged && (arduboy.frameCount & 4)))
    sprite(bx + ox, by + oy, blade(kind));
  if (hero.iframes & 4) return;   // flicker while invulnerable
  bool f2 = (hero.walk >> 3) & 1;
  const uint8_t* bmp = (const uint8_t*)pgm_read_ptr(f2 ? &HERO_SPRITES_2[hero.dir] : &HERO_SPRITES[hero.dir]);
  entity((hero.x >> 4) - 1 + ox, (hero.y >> 4) - 1 + oy, bmp);
}

static void drawEnemies(int8_t ox, int8_t oy) {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || (e.iframes & 2)) continue;
    int8_t x = (e.x >> 4) - 1 + ox, y = (e.y >> 4) - 1 + oy;
    const uint8_t* bmp = altFrame(i, e.state) ? SPR_CINDER_2 : SPR_CINDER;
    if (e.state == ES_TELEGRAPH) {
      // Telegraph: it shakes and flashes inverted before it lunges.
      x += (e.timer & 2) ? 1 : -1;
      if (e.timer & 4) {
        arduboy.fillRect(x, y, 8, 8, WHITE);
        arduboy.drawBitmap(x, y, bmp, 8, 8, BLACK);
        continue;
      }
    }
    entity(x, y, bmp);
  }
}

static void drawPickups(int8_t ox, int8_t oy) {
  for (uint8_t i = 0; i < MAX_PICKUPS; i++) {
    const Pickup& p = pickups[i];
    if (!p.type) continue;
    if (p.life < 30 && (arduboy.frameCount & 4)) continue;   // about to go
    entity(p.x + ox, p.y + oy, SPR_HEART);
  }
}

void drawRoom() {
  int8_t ox = fbShakeX(), oy = fbShakeY();
  for (uint8_t y = 0; y < ROOM_H; y++)
    for (uint8_t x = 0; x < ROOM_W; x++) {
      uint8_t t = getTile(x, y);
      if (t == T_WALL) sprite(x * 8 + ox, y * 8 + oy, SPR_WALL);
      else if (t == T_FLOOR && ((x ^ y) & 3) == 1) sprite(x * 8 + ox, y * 8 + oy, SPR_FLOOR);
    }
  drawPickups(ox, oy);
  drawEnemies(ox, oy);
  drawHero(ox, oy);
  arduboy.fillRect(0, HUD_Y, WIDTH, 8, BLACK);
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

void drawDead() {
  arduboy.setTextSize(2);
  arduboy.setCursor(16, 4);
  arduboy.print(F("YOU FELL"));
  arduboy.setTextSize(1);
  arduboy.setCursor(16, 26);
  arduboy.print(F("DUNGEON "));
  arduboy.print(game.dungeon);
  arduboy.setCursor(16, 35);
  arduboy.print(F("SEED    "));
  printHex4(game.runSeed);

  arduboy.setCursor(0, 57);
  arduboy.print(F("A:TITLE  B:RETRY"));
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
