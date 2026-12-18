// Drawing: the room on screen, entities and the HUD.
#include "text.h"
#include "render.h"
#include "game.h"
#include "dungeon.h"
#include "hero.h"
#include "enemies.h"
#include "boss.h"
#include "feedback.h"
#include "sprites.h"
#include "logo.h"



#define HUD_Y 56   // 7 rows of room, the 8th row of the screen is the HUD

// A circle outline (the shock rings): one octant by the midpoint rule,
// mirrored eight ways from a single drawPixel call. Arduboy2's drawCircle
// does the same with drawPixel inlined eight times (400 bytes).
static void ring(int16_t x0, int16_t y0, int8_t r) {
  int8_t x = 0, y = r;
  int16_t f = 1 - r;
  for (;;) {
    for (uint8_t k = 0; k < 8; k++) {
      int8_t a = k & 4 ? y : x, b = k & 4 ? x : y;
      arduboy.drawPixel(x0 + (k & 1 ? -a : a), y0 + (k & 2 ? -b : b), WHITE);
    }
    if (x >= y) break;
    if (f >= 0) { y--; f -= 2 * y; }
    x++;
    f += 2 * x + 1;
  }
}

// A rectangle outline from four fills (Arduboy2's drawRect brings in its
// own horizontal line routine).
static void box(int16_t x, int16_t y, uint8_t w, uint8_t h) {
  arduboy.fillRect(x, y, w, 1, WHITE);
  arduboy.fillRect(x, y + h - 1, w, 1, WHITE);
  arduboy.fillRect(x, y, 1, h, WHITE);
  arduboy.fillRect(x + w - 1, y, 1, h, WHITE);
}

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

// HUD: hearts on the left (as a count above 4); keys, bombs, the big
// key; the dungeon number on the right.
static void drawHud() {
  // Second Wind ready: a heart with rays first, the hearts after it.
  uint8_t hx = 0;
  if (hasSkill(SK_WIND) && !game.windUsed) { sprite(0, HUD_Y, SPR_WIND); hx = 8; }
  if (game.maxHearts <= 4) {
    // A full heart; an empty one is an outline; a part heart shows only
    // the wedges it still has (quarters, clockwise from top left), with
    // nothing where the lost ones were.
    for (uint8_t i = 0; i < game.maxHearts; i++) {
      int16_t q = (int16_t)game.hp - i * HP_HEART;
      uint8_t x = hx + i * 8;
      if (q >= HP_HEART) { sprite(x, HUD_Y, SPR_HEART); continue; }
      if (q <= 0) { sprite(x, HUD_Y, SPR_HEART_EMPTY); continue; }
      for (int16_t k = 0; k < q; k++)
        sprite(x, HUD_Y, (const uint8_t*)pgm_read_ptr(&HEART_QUARTERS[k]));
    }
  } else {
    sprite(hx, HUD_Y, SPR_HEART);
    arduboy.setCursor(hx + 9, HUD_Y + 1);
    arduboy.print((game.hp + HP_HEART - 1) / HP_HEART);   // hearts, rounded up
    arduboy.print('/');
    arduboy.print(game.maxHearts);
  }
  uint8_t x = 52;
  if (game.keys) {
    sprite(x, HUD_Y, SPR_KEY);
    arduboy.setCursor(x + 7, HUD_Y + 1);
    arduboy.print(game.keys);
    x += 16;
  }
  if (game.item) {
    sprite(x, HUD_Y, SPR_BOMB);
    arduboy.setCursor(x + 7, HUD_Y + 1);
    arduboy.print(game.bombs);
    x += 16;
  }
  if (game.bigKey) sprite(x, HUD_Y, SPR_BIGKEY);
  if (bossAlive()) {
    // The Warden's health bar instead of the dungeon number.
    box(96, HUD_Y + 2, 32, 5);
    uint16_t h = boss.hp, m = boss.maxHp;   // up to 3900: halve both so h x 30 fits
    while (m > 2000) { h >>= 1; m >>= 1; }
    arduboy.fillRect(97, HUD_Y + 3, h * 30 / m, 3, WHITE);
    return;
  }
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
  // Quake: the spin throws out a shock ring to the edge of its reach.
  if (hero.spin && hasSkill(SK_QUAKE))
    ring((hero.x >> 4) + HERO_W / 2 + ox, (hero.y >> 4) + HERO_W / 2 + oy, heroSpinR() - (hero.spin >> 1));
  if (hero.iframes & 4) return;   // flicker while invulnerable
  bool f2 = (hero.walk >> 3) & 1;
  const uint8_t* bmp = (const uint8_t*)pgm_read_ptr(f2 ? &HERO_SPRITES_2[hero.dir] : &HERO_SPRITES[hero.dir]);
  entity((hero.x >> 4) - 1 + ox, (hero.y >> 4) - 1 + oy, bmp);
}

static void drawEnemies(int8_t ox, int8_t oy) {
  for (uint8_t i = 0; i < MAX_ENEMIES; i++) {
    const Enemy& e = enemies[i];
    if (!e.type || (e.iframes & 4)) continue;   // flicker after a hit
    int8_t x = (e.x >> 4) - 1 + ox, y = (e.y >> 4) - 1 + oy;
    // Emberwings flap twice as fast.
    bool f2 = e.type == E_WING ? (arduboy.frameCount >> 3) & 1 : altFrame(i, e.state);
    const uint8_t* bmp = (const uint8_t*)pgm_read_ptr(f2 ? &ENEMY_SPRITES_2[e.type - 1] : &ENEMY_SPRITES[e.type - 1]);
    if (e.state == ES_TELEGRAPH) {
      // Telegraph: a "!" over it and a slow rocking (4 px a second), so
      // it reads as a warning and not as a glitch. An Ashmaw opens up.
      x += (e.timer & 8) ? 1 : 0;
      sprite(x, y - 7, SPR_ALERT);
      if (e.type == E_MAW) bmp = SPR_MAW_2;
    }
    if (e.type == E_CLINKER) {
      if (e.state == ES_REST) bmp = SPR_CLINKER_OUT;
      else if (e.state == ES_LUNGE) ring(x + 4, y + 4, 11 - e.timer / 2);   // the slam's shock ring
    }
    entity(x, y, bmp);
    if (e.type == E_CLINKER && e.state != ES_REST) {
      // Armour: a bar on the side it faces.
      bool h = !(e.dir & 1);   // up or down
      arduboy.fillRect(x + (e.dir == D_LEFT ? -1 : e.dir == D_RIGHT ? 8 : 0),
                       y + (e.dir == D_UP ? -1 : e.dir == D_DOWN ? 8 : 0), h ? 8 : 1, h ? 1 : 8, WHITE);
    }
  }
  if (bossAlive() && !(boss.iframes & 4)) {
    int8_t x = (boss.x >> 4) - 2 + ox, y = (boss.y >> 4) - 2 + oy;
    if (boss.state == BS_TELE) {
      // Which attack comes: rocking (charge), flashing (fan), hopping (slam).
      sprite(x + 4, y - 8, SPR_ALERT);
      if (boss.attack == BS_CHARGE) x += (boss.timer & 4) ? 1 : -1;
      else if (boss.attack == BS_SLAM) y -= (boss.timer & 8) ? 2 : 0;
    }
    if (boss.state == BS_SLAM) ring(x + 8, y + 8, BOSS_SLAM_R - boss.timer);
    arduboy.fillRect(x, y, 16, 16, BLACK);
    bool flash = boss.state == BS_TELE && boss.attack == BS_FAN && (boss.timer & 4);
    arduboy.drawBitmap(x, y, boss.state == BS_STAGGER ? SPR_WARDEN_DAZED : SPR_WARDEN, 16, 16, flash ? BLACK : WHITE);
    if (flash) box(x, y, 16, 16);
  }
  for (uint8_t i = 0; i < MAX_SHOTS; i++) {
    const Shot& s = shots[i];
    if (s.life) sprite((s.x >> 4) + ox, (s.y >> 4) + oy, SPR_SHOT);
  }
}

static void drawPickups(int8_t ox, int8_t oy) {
  for (uint8_t i = 0; i < MAX_PICKUPS; i++) {
    const Pickup& p = pickups[i];
    if (!p.type) continue;
    if (p.type == P_HEART && p.life < 30 && (arduboy.frameCount & 4)) continue;   // about to go
    entity(p.x + ox, p.y + oy, (const uint8_t*)pgm_read_ptr(&PICKUP_SPRITES[p.type - 1]));
  }
}

void drawRoom() {
  int8_t ox = fbShakeX(), oy = fbShakeY();
  for (uint8_t y = 0; y < ROOM_H; y++)
    for (uint8_t x = 0; x < ROOM_W; x++) {
      uint8_t t = getTile(x, y);
      int8_t sx = x * 8 + ox, sy = y * 8 + oy;
      const uint8_t* bmp = t == T_WALL ? SPR_WALL : SPR_PIT;
      if (t == T_BLOCK) {
        // A closed gate: which one depends on the room edge it is on.
        uint8_t d = x == 0 ? D_LEFT : x == ROOM_W - 1 ? D_RIGHT : y == 0 ? D_UP : D_DOWN;
        // No gate on that edge: the boss room's door, shut during the fight.
        uint8_t g = edgeGate(game.room, d);
        bmp = (const uint8_t*)pgm_read_ptr(&GATE_SPRITES[(g ? g : GATE_BOSS) - 1]);
      } else if (t == T_FLOOR) {
        // A mark on about one floor tile in four, placed by a hash of the
        // tile and the room (not the map PRNG); the theme changes with
        // each dungeon.
        uint8_t h = (uint8_t)((x + y * 16) * 167 + game.room * 59);
        h ^= h >> 3;
        h *= 29;
        h ^= h >> 4;
        if (h & 3) continue;
        bmp = FLOOR_MARKS + ((((game.dungeon - 1) & 3) * 2 + ((h >> 2) & 1)) << 3);
      }
      sprite(sx, sy, bmp);
    }
  drawPickups(ox, oy);
  // The bomb blinks faster as the fuse runs down; then the blast ring.
  if (game.bombFuse && ((game.bombFuse > 30) || (game.bombFuse & 4)))
    entity(game.bombX + ox, game.bombY + oy, SPR_BOMB);
  if (game.blast) ring(game.bombX + 4 + ox, game.bombY + 4 + oy, BOMB_R + 1 - game.blast / 2);
  drawEnemies(ox, oy);
  drawHero(ox, oy);
  arduboy.fillRect(0, HUD_Y, WIDTH, 8, BLACK);
  drawHud();
}

// The dungeon map: visited rooms as boxes joined at their doors, the
// current room blinking. Unvisited rooms behind a door show as a dot.
static void drawMap(uint8_t mx, uint8_t my) {
  for (uint8_t i = 0; i < GRID_N; i++) {
    uint8_t x = mx + (i & 7) * 6, y = my + (i >> 3) * 5;
    if (!(roomFlags[i] & RF_VISITED)) continue;
    if (i == game.room && (arduboy.frameCount & 16)) arduboy.fillRect(x, y, 5, 4, WHITE);
    else box(x, y, 5, 4);
    if (roomKind(i) == K_BOSS) arduboy.drawPixel(x + 2, y + 1, WHITE);
    for (uint8_t d = 0; d < 4; d++) {
      if (!roomDoor(i, d)) continue;
      uint8_t n = roomNext(i, d);
      if (d == D_RIGHT) arduboy.drawPixel(x + 5, y + 2, WHITE);
      else if (d == D_DOWN) arduboy.drawPixel(x + 2, y + 4, WHITE);
      if (!(roomFlags[n] & RF_VISITED))
        arduboy.drawPixel(mx + (n & 7) * 6 + 2, my + (n >> 3) * 5 + 1, WHITE);
    }
  }
}

// The dungeon number and the run's seed, on two lines.
static void runInfo(uint8_t x, uint8_t y) {
  arduboy.printAt(x, y, F("DUNGEON "));
  arduboy.print(game.dungeon);
  arduboy.printAt(x, y + 10, F("SEED    "));
  printHex4(game.runSeed);
}

void drawPause() {
  arduboy.printAt(4, 4, F("PAUSED"));
  runInfo(4, 20);
  drawMap(80, 12);
  hint(0, HINT_AB, F("QUIT RUN"));
}

// A button hint on the bottom row: the Arduboy's two buttons with the one
// to press filled, then what it does.
void hint(uint8_t x, uint8_t icon, const __FlashStringHelper* text) {
  sprite(x, 56, icon == HINT_A ? SPR_BTN_A : icon == HINT_B ? SPR_BTN_B : SPR_BTN_AB);
  arduboy.setCursor(x + 10, 57);
  arduboy.print(text);
}

// Level-up screen: points to spend and the four stats, cursor on `row`.
static const char STAT_NAMES[] PROGMEM = "STRENGTH DEXTERITYVITALITY GUARD    ";

// Skill names and what they do, in Skill order, each ending in a 0.
static const char SKILL_TEXT[] PROGMEM =
  "SUNDER\0HITS PIERCE ARMOUR\0" "QUAKE\0A WIDER SPIN\0"
  "BARGE\0DASHES KNOCK BACK\0" "SHOCKWAVE\0SPINS SHOOT SPARKS\0"
  "DASH\0TAP TWICE TO DASH\0" "QUICKSTEP\0RUN WHILE CHARGING\0"
  "WHIRL\0MOVE WHILE SPINNING\0" "FLURRY\0SWING AGAIN SOONER\0"
  "HEARTY\0MORE HEARTS DROP\0" "LAST STAND\0LAST HEART HITS HARD\0"
  "SECOND WIND\0SURVIVE A FATAL HIT\0" "FEAST\0HEARTS HEAL DOUBLE\0"
  "REFLECT\0BLOCKS RETURN SPARKS\0" "SPARK WARD\0CHARGE BLOCKS SPARKS\0"
  "STEADFAST\0NO KNOCKBACK\0" "BASTION\0SHIELD GUARDS SIDES\0";

static const __FlashStringHelper* skillText(uint8_t n) {   // n = 2 x skill (+1: what it does)
  const char* p = SKILL_TEXT;
  while (n--) while (pgm_read_byte(p++)) {}
  return (const __FlashStringHelper*)p;
}

void drawLevel(uint8_t row, bool confirm) {
  arduboy.printAt(4, 0, F("LEVEL UP   POINTS "));
  arduboy.print(game.points);
  for (uint8_t i = 0; i < S_COUNT; i++) {
    uint8_t y = 9 + i * 8;
    arduboy.setCursor(4, y);
    arduboy.print(i == row ? '>' : ' ');
    for (uint8_t c = 0; c < 9; c++) arduboy.print((char)pgm_read_byte(&STAT_NAMES[i * 9 + c]));
    arduboy.setCursor(88, y);
    arduboy.print(game.stat[i]);
    arduboy.setCursor(104, y);   // a star for each skill unlocked
    for (uint8_t t = 0; t < SKILL_TIERS; t++) if (hasSkill(i * SKILL_TIERS + t)) arduboy.print('*');
  }
  // The selected stat's next skill, at how many points, and what it does.
  uint8_t t = 0;
  while (t < SKILL_TIERS && hasSkill(row * SKILL_TIERS + t)) t++;
  if (t < SKILL_TIERS) {
    uint8_t k = row * SKILL_TIERS + t;
    arduboy.printAt(4, 41, skillText(2 * k));
    arduboy.print(F(" AT "));
    arduboy.print(skillAt(t));
    arduboy.printAt(4, 49, skillText(2 * k + 1));
  } else {
    arduboy.printAt(4, 41, game.stat[row] >= STAT_MAX ? F("MAXED OUT") : F("ALL SKILLS LEARNT"));
  }
  if (confirm) {   // a pop-up over the stats
    arduboy.fillRect(4, 14, 120, 20, BLACK);   // wide enough for "ENTER DUNGEON 255?"
    box(4, 14, 120, 20);
    arduboy.printAt(10, 21, F("ENTER DUNGEON "));
    arduboy.print(game.dungeon);
    arduboy.print('?');
  }
  // After a first B: A goes back, B again enters.
  hint(0, HINT_A, confirm ? F("BACK") : F("RAISE"));
  hint(50, HINT_B, confirm ? F("ENTER D") : F("DUNGEON "));
  arduboy.print(game.dungeon);
}

void drawDead() {
  arduboy.setTextSize(2);
  arduboy.printAt(16, 4, F("YOU FELL"));
  arduboy.setTextSize(1);
  runInfo(16, 26);

  hint(0, HINT_A, F("TITLE"));
  hint(64, HINT_B, F("RETRY"));
}

// The logo, and a spark flickering over the ember: a plus and an x,
// alternating every 4 frames.
void drawLogo() {
  arduboy.drawBitmap(0, 0, LOGO, LOGO_W, LOGO_H, WHITE);
  static const uint8_t SPARK[] PROGMEM = { 2, 5, 2,  5, 0, 5 };   // 3x3 columns: plus, x
  arduboy.drawBitmap(LOGO_SPARK_X - 1, LOGO_SPARK_Y - 1,
                     SPARK + (arduboy.frameCount & 4 ? 0 : 3), 3, 3, WHITE);
}
