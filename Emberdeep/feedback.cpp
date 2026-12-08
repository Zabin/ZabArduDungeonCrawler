// LED, sound and screen effects for the Arduboy.
#include <Arduboy2.h>
#include <Arduboy2Beep.h>
#include "feedback.h"
#include "hero.h"

extern Arduboy2 arduboy;
static BeepPin1 beep;

static uint8_t flashFrames, shakeFrames, noiseFrames, blastFrames;
static uint8_t bannerFrames;
static uint8_t toastType, toastFrames;
static uint8_t ledFrames, ledR, ledG, ledB;
static int8_t shakeX, shakeY;
static bool inverted;

// Timer count for a pitch in Hz: BeepPin1::freq() in integer maths. freq()
// takes a float, so calling it with a value only known at run time pulls
// about 1 KB of floating-point code into the build.
static uint16_t hz(uint16_t f) { return (uint16_t)((62500UL + f / 2) / f) - 1; }

// Tunes: notes in flash, played one per fbFrame. N() is hz() at compile
// time. A note of frames 0 ends the tune; count 0 is a rest.
struct Note { uint16_t count; uint8_t frames; };
#define N(f, frames) { (uint16_t)((62500UL + (f) / 2) / (f) - 1), frames }
#define REST(frames) { 0, frames }
#define END { 0, 0 }
// Title: a slow rising call in A minor, an answer, and a held low note.
static const Note TUNE_TITLE[] PROGMEM = {
  N(440, 9), N(523, 9), N(659, 14), REST(3), N(587, 7), N(523, 7), N(494, 7),
  N(523, 12), REST(3), N(392, 7), N(440, 24), END };
static const Note TUNE_PICKUP[] PROGMEM = { N(784, 4), N(988, 4), N(1319, 9), END };
static const Note TUNE_DEATH[] PROGMEM = {
  N(440, 12), N(415, 12), N(392, 12), N(330, 30), END };
static const Note TUNE_DOOR[] PROGMEM = { N(523, 3), N(784, 3), N(1047, 6), END };
static const Note TUNE_SPIN[] PROGMEM = { N(1047, 2), N(1319, 2), N(1568, 2), N(2093, 4), END };
static const Note* tune;
static uint8_t tuneLeft;

static void playTune(const Note* t) { tune = t; tuneLeft = 0; }

// Random numbers for effects and new run seeds, separate from the map PRNG
// so effects never change a seeded run. 16-bit xorshift (7, 9, 8), as in
// dungeon.cpp; the state is never zero.
static uint16_t fxState = 0xACE1;
uint16_t fxRand() {
  fxState ^= fxState << 7;
  fxState ^= fxState >> 9;
  fxState ^= fxState << 8;
  return fxState;
}
void fxSeed(uint16_t s) { fxState ^= s; if (!fxState) fxState = 0xACE1; }

static void sound(uint16_t count, uint8_t duration) {
  if (arduboy.audio.enabled()) beep.tone(count, duration);
}

static void led(uint8_t r, uint8_t g, uint8_t b, uint8_t frames) {
  ledR = r; ledG = g; ledB = b;
  ledFrames = frames;
}

void fbBegin() { beep.begin(); }

void fbReset() {
  flashFrames = shakeFrames = noiseFrames = blastFrames = ledFrames = 0;
  bannerFrames = toastFrames = 0;
  tune = 0;
  tuneLeft = 0;
  shakeX = shakeY = 0;
  if (inverted) arduboy.invert(false);
  inverted = false;
  beep.noTone();
  arduboy.setRGBled(0, 0, 0);
}

// Explosion: LED flash, noise burst, one inverted flash frame, screen shake.
void fbBlast() {
  flashFrames = 2;
  shakeFrames = 10;
  noiseFrames = 12;
  blastFrames = 14;
  led(255, 96, 0, 8);
}

void fbHurt() {
  led(255, 0, 0, 14);
  if (shakeFrames < 4) shakeFrames = 4;
  if (!noiseFrames) sound(hz(220), 10);
}

void fbBlock() { led(0, 0, 255, 8); sound(hz(1200), 3); }
void fbPickup(uint8_t type) {
  led(0, 255, 0, 12);
  playTune(TUNE_PICKUP);
  toastType = type;
  toastFrames = TOAST_FRAMES;
}
void fbBanner(uint8_t frames) { bannerFrames = frames; }
void fbSwing() { if (!noiseFrames) sound(hz(1800), 2); }
void fbSpin() { playTune(TUNE_SPIN); }
void fbCharged() { sound(hz(1568), 4); }
void fbHit() {
  if (shakeFrames < 3) shakeFrames = 3;
  sound(hz(660), 3);
}
void fbKill() {
  led(255, 80, 0, 8);
  if (shakeFrames < 5) shakeFrames = 5;
  noiseFrames = 5;
}
void fbDoor(bool opened) {
  if (opened) { led(0, 0, 255, 10); playTune(TUNE_DOOR); }
  else sound(hz(110), 6);
}
void fbTitle() { playTune(TUNE_TITLE); }
void fbDeath() { playTune(TUNE_DEATH); }

int8_t fbShakeX() { return shakeX; }
int8_t fbShakeY() { return shakeY; }
bool fbBlastVisible() { return blastFrames; }
bool fbBannerVisible() { return bannerFrames; }
uint8_t fbToast(uint8_t& type) { type = toastType; return toastFrames; }
bool fbTunePlaying() { return tune; }

void fbFrame(bool playing) {
  beep.timer();

  // Flash frame: invert the display for a couple of frames.
  if (flashFrames) {
    flashFrames--;
    if (!inverted) { arduboy.invert(true); inverted = true; }
  } else if (inverted) {
    arduboy.invert(false);
    inverted = false;
  }

  if (shakeFrames) {
    shakeFrames--;
    shakeX = (int8_t)(fxRand() % 5) - 2;
    shakeY = (int8_t)(fxRand() % 5) - 2;
  } else {
    shakeX = shakeY = 0;
  }

  if (blastFrames) blastFrames--;
  if (bannerFrames) bannerFrames--;
  if (toastFrames) toastFrames--;

  // Tune: start the next note when the last one is over. An explosion's
  // noise burst takes the speaker; the tune keeps time silently under it.
  if (tune) {
    if (!tuneLeft) {
      tuneLeft = pgm_read_byte(&tune->frames);
      if (!tuneLeft) {
        tune = 0;
      } else {
        uint16_t c = pgm_read_word(&tune->count);
        if (c && !noiseFrames) sound(c, tuneLeft - 1);
        tune++;
      }
    }
    if (tuneLeft) tuneLeft--;
  }

  // Noise burst: a new random low pitch every frame.
  if (noiseFrames) {
    noiseFrames--;
    sound(hz(80 + (fxRand() & 511)), 2);   // 80 to 591 Hz
  }

  uint8_t r = 0, g = 0, b = 0;
  if (ledFrames) {
    ledFrames--;
    r = ledR; g = ledG; b = ledB;
  } else if (playing && heroCharged()) {
    r = 80; g = 20;   // ember glow while the spin is charged
  }
  arduboy.setRGBled(r, g, b);
}
