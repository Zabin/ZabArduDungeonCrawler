// Desktop stand-in for feedback.cpp: counts events instead of playing them.
#include "../Emberdeep/feedback.h"
int fbBlasts, fbHurts, fbBlocks, fbPickups, fbBanners;
int fbDoors, fbSwings, fbSpins, fbChargeds, fbHits, fbKills;
void fbBlast() { fbBlasts++; }
void fbHurt() { fbHurts++; }
void fbBlock() { fbBlocks++; }
void fbPickup(uint8_t) { fbPickups++; }
void fbBanner(uint8_t) { fbBanners++; }
void fbSwing() { fbSwings++; }
void fbSpin() { fbSpins++; }
void fbCharged() { fbChargeds++; }
void fbHit() { fbHits++; }
void fbKill() { fbKills++; }
void fbDoor(bool) { fbDoors++; }
int fbTelegraphs, fbShots, fbRaises, fbSkills, fbJingles;
void fbTelegraph(uint8_t) { fbTelegraphs++; }
void fbShot() { fbShots++; }
void fbRaise() { fbRaises++; }
void fbSkill() { fbSkills++; }
void fbJingle(uint8_t) { fbJingles++; }
void fbClang() { fbBlocks++; }   // deflections count as blocks
void fbParry() {}
void fbDodge() { fbBlocks++; }
void fbSlam() {}
void fbLunge() {}
void fbStagger() {}
void fbBomb() {}
