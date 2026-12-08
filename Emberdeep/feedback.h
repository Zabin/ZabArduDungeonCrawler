// LED, sound and screen effects. Game logic calls the fb* event functions;
// feedback.cpp (Arduboy) plays them, test/stub_feedback.cpp ignores them.
#pragma once
#include <stdint.h>

void fbBlast();     // explosion: LED flash, noise burst, flash frame, shake
void fbHurt();      // the hero lost a heart
void fbBlock();     // the shield blocked a hit
void fbPickup(uint8_t type); // picked something up: jingle and toast
void fbBanner(uint8_t frames); // show the banner for this many frames

// Arduboy only (feedback.cpp): per-frame effects driver.
void fbBegin();
void fbReset();
void fbFrame();               // call once per frame
int8_t fbShakeX();
int8_t fbShakeY();
uint16_t fxRand();            // random for effects and new seeds (not the map PRNG)
void fxSeed(uint16_t s);
bool fbBlastVisible();        // draw the blast overlay this frame
bool fbBannerVisible();       // draw the banner this frame
#define TOAST_FRAMES 80
uint8_t fbToast(uint8_t& type); // frames left of the pickup toast (0 = none), and its item
bool fbTunePlaying();
void fbTitle();               // title tune
void fbDeath();               // death tune
