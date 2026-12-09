#include <Arduboy2.h>
#include <EEPROM.h>
#include <stddef.h>
#include <string.h>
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

#define RUN_MAGIC 'U'   // older layouts ('R' phases 2-5, 'S' phase 6, 'T' with seed and hp) are ignored

// Grows with the game (items, levels, currency): keep it under 32 bytes,
// so it ends before 0x210.
// The seed is the profile's lastSeed (a run save always belongs to the
// last run started), and hearts are full at every dungeon start.
struct RunSave {      // 11 bytes
  uint8_t magic;
  uint8_t dungeon, maxHearts;
  uint8_t stat[S_COUNT], points, bombs, item;
};

void runSaveWrite() {
  RunSave r;
  r.magic = RUN_MAGIC;
  r.dungeon = game.dungeon;
  r.maxHearts = game.maxHearts;
  memcpy(r.stat, game.stat, S_COUNT);
  r.points = game.points;
  r.bombs = game.bombs;
  r.item = game.item;
  EEPROM.put(RUN_ADDR, r);
}

bool runSaveLoad() {
  RunSave r;
  EEPROM.get(RUN_ADDR, r);
  if (r.magic != RUN_MAGIC || !r.dungeon || !r.maxHearts) return false;
  gameNewRun(save.lastSeed);
  game.dungeon = r.dungeon;
  game.maxHearts = r.maxHearts;
  game.hp = gameFullHp();
  memcpy(game.stat, r.stat, S_COUNT);
  game.points = r.points;
  game.bombs = r.bombs;
  game.item = r.item;
  return true;
}

void runSaveClear() { EEPROM.update(RUN_ADDR, 0); }

uint8_t runSaveDungeon() {
  return EEPROM.read(RUN_ADDR) == RUN_MAGIC ? EEPROM.read(RUN_ADDR + offsetof(RunSave, dungeon)) : 0;
}
