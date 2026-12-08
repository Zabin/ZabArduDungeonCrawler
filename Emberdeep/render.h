// Drawing for the Arduboy screen.
#pragma once
#include <stdint.h>

void drawRoom();          // the room, the hero and the HUD
void drawLogo();
void drawPause();
void drawDead();
void drawLevel(uint8_t row);   // level-up screen
void printHex4(uint16_t v);
