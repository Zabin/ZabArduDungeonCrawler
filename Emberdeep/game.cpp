#include "game.h"
#include "dungeon.h"

Game game;

void gameNewRun(uint16_t seed) {
  game.runSeed = seed;
  game.dungeon = 1;
  game.maxHearts = MAX_HEARTS;
  game.hearts = MAX_HEARTS;
}

void gameEnterRoom() {
  fillRoom(T_FLOOR);
  for (uint8_t x = 0; x < ROOM_W; x++) {
    setTile(x, 0, T_WALL);
    setTile(x, ROOM_H - 1, T_WALL);
  }
  for (uint8_t y = 0; y < ROOM_H; y++) {
    setTile(0, y, T_WALL);
    setTile(ROOM_W - 1, y, T_WALL);
  }
  // Door gaps in the middle of each wall, and four pillars.
  setTile(ROOM_W / 2, 0, T_FLOOR);
  setTile(ROOM_W / 2, ROOM_H - 1, T_FLOOR);
  setTile(0, ROOM_H / 2, T_FLOOR);
  setTile(ROOM_W - 1, ROOM_H / 2, T_FLOOR);
  setTile(4, 2, T_WALL);
  setTile(11, 2, T_WALL);
  setTile(4, 4, T_WALL);
  setTile(11, 4, T_WALL);
}
