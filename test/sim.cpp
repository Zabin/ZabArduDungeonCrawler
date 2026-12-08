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

// ---------------------------------------------------------------- harness

static int shots = 0;
static void screenshot(const char* name) {
  char path[128];
  snprintf(path, sizeof(path), "test/shots/%02d_%s.pgm", shots++, name);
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

  // Walk: right moves one tile; a pillar blocks.
  uint8_t x0 = heroX;
  press(RIGHT_BUTTON);
  if (heroX != x0 + 1) FAIL("did not move right");
  for (int i = 0; i < 40; i++) frame(UP_BUTTON);   // held: repeats, stops at the wall
  frame(0);
  if (heroY != 1) FAIL("held UP ended at y %d", heroY);
  screenshot("walked");

  // Hold B to pause, release to resume.
  for (int i = 0; i < HOLD_PAUSE + 2; i++) frame(B_BUTTON);
  if (state != ST_PAUSE) FAIL("hold B did not pause");
  screenshot("pause");
  frame(0);
  if (state != ST_PLAY) FAIL("release B did not resume");

  // Switch off and on: the title offers CONTINUE, which is not a new run.
  state = ST_TITLE; menu = 0;
  frame(0);
  screenshot("continue");
  press(A_BUTTON);
  if (state != ST_INTRO || save.runs != 1) FAIL("CONTINUE (state %d, runs %d)", state, save.runs);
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
  printf("runs %d, last seed %04X, best D%d\n", save.runs, save.lastSeed, save.best);
  printf("SIM PASSED\n");
  return 0;
}
