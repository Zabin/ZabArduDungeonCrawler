#include <Arduboy2.h>
#include <EEPROM.h>
#include <stddef.h>
#include <string.h>
#include "save.h"
#include "game.h"

SaveData save;
uint8_t saveSlot;

static uint16_t base;   // this player's SaveData; its RunSave is 16 bytes on

// avr-libc's block routines: smaller than EEPROM.get/put expanded at every
// call. The update routine only writes bytes that changed (EEPROM wear).
static void eeGet(uint16_t a, void* p, uint8_t n) { eeprom_read_block(p, (const void*)a, n); }
static void eePut(uint16_t a, const void* p, uint8_t n) { eeprom_update_block(p, (void*)a, n); }
static uint16_t runAddr() { return base + RUN_ADDR - SAVE_ADDR; }

static void loadSlot() {
  base = SAVE_ADDR + saveSlot * SLOT_SIZE;
  eeGet(base, &save, sizeof(save));
  if (save.magic[0] != 'E' || save.magic[1] != 'D') {
    memset(&save, 0, sizeof(save));
    save.magic[0] = 'E';
    save.magic[1] = 'D';
    saveWrite();
  }
}

void saveLoad() {
  saveSlot = eeprom_read_byte((const uint8_t*)SLOT_ADDR);
  if (saveSlot >= SLOTS) saveSlot = 0;
  loadSlot();
}

void saveSwitch(int8_t step) {
  saveSlot += step;
  if (saveSlot == 0xFF) saveSlot = SLOTS - 1;
  else if (saveSlot == SLOTS) saveSlot = 0;
  eeprom_update_byte((uint8_t*)SLOT_ADDR, saveSlot);
  loadSlot();
}

void saveWrite() { eePut(base, &save, sizeof(save)); }

#define RUN_MAGIC 'U'   // older layouts ('R' phases 2-5, 'S' phase 6, 'T' with seed and hp) are ignored

// Grows with the game (items, levels, currency): keep it under 16 bytes,
// so it ends at the next player's save.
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
  eePut(runAddr(), &r, sizeof(r));
}

bool runSaveLoad() {
  RunSave r;
  eeGet(runAddr(), &r, sizeof(r));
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

void runSaveClear() { eeprom_update_byte((uint8_t*)runAddr(), 0); }

uint8_t runSaveDungeon() {
  uint16_t a = runAddr();
  return eeprom_read_byte((const uint8_t*)a) == RUN_MAGIC ? eeprom_read_byte((const uint8_t*)a + offsetof(RunSave, dungeon)) : 0;
}
