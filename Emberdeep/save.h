// EEPROM save: best dungeon reached, total runs, last seed.
#pragma once
#include <stdint.h>

// Absolute EEPROM addresses (EEPROM_STORAGE_SPACE_START is 16). ZabArduMaze
// uses 0x1B0-0x1D2, so both games' saves survive on one Arduboy.
#define SAVE_ADDR 0x1E0   // SaveData, 8 bytes
#define RUN_ADDR  0x1F0   // RunSave (suspended run)

struct SaveData {
  uint8_t magic[2];     // 'E', 'D'
  uint8_t best;         // deepest dungeon reached
  uint16_t runs;
  uint16_t lastSeed;
  uint8_t music;        // 1: music off (SND_SFX); anything else on, so a blank byte is on
};

extern SaveData save;
void saveLoad();
void saveWrite();

// Suspended run: written at the start of every dungeon, so switching off
// and choosing CONTINUE later restarts that dungeon with what the hero
// arrived with (hearts full). Dungeons are rebuilt from the seed, so only the hero's state
// is stored. Deleted on death and on quit, so there is still permadeath.
void runSaveWrite();              // from game, at a dungeon start
bool runSaveLoad();               // into game
void runSaveClear();
uint8_t runSaveDungeon();         // 0 = no suspended run
