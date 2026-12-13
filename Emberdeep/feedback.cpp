// LED, sound and screen effects for the Arduboy.
#include "text.h"
#include <Arduboy2Beep.h>
#include "feedback.h"
#include "hero.h"
#include "game.h"
#include "enemies.h"


static BeepPin1 beep;    // speaker pin 1: effects and jingles
static BeepPin2 beep2;   // speaker pin 2: effects (mostly the low ones)

static uint8_t flashFrames, shakeFrames, blastFrames;
static uint8_t bannerFrames;
static uint8_t toastType, toastFrames;
static uint8_t ledFrames, ledR, ledG, ledB;
static int8_t shakeX, shakeY;
static bool inverted;

// ---------------------------------------------------------------- jingles
//
// Short tunes on pin 1, whose timer counts at 1 MHz: a pitch's count is
// 1 000 000 / Hz - 1. PITCH holds the counts for E2 (82 Hz, nE2) up to
// A#4 (nAs4), a semitone apart; each jingle's first byte shifts them
// right, n octaves up.
static const uint16_t PITCH[31] PROGMEM = {
  12134, 11453, 10810, 10203, 9630, 9090, 8580, 8098, 7644, 7214, 6809,
  6427, 6066, 5726, 5404, 5101, 4815, 4544, 4289, 4049, 3821, 3607, 3404,
  3213, 3033, 2862, 2702, 2550, 2407, 2272, 2144 };
enum : uint8_t {
  nE2 = 1, nF2, nFs2, nG2, nGs2, nA2, nAs2, nB2, nC3, nCs3, nD3, nDs3, nE3, nF3, nFs3, nG3,
  nGs3, nA3, nAs3, nB3, nC4, nCs4, nD4, nDs4, nE4, nF4, nFs4, nG4, nGs4, nA4, nAs4 };
// One byte a note, as in old trackers: length (index into LEN) in the top
// 3 bits, pitch (0 = rest) in the low 5. A note sounds for all but its
// last frame, so repeated notes stay apart.
static const uint8_t LEN[8] PROGMEM = { 3, 6, 9, 12, 18, 24, 36, 48 };
#define NT(p, l) (uint8_t)((l) << 5 | (p))
#define RS(l) (uint8_t)((l) << 5)
#define END 0          // (a 3-frame rest is never used)

// The title: a rising call in A minor and its answer, once.
static const uint8_t J_TITLE[] PROGMEM = { 1,
  NT(nA3, 2), NT(nC4, 2), NT(nE4, 3), RS(1), NT(nD4, 1), NT(nC4, 1), NT(nB3, 1),
  NT(nC4, 3), RS(1), NT(nG3, 1), NT(nA3, 5), END };
// A new dungeon: a short call up the A minor chord.
static const uint8_t J_INTRO[] PROGMEM = { 1,
  NT(nE3, 1), NT(nA3, 1), NT(nC4, 1), NT(nE4, 4), RS(1), NT(nD4, 1), NT(nE4, 5), END };
// The Warden's room: three low steps down.
static const uint8_t J_BOSS[] PROGMEM = { 1,
  NT(nE3, 2), RS(0), NT(nDs3, 2), RS(0), NT(nA2, 5), END };
static const uint8_t J_WIN[] PROGMEM = { 1,
  NT(nA3, 1), NT(nC4, 1), NT(nE4, 1), NT(nA4, 5), RS(1), NT(nG4, 1), NT(nA4, 6), END };
static const uint8_t J_DEATH[] PROGMEM = { 1,
  NT(nA3, 3), NT(nGs3, 3), NT(nG3, 3), NT(nE3, 6), END };
static const uint8_t J_LEVEL[] PROGMEM = { 1,
  NT(nC4, 1), NT(nE4, 1), NT(nG4, 1), NT(nA4, 5), END };
static const uint8_t* const JINGLES[] PROGMEM = {
  J_TITLE, J_INTRO, J_BOSS, J_WIN, J_DEATH, J_LEVEL };
static const uint8_t J_PICKUP[] PROGMEM = { 1, NT(nG3, 1), NT(nB3, 1), NT(nE4, 3), END };
static const uint8_t J_HEART[] PROGMEM = { 1, NT(nE4, 0), NT(nA4, 1), END };
static const uint8_t J_SPIN[] PROGMEM = { 2, NT(nC3, 0), NT(nE3, 0), NT(nG3, 0), NT(nC4, 1), END };
static const uint8_t J_DOOR[] PROGMEM = { 1, NT(nC3, 0), NT(nG3, 0), NT(nC4, 1), END };
static const uint8_t J_RAISE[] PROGMEM = { 1, NT(nA3, 0), NT(nC4, 0), NT(nE4, 1), END };
static const uint8_t J_SKILL[] PROGMEM = { 1,
  NT(nE3, 1), NT(nA3, 1), NT(nC4, 1), NT(nE4, 4), RS(1), NT(nC4, 1), NT(nE4, 5), END };

static const uint8_t* jingleP;
static uint8_t jingleLeft, jingleShift;

// ---------------------------------------------------------------- effects
//
// An effect is a pitch that slides by count >> slide each frame (the NES
// sweep unit's trick: a constant ratio, so it sounds even), optionally
// with noise (a random count around it) or a warble (every other frame a
// fourth higher). Each speaker pin plays one at a time, so an event can
// layer two: a bright one on pin 1 over a body on pin 2. Pin 2's timer
// counts at 62.5 kHz (HZ2), 16 times slower than pin 1's (HZ); the
// telegraphs and the low sounds go there, so they never cut off the
// sword's.
struct Sfx { uint16_t count; int8_t slide; uint8_t frames, mode; };
#define HZ(f) (uint16_t)(1000000UL / (f) - 1)
#define HZ2(f) (uint16_t)(62500UL / (f) - 1)
#define NOISE 1
#define WARBLE 2
#define PIN2 4
#define PRI(p) ((p) << 4)   // a busy pin only takes an effect at least as important
enum : uint8_t { SFX_SWING, SFX_HIT, SFX_THUMP, SFX_KILL, SFX_POP, SFX_HURT, SFX_OOF,
                 SFX_BLOCK, SFX_KNOCK, SFX_CLANG, SFX_TINK, SFX_CHARGED, SFX_THUD,
                 SFX_BLAST, SFX_CRACKLE, SFX_SHOT, SFX_TICK, SFX_LOW, SFX_DODGE,
                 SFX_LUNGE, SFX_STAGGER, SFX_BOMB, SFX_TELE };
static const Sfx SFX[] PROGMEM = {
  { HZ(700), 2, 5, NOISE | PRI(1) },            // swing: a falling whoosh
  { HZ(500), 3, 3, NOISE | PRI(2) },            // hit: a short knock...
  { HZ2(220), 3, 6, NOISE | PIN2 | PRI(2) },    // ...with a thump under it
  { HZ2(300), 3, 14, NOISE | PIN2 | PRI(3) },   // kill: a crunch...
  { HZ(600), 3, 8, NOISE | PRI(3) },            // ...and a burst over it
  { HZ(400), 4, 14, WARBLE | PRI(3) },          // hurt: a falling wail...
  { HZ2(160), 3, 9, NOISE | PIN2 | PRI(3) },    // ...and a low oof
  { HZ(700), 3, 4, PRI(2) },                    // shield block: a solid thock...
  { HZ2(300), 2, 4, PIN2 | PRI(2) },            // ...with a knock under it
  { HZ(1100), 6, 12, WARBLE | PRI(2) },         // armour: a ringing clang
  { HZ(1600), 3, 3, PRI(2) },                   // a spark knocked away: tink
  { HZ(600), -5, 10, PRI(2) },                  // charged: a slow rising ping
  { HZ2(150), 4, 10, NOISE | PIN2 | PRI(2) },   // thud: a slam, a wall, a gate that stays shut
  { HZ2(200), 5, 30, NOISE | PIN2 | PRI(3) },   // blast: a long roar...
  { HZ(900), 3, 12, NOISE | PRI(3) },           // ...and its crackle
  { HZ(1200), 2, 5, PRI(1) },                   // shot: pew
  { HZ(1500), 0, 1, PRI(0) },                   // bomb fuse tick
  { HZ2(500), 0, 6, WARBLE | PIN2 | PRI(0) },   // low health
  { HZ(500), 2, 6, NOISE | PRI(2) },            // dodge: a swish
  { HZ2(400), 3, 8, NOISE | PIN2 | PRI(1) },    // an enemy lunges or dives: whoosh
  { HZ2(350), 3, 30, WARBLE | PIN2 | PRI(2) },  // the Warden staggers: a falling wobble
  { HZ(1100), 0, 3, NOISE | PRI(1) },           // a bomb is set: a hiss
  // Telegraphs, by EnemyType (0: the Warden): each warns in its own voice.
  { HZ2(180), -4, 14, WARBLE | PIN2 | PRI(1) }, // Warden: a rising growl
  { HZ2(330), 0, 8, NOISE | PIN2 | PRI(1) },    // Cinderling: a hiss
  { HZ2(700), 0, 6, WARBLE | PIN2 | PRI(1) },   // Flicker: a flutter
  { HZ2(900), 3, 8, WARBLE | PIN2 | PRI(1) },   // Emberwing: a falling screech
  { HZ2(260), 0, 10, WARBLE | PIN2 | PRI(1) },  // Clinker: a grind
  { HZ2(380), -4, 8, NOISE | PIN2 | PRI(1) },   // Ashmaw: an inhale
};
struct Chan { uint16_t count; int8_t slide; uint8_t left, mode; };
static Chan chan[2];   // speaker pins 1 and 2

static void sfx(uint8_t id) {
  const Sfx* e = &SFX[id];
  uint8_t mode = pgm_read_byte(&e->mode);
  Chan& c = chan[(mode & PIN2) != 0];
  if (c.left && (mode >> 4) < (c.mode >> 4)) return;
  c.count = pgm_read_word(&e->count);
  c.slide = (int8_t)pgm_read_byte(&e->slide);
  c.left = pgm_read_byte(&e->frames);
  c.mode = mode;
}

static void jingleStart(const uint8_t* t) {
  jingleShift = pgm_read_byte(t);
  jingleP = t + 1;
  jingleLeft = 0;
  chan[0].left = 0;
}

// One frame of a channel: the count to play now, 0 when it is silent.
static uint16_t chanStep(Chan& c) {
  if (!c.left) return 0;
  c.left--;
  uint16_t n = c.count;
  if (c.mode & NOISE) n = (n >> 1) + (fxRand() & n);
  if ((c.mode & WARBLE) && (c.left & 2)) n -= n >> 2;
  if (c.slide > 0) c.count += c.count >> c.slide;
  else if (c.slide < 0) c.count -= c.count >> -c.slide;
  return n;
}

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

static void led(uint8_t r, uint8_t g, uint8_t b, uint8_t frames) {
  ledR = r; ledG = g; ledB = b;
  ledFrames = frames;
}

void fbBegin() { beep.begin(); beep2.begin(); }

void fbReset() {
  flashFrames = shakeFrames = blastFrames = ledFrames = 0;
  bannerFrames = toastFrames = 0;
  jingleP = 0;
  chan[0].left = chan[1].left = 0;
  shakeX = shakeY = 0;
  if (inverted) arduboy.invert(false);
  inverted = false;
  beep.noTone();
  beep2.noTone();
  arduboy.setRGBled(0, 0, 0);
}

static void shake(uint8_t n) { if (shakeFrames < n) shakeFrames = n; }

// Explosion: LED flash, a roar and a crackle, one inverted flash frame,
// screen shake.
void fbBlast() {
  flashFrames = 2;
  shakeFrames = 10;
  blastFrames = 14;
  led(255, 96, 0, 8);
  sfx(SFX_BLAST);
  sfx(SFX_CRACKLE);
}

void fbHurt() {
  led(255, 0, 0, 14);
  shake(4);
  sfx(SFX_HURT);
  sfx(SFX_OOF);
}

void fbBlock() { led(0, 0, 255, 8); sfx(SFX_BLOCK); sfx(SFX_KNOCK); }
void fbClang() { sfx(SFX_CLANG); }
void fbParry() { sfx(SFX_TINK); }
void fbDodge() { sfx(SFX_DODGE); }
void fbPickup(uint8_t type) {
  led(0, 255, 0, 12);
  jingleStart(type == P_HEART ? J_HEART : J_PICKUP);
  toastType = type;
  toastFrames = TOAST_FRAMES;
}
void fbBanner(uint8_t frames) { bannerFrames = frames; }
void fbSwing() { sfx(SFX_SWING); }
void fbSpin() { jingleStart(J_SPIN); }
void fbCharged() { sfx(SFX_CHARGED); }
void fbHit() {
  shake(3);
  sfx(SFX_HIT);
  sfx(SFX_THUMP);
}
void fbKill() {
  led(255, 80, 0, 8);
  shake(5);
  sfx(SFX_KILL);
  sfx(SFX_POP);
}
void fbSlam() { shake(6); sfx(SFX_THUD); }
void fbDoor(bool opened) {
  if (opened) { led(0, 0, 255, 10); jingleStart(J_DOOR); }
  else sfx(SFX_THUD);
}
void fbTelegraph(uint8_t type) { sfx(SFX_TELE + type); }
void fbLunge() { sfx(SFX_LUNGE); }
void fbStagger() { sfx(SFX_STAGGER); }
void fbBomb() { sfx(SFX_BOMB); }
void fbShot() { sfx(SFX_SHOT); }
void fbRaise() { jingleStart(J_RAISE); }
void fbSkill() { led(255, 160, 0, 30); jingleStart(J_SKILL); }
void fbJingle(uint8_t j) { jingleStart((const uint8_t*)pgm_read_ptr(&JINGLES[j])); }

void fbToggleSound() {
  if (arduboy.audio.enabled()) arduboy.audio.off(); else arduboy.audio.on();
  arduboy.audio.saveOnOff();
  beep.noTone();
  beep2.noTone();
}

int8_t fbShakeX() { return shakeX; }
int8_t fbShakeY() { return shakeY; }
bool fbBlastVisible() { return blastFrames; }
bool fbBannerVisible() { return bannerFrames; }
uint8_t fbToast(uint8_t& type) { type = toastType; return toastFrames; }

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

  // Sound. The bomb's fuse ticks faster near the end; a beep at low
  // health. Pin 1 plays its effect, else the jingle (which keeps time
  // under an effect); pin 2 its effect.
  beep2.timer();
  if (playing) {
    if (game.bombFuse && !(game.bombFuse & (game.bombFuse > 30 ? 15 : 3))) sfx(SFX_TICK);
    if (game.hp && game.hp <= HP_HEART && !(arduboy.frameCount & 63)) sfx(SFX_LOW);
  }
  bool on = arduboy.audio.enabled();
  uint16_t c = 0;
  uint8_t len = 0;
  if (jingleP && !jingleLeft) {
    uint8_t n = pgm_read_byte(jingleP++);
    if (n == END) {
      jingleP = 0;
    } else {
      len = jingleLeft = pgm_read_byte(&LEN[n >> 5]);
      if (n & 31) c = pgm_read_word(&PITCH[(n & 31) - 1]) >> jingleShift;
    }
  }
  if (jingleLeft) jingleLeft--;
  if (uint16_t e = chanStep(chan[0])) { if (on) beep.tone(e, 2); }
  else if (c && on) beep.tone(c, len - 1);
  if (uint16_t e = chanStep(chan[1])) if (on) beep2.tone(e > 1023 ? 1023 : e, 2);

  uint8_t r = 0, g = 0, b = 0;
  if (ledFrames) {
    ledFrames--;
    r = ledR; g = ledG; b = ledB;
  } else if (playing && heroCharged()) {
    r = 80; g = 20;   // ember glow while the spin is charged
  }
  arduboy.setRGBled(r, g, b);
}
