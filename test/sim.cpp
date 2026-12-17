// Runs the real sketch (Emberdeep.ino) on the desktop against the Arduboy2
// mock, with scripted button presses, and saves screenshots as PGM files.
// Build and run with:  make -C test sim
#include "mock/Arduboy2.h"
#include "mock/EEPROM.h"
#include <stdio.h>
#include <vector>
#include <string>

uint8_t mockButtons, mockLed[3];
bool mockInverted;
int mockTones;
MockEEPROM EEPROM;
Arduboy2* Arduboy2::self;

long random(long lo, long hi) { return lo + rand() % (hi - lo); }
long random(long hi) { return rand() % hi; }

void Arduboy2::snprintfNum(char* buf, long v) { snprintf(buf, 12, "%ld", v); }

// Tiny 3x5 font: each glyph is 5 rows of 3 bits.
static const char* glyph(char c) {
  switch (c) {
    case '0': return "111101101101111"; case '1': return "010110010010111";
    case '2': return "111001111100111"; case '3': return "111001111001111";
    case '4': return "101101111001001"; case '5': return "111100111001111";
    case '6': return "111100111101111"; case '7': return "111001010010010";
    case '8': return "111101111101111"; case '9': return "111101111001111";
    case 'A': return "010101111101101"; case 'B': return "110101110101110";
    case 'C': return "011100100100011"; case 'D': return "110101101101110";
    case 'E': return "111100110100111"; case 'F': return "111100110100100";
    case 'G': return "011100101101011"; case 'H': return "101101111101101";
    case 'I': return "111010010010111"; case 'J': return "001001001101010";
    case 'K': return "101101110101101"; case 'L': return "100100100100111";
    case 'M': return "101111111101101"; case 'N': return "110101101101101";
    case 'O': return "010101101101010"; case 'P': return "110101110100100";
    case 'Q': return "010101101110011"; case 'R': return "110101110101101";
    case 'S': return "011100010001110"; case 'T': return "111010010010010";
    case 'U': return "101101101101111"; case 'V': return "101101101101010";
    case 'W': return "101101111111101"; case 'X': return "101101010101101";
    case 'Y': return "101101010010010"; case 'Z': return "111001010100111";
    case '>': return "100010001010100"; case '<': return "001010100010001";
    case ':': return "000010000010000"; case '+': return "000010111010000";
    case '-': return "000000111000000"; case '!': return "010010010000010";
    default:  return "000000000000000";
  }
}

void Arduboy2::print(char ch) {
  const char* g = glyph(ch);
  for (int r = 0; r < 5; r++)
    for (int c = 0; c < 3; c++)
      if (g[r * 3 + c] == '1')
        fillRect(cx + 1 * textSize + c * textSize, cy + 1 * textSize + r * textSize, textSize, textSize, WHITE);
  cx += 6 * textSize;
}

#include "../Emberdeep/Emberdeep.ino"
#include "../Emberdeep/enemies.h"
#include "../Emberdeep/boss.h"

// ---------------------------------------------------------------- harness

static int shotCount = 0;
static void screenshot(const char* name) {
  char path[128];
  snprintf(path, sizeof(path), "test/shots/%02d_%s.pgm", shotCount++, name);
  FILE* f = fopen(path, "wb");
  if (!f) { printf("cannot write %s\n", path); return; }
  fprintf(f, "P5\n128 64\n255\n");
  for (int y = 0; y < 64; y++)
    for (int x = 0; x < 128; x++) {
      uint8_t v = arduboy.pix[y][x] ? 255 : 0;
      if (mockInverted) v = 255 - v;
      fputc(v, f);
    }
  fclose(f);
  printf("  saved %s\n", path);
}

static void frame(uint8_t buttons) {
  mockButtons = buttons;
  loop();
}

static void press(uint8_t b, int hold = 1) {
  for (int i = 0; i < hold; i++) frame(b);
  frame(0);
}

#define FAIL(...) do { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); return 1; } while (0)

int main() {
  srand(1);
  Arduboy2::self = &arduboy;
  setup();
  seed = 0xBEEF;   // fixed seed so screenshots are repeatable
  if (save.magic[0] != 'E' || EEPROM.read(SAVE_ADDR + 1) != 'D') FAIL("save not created");

  int tones = mockTones;
  for (int i = 0; i < 5; i++) frame(0);
  if (mockTones == tones) FAIL("title tune did not start");
  screenshot("title");

  // Seed row: right steps the seed, B restores the last one (none yet).
  press(DOWN_BUTTON);
  press(RIGHT_BUTTON);
  if (seed != 0xBEF0) FAIL("seed +1 gave %04X", seed);
  press(LEFT_BUTTON);
  screenshot("title_seed");
  press(UP_BUTTON);

  press(A_BUTTON);              // START
  if (state != ST_INTRO) FAIL("did not start a run");
  if (save.runs != 1 || save.lastSeed != 0xBEEF) FAIL("run not counted (%d)", save.runs);
  if (runSaveDungeon() != 1) FAIL("no save point for dungeon 1");
  frame(0);
  screenshot("intro");
  press(A_BUTTON);
  if (state != ST_PLAY) FAIL("not playing after intro");
  screenshot("room");

  // Walk right: smooth movement, 1 px a frame.
  int16_t x0 = hero.x;
  for (int i = 0; i < 12; i++) frame(RIGHT_BUTTON);
  frame(0);
  if (hero.x - x0 != 12 * FP) FAIL("walked %d px in 12 frames", (hero.x - x0) / FP);
  screenshot("walked");

  // Swing: mid-swing frame.
  frame(A_BUTTON);
  for (int i = 0; i < 6; i++) frame(A_BUTTON);
  if (!hero.swing) FAIL("no swing");
  screenshot("swing");
  // Keep holding: charge, then release: spin.
  for (int i = 0; i < SWING_FRAMES + CHARGE_FULL; i++) frame(A_BUTTON);
  if (!heroCharged()) FAIL("not charged");
  if (!mockLed[0]) FAIL("no charge glow on the LED");
  screenshot("charged");
  frame(0); frame(0); frame(0); frame(0);
  if (!hero.spin) FAIL("no spin");
  screenshot("spin");
  for (int i = 0; i < 30; i++) frame(0);

  // Telegraph: put a Cinderling in line with the hero and wait for it.
  {
    enemiesClear();
    uint8_t e = enemySpawn(E_CINDER, 1, 1);
    enemies[e].x = hero.x + 30 * FP; enemies[e].y = hero.y;
    enemies[e].state = ES_WANDER; enemies[e].timer = 200;
    for (int i = 0; i < 120 && enemies[e].state != ES_TELEGRAPH; i++) frame(0);
    if (enemies[e].state != ES_TELEGRAPH) FAIL("no telegraph");
    for (int i = 0; i < 4; i++) frame(0);
    screenshot("telegraph");
    // Face away: the lunge hurts.
    for (int i = 0; i < 3; i++) frame(LEFT_BUTTON);
    for (int i = 0; i < 150 && game.hp == MAX_HEARTS * HP_HEART; i++) frame(0);
    if (game.hp != MAX_HEARTS * HP_HEART - enemyDamage(1)) FAIL("lunge did not hurt");
    frame(0); frame(0);
    screenshot("hurt");
    for (int i = 0; i < 80; i++) frame(0);
  }

  // Walk out of the start room through its first door.
  {
    uint8_t start = game.room, d = 0;
    while (!roomDoor(start, d)) d++;
    enemiesClear();
    hero.x = (DOOR_NS_X * 8 + 5) * FP; hero.y = (DOOR_EW_Y * 8 + 1) * FP;
    hero.iframes = 0; hero.kbx = hero.kby = 0;
    static const uint8_t BTN[4] = { UP_BUTTON, RIGHT_BUTTON, DOWN_BUTTON, LEFT_BUTTON };
    for (int i = 0; i < 90 && game.room == start; i++) frame(BTN[d]);
    if (game.room != roomNext(start, d)) FAIL("did not walk through door %d", d);
    frame(0);
    screenshot("next_room");
    game.hp = MAX_HEARTS * HP_HEART;
    // A room with a closed gate, entered in front of it.
    for (uint8_t i = 0; i < GRID_N; i++)
      for (uint8_t g = 0; g < 4; g++)
        if (roomKind(i) && roomDoor(i, g) && edgeGate(i, g) == GATE_LOCK && roomKind(i) != K_START) {
          roomFlags[i] |= RF_CLEARED;
          gameEnterRoom(i, g);
          frame(0);
          screenshot("gate_lock");
          i = GRID_N - 1; break;
        }
    // The key room, cleared: the key waits in the middle.
    for (uint8_t i = 0; i < GRID_N; i++)
      if (roomKind(i) == K_KEY) {
        roomFlags[i] |= RF_CLEARED;
        uint8_t g = 0;
        while (!roomDoor(i, g)) g++;
        gameEnterRoom(i, g);
        frame(0);
        screenshot("key_room");
        for (int f = 0; f < 120 && !game.keys; f++) frame(g == D_UP ? DOWN_BUTTON : g == D_DOWN ? UP_BUTTON : g == D_LEFT ? RIGHT_BUTTON : LEFT_BUTTON);
        if (!game.keys) FAIL("could not pick up the key");
        screenshot("key_taken");
        break;
      }
  }

  // Phase 4: each new enemy telegraphing (and attacking), in a cleared room.
  {
    static const uint8_t TYPES[4] = { E_FLICKER, E_WING, E_CLINKER, E_MAW };
    static const char* NAMES[4] = { "flicker", "wing", "clinker", "maw" };
    for (int t = 0; t < 4; t++) {
      enemiesClear();
      hero.x = (6 * 8 + 1) * FP; hero.y = (DOOR_EW_Y * 8 + 1) * FP; hero.iframes = 0; hero.dir = D_RIGHT;
      game.hp = MAX_HEARTS * HP_HEART;
      uint8_t e = enemySpawn(TYPES[t], 9, DOOR_EW_Y);
      enemies[e].state = ES_TELEGRAPH; enemies[e].timer = 12; enemies[e].dir = D_LEFT;
      frame(0); frame(0);
      screenshot((std::string(NAMES[t]) + "_telegraph").c_str());
      for (int i = 0; i < 14; i++) frame(0);
      screenshot((std::string(NAMES[t]) + "_attack").c_str());
      if (TYPES[t] == E_CLINKER) {
        for (int i = 0; i < 12; i++) frame(0);
        if (enemies[e].state != ES_REST) FAIL("Clinker not stunned");
        screenshot("clinker_stunned");
      }
    }
    enemiesClear();
    game.hp = MAX_HEARTS * HP_HEART;
  }

  // Phase 6: the Kiln Warden, each telegraph and attack, the stagger.
  {
    enemiesClear();
    game.hp = MAX_HEARTS * HP_HEART;
    hero.x = (2 * 8 + 1) * FP; hero.y = (DOOR_EW_Y * 8 + 1) * FP; hero.iframes = 0; hero.dir = D_RIGHT;
    static const uint8_t ATTACKS[3] = { BS_CHARGE, BS_FAN, BS_SLAM };
    static const char* NAMES[3] = { "charge", "fan", "slam" };
    for (int a = 0; a < 3; a++) {
      bossSpawn();
      boss.state = BS_TELE; boss.attack = ATTACKS[a]; boss.timer = 20; boss.chain = 1;
      frame(0); frame(0);
      screenshot((std::string("warden_tele_") + NAMES[a]).c_str());
      for (int i = 0; i < 24; i++) frame(0);
      screenshot((std::string("warden_") + NAMES[a]).c_str());
      game.hp = MAX_HEARTS * HP_HEART; hero.iframes = 0;
      hero.x = (2 * 8 + 1) * FP; hero.y = (DOOR_EW_Y * 8 + 1) * FP;
    }
    bossSpawn();
    boss.state = BS_STAGGER; boss.timer = 200; boss.hp = boss.maxHp / 2;
    frame(0);
    screenshot("warden_stagger");
    // The boss room proper: its door shuts behind the hero.
    uint8_t back = game.room, br = 0, d = 0;
    while (br < GRID_N && roomKind(br) != K_BOSS) br++;
    if (br < GRID_N) {
      while (!roomDoor(br, d)) d++;
      gameEnterRoom(br, d);
      frame(0);
      screenshot("warden_door_shut");
      gameEnterRoom(back, NONE);
    }
    bossClear();
    enemiesClear();
  }

  // Phase 5: a bomb, its blast; the stairs, the level-up screen.
  {
    enemiesClear();
    game.item = 1; game.bombs = 5; game.keys = 1;
    hero.x = (5 * 8 + 1) * FP; hero.y = (DOOR_EW_Y * 8 + 1) * FP; hero.iframes = 0;
    frame(B_BUTTON); frame(B_BUTTON); frame(0);
    if (!game.bombFuse || game.bombs != 4) FAIL("B tap did not drop a bomb");
    for (int i = 0; i < 30; i++) frame(RIGHT_BUTTON);
    screenshot("bomb");
    for (int i = 0; i < BOMB_FUSE - 30; i++) frame(0);
    screenshot("blast");
    game.hp = MAX_HEARTS * HP_HEART;
    uint8_t d0 = game.dungeon;
    pickupDrop(P_EXIT, hero.x >> 4, hero.y >> 4);
    frame(0); frame(0);
    if (state != ST_LEVEL || game.dungeon != d0 + 1 || !game.points) FAIL("stairs: state %d points %d", state, game.points);
    screenshot("level_up");
    press(DOWN_BUTTON);
    while (game.points) press(A_BUTTON);
    if (game.stat[S_DEX] < 1) FAIL("A did not raise Dexterity");
    screenshot("level_spent");
    // B asks first: A goes back, B twice goes on.
    press(B_BUTTON);
    if (state != ST_LEVEL) FAIL("one B left the level screen");
    screenshot("level_confirm");
    { uint8_t d = game.dungeon; game.dungeon = 255; frame(0); screenshot("level_confirm_255"); game.dungeon = d; }
    press(A_BUTTON);
    press(B_BUTTON);
    if (state != ST_LEVEL) FAIL("B after going back left the level screen");
    press(B_BUTTON);
    if (state != ST_INTRO) FAIL("B twice did not go on to the next dungeon");
    press(A_BUTTON);
    frame(0);
    screenshot("hud");
    for (int q = 1; q < HP_HEART; q++) {   // the HUD draws missing quarters as wedges
      game.hp = 2 * HP_HEART + q;
      frame(0);
      char name[16];
      snprintf(name, sizeof name, "hud_quarter%d", q);
      screenshot(name);
    }
    game.hp = gameFullHp();
  }

  // Hold B to pause (with the map), release to resume: no bomb.
  uint8_t bombs0 = game.bombs;
  if (!bombs0) FAIL("no bombs for the pause test");
  for (int i = 0; i < HOLD_PAUSE + 2; i++) frame(B_BUTTON);
  if (state != ST_PAUSE) FAIL("hold B did not pause");
  screenshot("pause");
  frame(0);
  if (state != ST_PLAY) FAIL("release B did not resume");
  for (int i = 0; i < 3; i++) frame(0);
  if (game.bombs != bombs0 || game.bombFuse) FAIL("pausing dropped a bomb");

  // Switch off and on: the title offers CONTINUE, which is not a new run;
  // it comes back with the same seed and full hearts.
  uint16_t runSeed = game.runSeed; uint8_t runDungeon = game.dungeon;
  game.hp = 1;
  state = ST_TITLE; menu = 0;
  frame(0);
  screenshot("continue");
  // Players: player 2 has its own save (no run, no CONTINUE); back on
  // player 1 the suspended run is still there. The choice is remembered.
  press(RIGHT_BUTTON);   // the START/CONTINUE row: left/right picks the player
  if (saveSlot != 1 || save.runs || runSaveDungeon() || EEPROM.read(SLOT_ADDR) != 1)
    FAIL("player 2 (slot %d, runs %d, run %d)", saveSlot, save.runs, runSaveDungeon());
  if (EEPROM.read(SAVE_ADDR + SLOT_SIZE) != 'E') FAIL("player 2 save not created");
  screenshot("title_player2");
  saveLoad();
  if (saveSlot != 1) FAIL("player choice not remembered");
  press(LEFT_BUTTON);
  press(LEFT_BUTTON);
  if (saveSlot != 2) FAIL("left from player 1 gave slot %d", saveSlot);
  press(RIGHT_BUTTON);
  if (saveSlot != 0 || save.runs != 1 || runSaveDungeon() != runDungeon) FAIL("back to player 1 lost the save");
  press(A_BUTTON);
  if (state != ST_INTRO || save.runs != 1) FAIL("CONTINUE (state %d, runs %d)", state, save.runs);
  if (game.stat[S_DEX] < 1 || game.bombs != 4 || !game.item) FAIL("CONTINUE lost the stats or bombs");
  if (game.runSeed != runSeed || game.dungeon != runDungeon || game.hp != gameFullHp())
    FAIL("CONTINUE: seed %04x of %04x, dungeon %d of %d, hp %d", game.runSeed, runSeed, game.dungeon, runDungeon, game.hp);
  press(A_BUTTON);

  // Quit from the pause screen: the save point goes, the title waits for
  // all buttons to be released before it takes input.
  for (int i = 0; i < HOLD_PAUSE + 2; i++) frame(B_BUTTON);
  for (int i = 0; i < 5; i++) frame(A_BUTTON | B_BUTTON);
  if (state != ST_TITLE || runSaveDungeon()) FAIL("quit (state %d, save %d)", state, runSaveDungeon());
  frame(A_BUTTON);
  if (state != ST_TITLE) FAIL("held A from the quit started a run");
  frame(0);
  press(A_BUTTON);
  if (state != ST_INTRO || save.runs != 2) FAIL("START after quit (runs %d)", save.runs);
  // Death: lose every heart, then A goes to the title with no save point.
  press(A_BUTTON);
  if (state != ST_PLAY) FAIL("not playing for the death test");
  for (int i = 0; i < 2000 && state == ST_PLAY; i++) {
    if (!hero.iframes) {
      uint8_t e = enemySpawn(E_CINDER, 1, 1);
      if (e != NONE) { enemies[e].x = hero.x; enemies[e].y = hero.y; enemies[e].state = ES_REST; enemies[e].timer = 255; }
    }
    frame(0);
  }
  if (state != ST_DEAD) FAIL("could not die");
  if (runSaveDungeon()) FAIL("death kept the save point");
  for (int i = 0; i < 5; i++) frame(0);
  screenshot("dead");
  for (int i = 0; i < 30; i++) frame(0);
  press(B_BUTTON);
  if (state != ST_INTRO || save.runs != 3) FAIL("B on the death screen did not retry (runs %d)", save.runs);
  printf("runs %d, last seed %04X, best D%d\n", save.runs, save.lastSeed, save.best);
  printf("SIM PASSED\n");
  return 0;
}
