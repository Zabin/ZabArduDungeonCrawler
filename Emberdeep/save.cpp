#include <Arduboy2.h>
#include <EEPROM.h>
#include <stddef.h>
#include "save.h"
#include "game.h"

SaveData save;

void saveLoad() {
  EEPROM.get(SAVE_ADDR, save);
  if (save.magic[0] != 'E' || save.magic[1] != 'D') {
    memset(&save, 0, sizeof(save));
    save.magic[0] = 'E';
    save.magic[1] = 'D';
    saveWrite();
  }
}

// EEPROM.put only writes bytes that changed, which saves EEPROM wear.
void saveWrite() { EEPROM.put(SAVE_ADDR, save); }

#define RUN_MAGIC 'R'

// Grows with the game (items, levels, currency): keep it under 32 bytes,
// so it ends before 0x210.
struct RunSave {
  uint8_t magic;
  uint16_t seed;
  uint8_t dungeon, maxHearts, hearts;
};

void runSaveWrite() {
  RunSave r;
  r.magic = RUN_MAGIC;
  r.seed = game.runSeed;
  r.dungeon = game.dungeon;
  r.maxHearts = game.maxHearts;
  r.hearts = game.hearts;
  EEPROM.put(RUN_ADDR, r);
}

bool runSaveLoad() {
  RunSave r;
  EEPROM.get(RUN_ADDR, r);
  if (r.magic != RUN_MAGIC || !r.dungeon || !r.maxHearts) return false;
  gameNewRun(r.seed);
  game.dungeon = r.dungeon;
  game.maxHearts = r.maxHearts;
  game.hearts = r.hearts;
  return true;
}

void runSaveClear() { EEPROM.update(RUN_ADDR, 0); }

uint8_t runSaveDungeon() {
  return EEPROM.read(RUN_ADDR) == RUN_MAGIC ? EEPROM.read(RUN_ADDR + offsetof(RunSave, dungeon)) : 0;
}
