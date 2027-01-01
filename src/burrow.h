// RabbitMesh "The Burrow" (Deck > BURROW, key g): the page for the games and the fun things. The
// games here are Carrot Snake, Burrow Blocks and Burrow Sudoku (their rules: snake_core.h,
// blocks_core.h, sudoku_core.h; their drawing: burrow_draw.h). Burrow Breaker is bricks.h, the
// mesh rain rain.h, the ringtones ringtones.h, the Bunny signal bunny.h.
// Messages still arrive during a game. A game waits, as it was, when it's left or the screen
// goes dark; the best scores and the sudoku being played survive a restart.
#pragma once
#include <Arduino.h>

namespace burrow {
  void open();                 // the page
  const char* tileText();      // for the Deck's tile
}
