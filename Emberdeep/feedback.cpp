// LED, sound and screen effects for the Arduboy.
#include "text.h"
#include <Arduboy2Beep.h>
#include "feedback.h"
#include "hero.h"
#include "game.h"
#include "save.h"


static BeepPin1 beep;    // speaker pin 1: effects and jingles
static BeepPin2 beep2;   // speaker pin 2: music

static uint8_t flashFrames, shakeFrames, blastFrames;
static uint8_t bannerFrames;
static uint8_t toastType, toastFrames;
static uint8_t ledFrames, ledR, ledG, ledB;
static int8_t shakeX, shakeY;
static bool inverted;

// ---------------------------------------------------------------- songs
//
// Pin 1's timer counts at 1 MHz, so its count for a pitch is 1 000 000 / Hz
// - 1; pin 2's counts at 62.5 kHz, 16 times slower. PITCH holds pin 1
// counts for E2 (82 Hz, nE2) up to A#4 (nAs4), a semitone apart. Each
// song's first byte shifts them right (a smaller count is a higher pitch):
// on pin 2 (music) 4 plays the written pitch and 5 an octave up; on pin 1
// (jingles) n plays n octaves up.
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
#define LOOP RS(7)     // back to the first note (a 48-frame rest is never used)

// Music (pin 2). Title: a slow rising call in A minor, an answer, and a
// held low note, again after a pause.
static const uint8_t MUS_TITLE_D[] PROGMEM = { 5,
  NT(nA3, 2), NT(nC4, 2), NT(nE4, 3), RS(1), NT(nD4, 1), NT(nC4, 1), NT(nB3, 1),
  NT(nC4, 3), RS(1), NT(nG3, 1), NT(nA3, 5), RS(6), RS(6), RS(6), LOOP };
// A new dungeon: a short call up the A minor chord.
static const uint8_t MUS_INTRO_D[] PROGMEM = { 5,
  NT(nE3, 1), NT(nA3, 1), NT(nC4, 1), NT(nE4, 4), RS(1), NT(nD4, 1), NT(nE4, 5), END };
// Exploring: a slow bass walk down A minor, sparse enough to sit under
// the effects.
static const uint8_t MUS_DUNGEON_D[] PROGMEM = { 5,
  NT(nA2, 4), RS(3), NT(nA2, 2), NT(nC3, 4), RS(4),
  NT(nG2, 4), RS(3), NT(nG2, 2), NT(nB2, 4), RS(4),
  NT(nF2, 4), RS(3), NT(nF2, 2), NT(nA2, 4), RS(4),
  NT(nE2, 4), RS(3), NT(nE2, 2), NT(nGs2, 4), RS(6), LOOP };
// The Warden: a driving eighth-note bass on the same chords.
static const uint8_t MUS_BOSS_D[] PROGMEM = { 5,
  NT(nA2, 2), NT(nA2, 2), NT(nC3, 2), NT(nA2, 2), NT(nD3, 2), NT(nA2, 2), NT(nE3, 2), NT(nD3, 2),
  NT(nG2, 2), NT(nG2, 2), NT(nB2, 2), NT(nG2, 2), NT(nC3, 2), NT(nG2, 2), NT(nD3, 2), NT(nC3, 2),
  NT(nF2, 2), NT(nF2, 2), NT(nA2, 2), NT(nF2, 2), NT(nC3, 2), NT(nF2, 2), NT(nD3, 2), NT(nC3, 2),
  NT(nE2, 2), NT(nE2, 2), NT(nGs2, 2), NT(nE2, 2), NT(nB2, 2), NT(nGs2, 2), NT(nE3, 2), NT(nD3, 2), LOOP };
static const uint8_t MUS_WIN_D[] PROGMEM = { 5,
  NT(nA3, 1), NT(nC4, 1), NT(nE4, 1), NT(nA4, 5), RS(1), NT(nG4, 1), NT(nA4, 6), END };
static const uint8_t MUS_DEATH_D[] PROGMEM = { 5,
  NT(nA3, 3), NT(nGs3, 3), NT(nG3, 3), NT(nE3, 6), END };
static const uint8_t MUS_LEVEL_D[] PROGMEM = { 5,
  NT(nC4, 1), NT(nE4, 1), NT(nG4, 1), NT(nA4, 5), END };
static const uint8_t* const SONGS[] PROGMEM = { 0,
  MUS_TITLE_D, MUS_INTRO_D, MUS_DUNGEON_D, MUS_BOSS_D, MUS_WIN_D, MUS_DEATH_D, MUS_LEVEL_D };

// Jingles (pin 1, over the effects' pin when no effect is playing).
static const uint8_t J_PICKUP[] PROGMEM = { 2, NT(nG3, 1), NT(nB3, 1), NT(nE4, 3), END };
static const uint8_t J_SPIN[] PROGMEM = { 3, NT(nC3, 0), NT(nE3, 0), NT(nG3, 0), NT(nC4, 1), END };
static const uint8_t J_DOOR[] PROGMEM = { 2, NT(nC3, 0), NT(nG3, 0), NT(nC4, 1), END };
static const uint8_t J_RAISE[] PROGMEM = { 2, NT(nA3, 0), NT(nC4, 0), NT(nE4, 1), END };
static const uint8_t J_SKILL[] PROGMEM = { 2,
  NT(nE3, 1), NT(nA3, 1), NT(nC4, 1), NT(nE4, 4), RS(0 + 1), NT(nC4, 1), NT(nE4, 5), END };

struct Voice { const uint8_t* p; const uint8_t* start; uint8_t left, shift; };
static Voice jingle, music;
static uint8_t song;   // MUS_* playing on the music voice

static void voiceStart(Voice& v, const uint8_t* t) {
  v.shift = pgm_read_byte(t);
  v.p = v.start = t + 1;
  v.left = 0;
}

// One frame of a voice: the count of a note starting now (0 if none),
// with its length in `len`.
static uint16_t voiceStep(Voice& v, uint8_t& len) {
  uint16_t c = 0;
  if (v.p && !v.left) {
    uint8_t b = pgm_read_byte(v.p++);
    if (b == LOOP) { v.p = v.start; b = pgm_read_byte(v.p++); }
    if (b == END) {
      v.p = 0;
    } else {
      len = v.left = pgm_read_byte(&LEN[b >> 5]);
      if (b & 31) c = pgm_read_word(&PITCH[(b & 31) - 1]) >> v.shift;
    }
  }
  if (v.left) v.left--;
  return c;
}

// ---------------------------------------------------------------- effects
//
// An effect is a pitch that slides by count >> slide each frame (the NES
// sweep unit's trick: a constant ratio, so it sounds even), optionally
// with noise (a random count around it) or a warble (every other frame a
// fourth higher).
struct Sfx { uint16_t count; int8_t slide; uint8_t frames, mode; };
#define HZ(f) (uint16_t)(1000000UL / (f) - 1)
#define NOISE 1
#define WARBLE 2
#define PRI(p) ((p) << 4)   // a busy pin only takes an effect at least as important
enum : uint8_t { SFX_SWING, SFX_HIT, SFX_KILL, SFX_HURT, SFX_BLOCK, SFX_CHARGED, SFX_THUD,
                 SFX_BLAST, SFX_SHOT, SFX_TICK, SFX_LOW, SFX_TELE };
static const Sfx SFX[] PROGMEM = {
  { HZ(1400), 3, 5, NOISE | PRI(1) },     // swing: a falling whoosh
  { HZ(900), 2, 4, PRI(2) },              // hit: a short knock
  { HZ(500), 3, 12, NOISE | PRI(3) },     // kill: a crunch
  { HZ(600), 4, 16, WARBLE | PRI(3) },    // hurt: a falling wail
  { HZ(2000), 0, 6, WARBLE | PRI(2) },    // block: a clang
  { HZ(700), -3, 10, PRI(2) },            // charged: a rising ping
  { HZ(160), 4, 8, NOISE | PRI(2) },      // thud: a gate that stays shut
  { HZ(220), 5, 28, NOISE | PRI(3) },     // blast
  { HZ(2400), 2, 5, PRI(1) },             // shot: pew
  { HZ(3000), 0, 1, PRI(0) },             // bomb fuse tick
  { HZ(1100), 0, 6, WARBLE | PRI(0) },    // low health
  // Telegraphs, by EnemyType (0: the Warden): each warns in its own voice.
  { HZ(180), -4, 14, WARBLE | PRI(1) },   // Warden: a rising growl
  { HZ(500), -3, 6, PRI(1) },             // Cinderling: a chirp
  { HZ(1300), -2, 5, PRI(1) },            // Flicker: a flare
  { HZ(1700), 3, 6, WARBLE | PRI(1) },    // Emberwing: a screech
  { HZ(260), 0, 10, WARBLE | PRI(1) },    // Clinker: a grind
  { HZ(380), -4, 8, NOISE | PRI(1) },     // Ashmaw: an inhale
};
static uint16_t sfxCount;
static int8_t sfxSlide;
static uint8_t sfxLeft, sfxMode;

static void sfx(uint8_t id) {
  const Sfx* e = &SFX[id];
  uint8_t mode = pgm_read_byte(&e->mode);
  if (sfxLeft && (mode >> 4) < (sfxMode >> 4)) return;
  sfxCount = pgm_read_word(&e->count);
  sfxSlide = (int8_t)pgm_read_byte(&e->slide);
  sfxLeft = pgm_read_byte(&e->frames);
  sfxMode = mode;
}

static void jingleStart(const uint8_t* t) { voiceStart(jingle, t); sfxLeft = 0; }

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
  jingle.p = music.p = 0;
  song = MUS_NONE;
  sfxLeft = 0;
  shakeX = shakeY = 0;
  if (inverted) arduboy.invert(false);
  inverted = false;
  beep.noTone();
  beep2.noTone();
  arduboy.setRGBled(0, 0, 0);
}

// Explosion: LED flash, noise burst, one inverted flash frame, screen shake.
void fbBlast() {
  flashFrames = 2;
  shakeFrames = 10;
  blastFrames = 14;
  led(255, 96, 0, 8);
  sfx(SFX_BLAST);
}

void fbHurt() {
  led(255, 0, 0, 14);
  if (shakeFrames < 4) shakeFrames = 4;
  sfx(SFX_HURT);
}

void fbBlock() { led(0, 0, 255, 8); sfx(SFX_BLOCK); }
void fbPickup(uint8_t type) {
  led(0, 255, 0, 12);
  jingleStart(J_PICKUP);
  toastType = type;
  toastFrames = TOAST_FRAMES;
}
void fbBanner(uint8_t frames) { bannerFrames = frames; }
void fbSwing() { sfx(SFX_SWING); }
void fbSpin() { jingleStart(J_SPIN); }
void fbCharged() { sfx(SFX_CHARGED); }
void fbHit() {
  if (shakeFrames < 3) shakeFrames = 3;
  sfx(SFX_HIT);
}
void fbKill() {
  led(255, 80, 0, 8);
  if (shakeFrames < 5) shakeFrames = 5;
  sfx(SFX_KILL);
}
void fbDoor(bool opened) {
  if (opened) { led(0, 0, 255, 10); jingleStart(J_DOOR); }
  else sfx(SFX_THUD);
}
void fbTelegraph(uint8_t type) { sfx(SFX_TELE + type); }
void fbShot() { sfx(SFX_SHOT); }
void fbRaise() { jingleStart(J_RAISE); }
void fbSkill() { led(255, 160, 0, 30); jingleStart(J_SKILL); }

void fbMusic(uint8_t s) {
  if (s == song && music.p) return;
  song = s;
  beep2.noTone();
  music.p = 0;
  if (s) voiceStart(music, (const uint8_t*)pgm_read_ptr(&SONGS[s]));
}

uint8_t fbSoundMode() {
  return !arduboy.audio.enabled() ? SND_OFF : save.music == 1 ? SND_SFX : SND_ON;
}
void fbSetSoundMode(uint8_t m) {
  if (m == SND_OFF) arduboy.audio.off(); else arduboy.audio.on();
  arduboy.audio.saveOnOff();
  save.music = m == SND_SFX;
  saveWrite();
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

  // Sound. Pin 1: the bomb's fuse ticks faster near the end, a low-health
  // beep, the effect, else the jingle (which keeps time under an effect).
  // Pin 2: the music.
  beep2.timer();
  if (playing) {
    if (game.bombFuse && !(game.bombFuse & (game.bombFuse > 30 ? 15 : 3))) sfx(SFX_TICK);
    if (game.hp && game.hp <= HP_HEART && !(arduboy.frameCount & 63)) sfx(SFX_LOW);
  }
  bool on = arduboy.audio.enabled();
  uint8_t len;
  uint16_t c = voiceStep(jingle, len);
  if (sfxLeft) {
    c = sfxCount;
    if (sfxMode & NOISE) c = (c >> 1) + (fxRand() & c);
    if ((sfxMode & WARBLE) && (sfxLeft & 2)) c -= c >> 2;
    if (on) beep.tone(c, 2);
    if (sfxSlide > 0) sfxCount += sfxCount >> sfxSlide;
    else if (sfxSlide < 0) sfxCount -= sfxCount >> -sfxSlide;
    sfxLeft--;
  } else if (c && on) {
    beep.tone(c, len - 1);
  }
  c = voiceStep(music, len);
  if (c && on && save.music != 1) beep2.tone(c, len - 1);

  uint8_t r = 0, g = 0, b = 0;
  if (ledFrames) {
    ledFrames--;
    r = ledR; g = ledG; b = ledB;
  } else if (playing && heroCharged()) {
    r = 80; g = 20;   // ember glow while the spin is charged
  }
  arduboy.setRGBled(r, g, b);
}
