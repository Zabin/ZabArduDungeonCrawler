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
void fbClang();     // the sword bounced off armour
void fbParry();     // the sword knocked a spark away
void fbDodge();     // Dexterity dodged a hit
void fbSlam();      // a slam or a crash into a wall: a thud and a shake
void fbLunge();     // an enemy starts its lunge or dive
void fbStagger();   // the Warden staggers: the time to strike
void fbBomb();      // a bomb was set
// Short tunes (pin 1): the title, a new dungeon, the Warden's room, the
// Warden beaten, death, the level-up screen.
enum Jingle : uint8_t { JG_TITLE, JG_INTRO, JG_BOSS, JG_WIN, JG_DEATH, JG_LEVEL };
void fbJingle(uint8_t j);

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
void fbToggleSound();         // Arduboy2's sound switch, saved
