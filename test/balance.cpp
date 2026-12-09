// Balance table from the real game code: for builds that spend the
// expected points in different ways, how many sword hits kill a
// Cinderling, a Clinker and the Warden, and how many enemy hits kill the
// hero, by dungeon. Plus a Monte Carlo of the generator: rooms and enemies
// per dungeon. Run: make -C test balance
#include <stdio.h>
#include <string.h>
#include "../Emberdeep/game.h"
#include "../Emberdeep/dungeon.h"
#include "../Emberdeep/enemies.h"
#include "../Emberdeep/boss.h"

static uint16_t expectedPoints(uint8_t n) {
  uint16_t p = 0;
  for (uint8_t k = 1; k < n; k++) p += 2 + k / 4;
  return p;
}

static void build(const char* kind, uint16_t p) {
  memset(game.stat, 0, sizeof(game.stat));
  auto put = [](uint8_t s, uint16_t v) { game.stat[s] = v > 255 ? 255 : v; };
  if (!strcmp(kind, "balanced")) { put(S_STR, p / 4); put(S_DEX, p / 4); put(S_VIT, p / 4); put(S_GRD, p / 4); }
  else if (!strcmp(kind, "striker")) { put(S_STR, p * 3 / 4); put(S_DEX, p / 4); }
  else if (!strcmp(kind, "tank")) { put(S_STR, p / 4); put(S_VIT, p * 3 / 8); put(S_GRD, p * 3 / 8); }
  game.maxHearts = 3 + game.stat[S_VIT] > 255 ? 255 : 3 + game.stat[S_VIT];
}

int main() {
  static const uint8_t DEPTHS[] = { 1, 2, 3, 5, 10, 15, 20, 30, 50, 85, 120, 200, 255 };
  static const char* BUILDS[] = { "balanced", "striker", "tank", "none" };
  for (const char* b : BUILDS) {
    printf("\n%s build (sword hits to kill; enemy hits to die)\n", b);
    printf("  dungeon points | cinder clinker warden | dmg/hit(q) hearts to-die\n");
    for (uint8_t n : DEPTHS) {
      gameNewRun(1);
      game.dungeon = n;
      uint16_t p = expectedPoints(n);
      build(b, p);
      enemiesClear();
      uint8_t c = enemySpawn(E_CINDER, 1, 1), k = enemySpawn(E_CLINKER, 2, 1);
      bossSpawn();
      double dmg = heroDamage(1);
      printf("  %7d %6d | %6.1f %7.1f %6.1f | %7d %6d %6.1f\n", n, p,
             enemies[c].hp / dmg, enemies[k].hp / dmg, boss.hp / dmg,
             enemyDamage(1), game.maxHearts, (double)gameFullHp() / enemyDamage(1));
    }
  }
  // Generator Monte Carlo: rooms and enemies per dungeon.
  printf("\nGenerator over 500 seeds per depth\n  dungeon rooms enemies locks\n");
  for (uint8_t n : DEPTHS) {
    long rooms = 0, foes = 0, locks = 0;
    for (uint16_t s = 1; s <= 500; s++) {
      gameNewRun(s * 7u);
      game.dungeon = n;
      gameEnterDungeon();
      for (int i = 0; i < GRID_N; i++) {
        if (!roomKind(i)) continue;
        rooms++;
        for (int d = 0; d < 4; d++)
          if ((d == D_RIGHT || d == D_DOWN) && roomDoor(i, d) && edgeGate(i, d) == GATE_LOCK) locks++;
        uint8_t at = 0;
        while (!roomDoor(i, at)) at++;
        gameEnterRoom(i, at);
        foes += enemiesAlive();
      }
    }
    printf("  %7d %5.1f %7.1f %5.1f\n", n, rooms / 500.0, foes / 500.0, locks / 500.0);
  }
  return 0;
}
