// Drawing for the Arduboy screen.
#pragma once
#include <stdint.h>

void drawRoom();          // the room, the hero and the HUD
void drawLogo();
void drawPause();
void drawDead();
class __FlashStringHelper;   // F("...") text
enum { HINT_A, HINT_B, HINT_AB };
void hint(uint8_t x, uint8_t icon, const __FlashStringHelper* text);   // bottom-row button hint
void drawLevel(uint8_t row, bool confirm);   // level-up screen; confirm: asking before the dungeon
void printHex4(uint16_t v);
