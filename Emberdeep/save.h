// EEPROM save: best dungeon reached, total runs, last seed.
#pragma once
#include <stdint.h>

// Absolute EEPROM addresses (EEPROM_STORAGE_SPACE_START is 16). ZabArduMaze
// uses 0x1B0-0x1D2, so both games' saves survive on one Arduboy.
// Three players, 32 bytes each: player 1 at 0x1E0-0x1FF (the old single
// save), 2 at 0x200, 3 at 0x220. The last player chosen is at 0x1EF.
#define SAVE_ADDR 0x1E0   // SaveData, 7 bytes, + SLOT_SIZE * slot
#define RUN_ADDR  0x1F0   // RunSave (suspended run), + SLOT_SIZE * slot
#define SLOT_SIZE 0x20
#define SLOTS 3
#define SLOT_ADDR 0x1EF

struct SaveData {
  uint8_t magic[2];     // 'E', 'D'
  uint8_t best;         // deepest dungeon reached
  uint16_t runs;
  uint16_t lastSeed;
};

extern SaveData save;
extern uint8_t saveSlot;          // 0-2, the player
void saveLoad();                  // reads the slot byte, then that player's save
void saveSwitch(int8_t step);     // the next or previous player
void saveWrite();

// Suspended run: written at the start of every dungeon, so switching off
// and choosing CONTINUE later restarts that dungeon with what the hero
// arrived with (hearts full). Dungeons are rebuilt from the seed, so only the hero's state
// is stored. Deleted on death and on quit, so there is still permadeath.
void runSaveWrite();              // from game, at a dungeon start
bool runSaveLoad();               // into game
void runSaveClear();
uint8_t runSaveDungeon();         // 0 = no suspended run
