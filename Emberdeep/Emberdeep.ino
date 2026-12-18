// Emberdeep: a real-time action-adventure dungeon crawler for the Arduboy.
//
// Phase 2 (vertical slice): one hand-made room with waves of Cinderlings.
//   D-pad      move
//   A          swing the sword; keep holding to charge, release to spin
//   B (hold)   pause: dungeon and seed. A+B there quits the run.
#include "text.h"
#include "game.h"
#include "dungeon.h"
#include "hero.h"
#include "render.h"
#include "feedback.h"
#include "save.h"

EmberBoy arduboy;

enum State : uint8_t { ST_TITLE, ST_INTRO, ST_PLAY, ST_PAUSE, ST_DEAD, ST_LEVEL };

static uint8_t state = ST_TITLE;
static uint8_t menu;               // title menu row
static uint16_t seed;
static uint8_t timer;              // intro and death screen timer
static uint8_t bHeld;              // frames B has been held
// Title ignores buttons until all are up. Quitting with A+B could
// otherwise start a run: pressed() reads the pins live, justPressed() the
// state polled at the start of the frame, so an A that went down mid-frame
// quits the pause and then counts as a fresh press on the title.
static bool titleWait;


static uint16_t randomSeed16() {
  fxSeed(arduboy.frameCount);   // when the button was pressed adds entropy
  uint16_t s = fxRand();
  return s ? s : 1;
}

// ---------------------------------------------------------------- flow

static void enterDungeon() {
  gameEnterDungeon();
  runSaveWrite();   // save point: switch off now and CONTINUE from here
  fbReset();
  fbJingle(JG_INTRO);
  timer = 0;
  state = ST_INTRO;
}

static void startRun() {
  save.lastSeed = seed;
  save.runs++;
  if (!save.best) save.best = 1;
  saveWrite();
  gameNewRun(seed);
  enterDungeon();
}

// CONTINUE: restart the suspended run at the dungeon it was saved in.
static void continueRun() {
  if (!runSaveLoad()) return;
  seed = game.runSeed;
  enterDungeon();
}

static void toTitle() {
  fbReset();
  fbJingle(JG_TITLE);
  state = ST_TITLE;
  titleWait = true;
}

// ---------------------------------------------------------------- states

static void titleInput(uint8_t saved) {
  if (arduboy.justPressed(UP_BUTTON) && menu > 0) menu--;
  if (arduboy.justPressed(DOWN_BUTTON) && menu < 2) menu++;
  int8_t change = arduboy.justPressed(RIGHT_BUTTON) ? 1 : (arduboy.justPressed(LEFT_BUTTON) ? -1 : 0);

  if (menu == 1 && change) { seed += change; if (!seed) seed += change; }
  if (menu == 2 && change) fbToggleSound();
  if (menu == 0 && change) saveSwitch(change);   // left/right: the player
  // With a suspended run, the first row is CONTINUE: A resumes it, B drops
  // it and starts a new run with the seed below.
  if (arduboy.justPressed(A_BUTTON)) {
    if (menu == 1) seed = randomSeed16();   // A on the seed: new random seed
    else if (saved && menu == 0) continueRun();
    else if (menu == 0) startRun();
  }
  if (saved && menu == 0 && arduboy.justPressed(B_BUTTON)) startRun();
  if (arduboy.justPressed(B_BUTTON) && menu == 1 && save.lastSeed) seed = save.lastSeed;
}

static void updateTitle() {
  if (titleWait && !arduboy.buttonsState()) titleWait = false;
  uint8_t saved = runSaveDungeon();
  if (!titleWait) titleInput(saved);
  if (state != ST_TITLE) return;   // a run started

  drawLogo();
  arduboy.setCursor(0, 28 + menu * 9);
  arduboy.print('>');
  arduboy.printAt(104, 28, F("<P"));   // the player, changed with left/right
  arduboy.print((uint8_t)(saveSlot + 1));
  arduboy.print('>');
  arduboy.setCursor(8, 28);
  if (saved) {
    arduboy.print(F("CONTINUE D"));
    arduboy.print(saved);
  } else {
    arduboy.print(F("START"));
  }
  arduboy.printAt(8, 37, F("SEED  "));
  printHex4(seed);
  arduboy.printAt(8, 46, F("SOUND "));
  arduboy.print(arduboy.audio.enabled() ? F("ON") : F("OFF"));

  arduboy.setCursor(0, 57);
  if (menu == 1) {
    hint(0, HINT_A, F("NEW"));
    hint(40, HINT_B, F("LAST"));
    arduboy.printAt(86, 57, F("<>+-1"));
  } else if (saved && menu == 0) {
    hint(0, HINT_A, F("CONTINUE"));
    hint(64, HINT_B, F("NEW RUN"));
  } else {
    arduboy.print(F("RUNS "));
    arduboy.print(save.runs);
    if (save.best) {
      arduboy.print(F("  BEST D"));
      arduboy.print(save.best);
    }
  }
}

static void updateIntro() {
  arduboy.setTextSize(2);
  arduboy.printAt(10, 16, F("DUNGEON "));
  arduboy.print(game.dungeon);
  arduboy.setTextSize(1);
  arduboy.printAt(0, 57, F("SEED "));
  printHex4(game.runSeed);

  if (++timer > 90 || arduboy.justPressed(A_BUTTON)) {
    state = ST_PLAY;
    bHeld = 0;
  }
}

static void updatePlay() {
  // B: hold to pause (B taps are kept for items).
  if (arduboy.pressed(B_BUTTON)) {
    if (bHeld < 255) bHeld++;
    if (bHeld == HOLD_PAUSE) {
      state = ST_PAUSE;
      game.bHeld = 0;   // or letting go of B after the pause counts as a bomb tap
    }
  } else {
    bHeld = 0;
  }
  uint8_t r = state == ST_PLAY ? gameUpdate(arduboy.buttonsState()) : (uint8_t)PLAY_NONE;
  if (r == PLAY_NEXT) {
    // Down the stairs: stat points, hearts refilled, the level-up screen,
    // then the next dungeon (endless, up to 255).
    if (game.points < 250) game.points += gamePointsEarned();   // no overflow once all are spent
    if (game.dungeon < 255) game.dungeon++;
    game.hp = gameFullHp();
    if (game.dungeon > save.best) { save.best = game.dungeon; saveWrite(); }
    menu = 0;
    timer = 0;   // level screen: 1 while asking to confirm B
    fbJingle(JG_LEVEL);
    state = ST_LEVEL;
    return;
  }
  if (r == PLAY_DEAD) {
    runSaveClear();   // permadeath
    fbReset();
    fbJingle(JG_DEATH);
    arduboy.setRGBled(255, 0, 0);
    timer = 0;
    state = ST_DEAD;
    return;
  }
  drawRoom();
}

static void updateDead() {
  drawDead();
  if (++timer == 20) arduboy.setRGBled(0, 0, 0);
  if (timer < 30) return;   // ignore buttons briefly so a held key does not skip
  if (timer > 200) timer = 30;
  if (arduboy.justPressed(A_BUTTON)) {
    seed = randomSeed16();
    toTitle();
  } else if (arduboy.justPressed(B_BUTTON)) {
    seed = game.runSeed;
    startRun();   // same seed again
  }
}

static void updateLevel() {
  drawLevel(menu, timer);
  if (timer) {   // B asked: B again enters the dungeon, A goes back
    if (arduboy.justPressed(B_BUTTON)) enterDungeon();
    if (arduboy.justPressed(A_BUTTON)) timer = 0;
    return;
  }
  if (arduboy.justPressed(UP_BUTTON) && menu) menu--;
  if (arduboy.justPressed(DOWN_BUTTON) && menu < S_COUNT - 1) menu++;
  if (arduboy.justPressed(A_BUTTON) && gameRaiseStat(menu)) {
    uint8_t v = game.stat[menu];   // a new skill at 3, 8, 16 and 24 points
    if (v == 3 || (!(v & 7) && v <= 24)) fbSkill(); else fbRaise();
  }
  if (arduboy.justPressed(B_BUTTON)) timer = 1;
}

static void updatePause() {
  drawPause();
  if (arduboy.pressed(A_BUTTON) && arduboy.pressed(B_BUTTON)) {
    runSaveClear();   // quitting ends the run, like dying
    toTitle();
    return;
  }
  if (arduboy.justReleased(B_BUTTON)) {
    bHeld = 0;
    state = ST_PLAY;
  }
}

// ---------------------------------------------------------------- main

void setup() {
  // begin() without the boot logo: hardware, the flashlight (UP held) and
  // the system buttons (B held: sound on/off) are kept.
  arduboy.beginDoFirst();
  arduboy.waitNoButtons();
  arduboy.setFrameRate(60);
  fbBegin();
  fxSeed((uint16_t)arduboy.generateRandomSeed());
  saveLoad();
  seed = randomSeed16();
  fbJingle(JG_TITLE);
}

void loop() {
  if (!arduboy.nextFrame()) return;
  arduboy.pollButtons();
  fbFrame(state == ST_PLAY);
  arduboy.clear();

  switch (state) {
    case ST_TITLE: updateTitle(); break;
    case ST_INTRO: updateIntro(); break;
    case ST_PLAY:  updatePlay(); break;
    case ST_PAUSE: updatePause(); break;
    case ST_DEAD:  updateDead(); break;
    case ST_LEVEL: updateLevel(); break;
  }
  arduboy.display();
}
