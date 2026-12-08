// Shared constants and types. Pure C++ (no Arduboy headers) so the game
// logic can also be compiled and tested on a desktop machine.
#pragma once
#include <stdint.h>

// One room is one screen: 16x7 tiles of 8 px, the 8th row is the HUD.
#define ROOM_W 16
#define ROOM_H 7
#define ROOM_TILES (ROOM_W * ROOM_H)   // 112

#define MAX_HEARTS 3
#define NONE 0xFF

// Tiles are 2 bits.
enum Tile : uint8_t { T_FLOOR = 0, T_WALL = 1, T_PIT = 2, T_BLOCK = 3 };

enum Dir : uint8_t { D_UP = 0, D_RIGHT = 1, D_DOWN = 2, D_LEFT = 3 };
extern const int8_t DX[4];
extern const int8_t DY[4];
