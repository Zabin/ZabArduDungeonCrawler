// LED, sound and screen effects. Game logic calls the fb* event functions;
// feedback.cpp (Arduboy) plays them, test/stub_feedback.cpp ignores them.
#pragma once
#include <stdint.h>

void fbBlast();     // explosion: LED flash, noise burst, flash frame, shake
void fbHurt();      // the hero lost a heart
void fbBlock();     // the shield blocked a hit
void fbPickup(uint8_t type); // picked something up: jingle and toast
void fbBanner(uint8_t frames); // show the banner for this many frames
void fbSwing();     // sword swing: a short swish
void fbSpin();      // spin attack released
void fbCharged();   // the spin is charged: a ping (the LED then glows dim orange)
void fbHit();       // the sword hit an enemy: tick and small shake
void fbKill();      // an enemy died: a crunch and an orange flash
void fbDoor(bool opened); // pushed a gate: it opens (chime) or stays shut (thud)
void fbTelegraph(uint8_t type); // an enemy (EnemyType, or 0 for the Warden) starts its warning
void fbShot();      // a spark was fired
void fbRaise();     // a stat point was spent
void fbSkill();     // the point unlocked a skill
// Music on the second speaker pin: one of MUS_*. Asking for the song that
// is already playing changes nothing.
enum Music : uint8_t { MUS_NONE, MUS_TITLE, MUS_INTRO, MUS_DUNGEON, MUS_BOSS, MUS_WIN, MUS_DEATH, MUS_LEVEL };
void fbMusic(uint8_t song);

// Arduboy only (feedback.cpp): per-frame effects driver.
void fbBegin();
void fbReset();
void fbFrame(bool playing);   // call once per frame; playing = show the charge glow
int8_t fbShakeX();
int8_t fbShakeY();
uint16_t fxRand();            // random for effects and new seeds (not the map PRNG)
void fxSeed(uint16_t s);
bool fbBlastVisible();        // draw the blast overlay this frame
bool fbBannerVisible();       // draw the banner this frame
#define TOAST_FRAMES 80
uint8_t fbToast(uint8_t& type); // frames left of the pickup toast (0 = none), and its item
bool fbTunePlaying();
// Sound setting: SND_ON (music and effects), SND_SFX (effects only) or
// SND_OFF. Off is Arduboy2's own audio switch; music is in the save.
enum SoundMode : uint8_t { SND_ON, SND_SFX, SND_OFF };
uint8_t fbSoundMode();
void fbSetSoundMode(uint8_t m);
