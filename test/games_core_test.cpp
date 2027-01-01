// The rules of Carrot Snake, Burrow Blocks and Burrow Sudoku.
#undef NDEBUG
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../src/snake_core.h"
#include "../src/blocks_core.h"
#include "../src/sudoku_core.h"

static void snake() {
  using namespace snakecore;
  static Game g; g.seed(7); g.newGame();
  assert(g.state == READY && g.len == 4);
  g.tick(5000); assert(g.x[0] == 8);                       // waits for the player
  g.steer(-1, 0); assert(g.state == PLAY && !g.turns);     // backwards starts it, straight on
  for (int i = 0; i < 8; i++) g.step();
  assert(g.score == 1 && g.eaten == 1 && g.events & E_ATE);
  g.step(); assert(g.len == 5);
  assert(!g.on(g.carrotX, g.carrotY) && g.carrotX >= 0);
  g.steer(0, -1); g.steer(-1, 0); g.steer(0, 1);           // two quick turns kept, a third dropped
  assert(g.turns == 2);
  const int hx = g.x[0], hy = g.y[0];
  g.step(); assert(g.x[0] == hx && g.y[0] == hy - 1);
  g.step(); assert(g.x[0] == hx - 1 && g.y[0] == hy - 1);
  g.pause(); assert(g.state == PAUSED); g.tick(9999); assert(g.x[0] == hx - 1); g.press(); assert(g.state == PLAY);
  // Into the wall.
  g.newGame(); g.carrotX = 0; g.carrotY = 0; g.press();
  for (int i = 0; i < 16; i++) g.step();
  assert(g.state == PLAY && g.x[0] == W - 1); g.step(); assert(g.state == OVER && g.events & E_OVER);
  g.press(); assert(g.state == READY && g.score == 0);
  // The tail's square is free as it leaves; the body isn't.
  g.newGame(); g.state = PLAY; g.carrotX = g.carrotY = 0;
  g.len = 4; int8_t X[] = {5, 6, 6, 5}, Y[] = {5, 5, 6, 6}; memcpy(g.x, X, 4); memcpy(g.y, Y, 4); g.dx = -1; g.dy = 0;
  g.steer(0, 1); g.step(); assert(g.state == PLAY && g.x[0] == 5 && g.y[0] == 6);
  g.newGame(); g.state = PLAY; g.carrotX = g.carrotY = 0;
  g.len = 5; int8_t X2[] = {5, 6, 6, 5, 4}, Y2[] = {5, 5, 6, 6, 6}; memcpy(g.x, X2, 5); memcpy(g.y, Y2, 5); g.dx = -1; g.dy = 0;
  g.steer(0, 1); g.step(); assert(g.state == OVER);
  // A full field is won. Follow a path over every square.
  g.newGame(); g.state = PLAY; g.len = MAX - 1;
  for (int i = 0; i < MAX - 1; i++) { const int c = MAX - 2 - i, r = c / W, k = c % W; g.y[i] = (int8_t)r; g.x[i] = (int8_t)(r & 1 ? W - 1 - k : k); }
  { const int r = H - 1, k = W - 1; g.carrotX = (int8_t)(r & 1 ? W - 1 - k : k); g.carrotY = r; g.dx = (r & 1) ? -1 : 1; g.dy = 0; g.grow = 1; }
  g.step(); assert(g.state == WON);
  // A long random game never breaks its own rules.
  for (int s = 1; s < 300; s++) {
    g.seed(s); g.newGame(); g.press();
    for (int i = 0; i < 3000 && g.state == PLAY; i++) {
      static const int D[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
      if (g.roll(3) == 0) { const int d = (int)g.roll(4); g.steer(D[d][0], D[d][1]); }
      // Keep off the walls, to live a while.
      if (g.x[0] + g.dx < 0 || g.x[0] + g.dx >= W) g.steer(0, g.y[0] > 6 ? -1 : 1);
      if (g.y[0] + g.dy < 0 || g.y[0] + g.dy >= H) g.steer(g.x[0] > 12 ? -1 : 1, 0);
      g.step();
      for (int k = 0; k < g.len; k++) assert(g.x[k] >= 0 && g.x[k] < W && g.y[k] >= 0 && g.y[k] < H);
      if (g.state == PLAY) { assert(!g.on(g.carrotX, g.carrotY)); for (int k = 1; k < g.len; k++) assert(g.x[k] != g.x[0] || g.y[k] != g.y[0]); }
    }
  }
  puts("snake ok");
}

static void blocks() {
  using namespace blockscore;
  for (int k = 0; k < 7; k++) for (int r = 0; r < 4; r++) {
    int n = 0; for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) n += cell(k, r, x, y);
    assert(n == 4);
  }
  assert(cell(2, 1, 1, 0) && cell(2, 1, 1, 1) && cell(2, 1, 2, 1) && cell(2, 1, 1, 2));   // T turned right points right
  static Game g; g.seed(3); g.newGame();
  assert(g.state == READY); const int y0 = g.py; g.tick(9000); assert(g.py == y0);
  // All seven come before any repeats.
  { static Game b; b.seed(99); for (int k = 0; k < 20; k++) { int seen = 0; for (int i = 0; i < 7; i++) seen |= 1 << b.deal(); assert(seen == 127); } }
  // One line, by hand.
  auto set = [&](int kind, int rot, int px, int py) { g.kind = kind; g.rot = rot; g.px = px; g.py = py; g.state = PLAY; };
  g.newGame(); g.press();
  for (int x = 0; x < 6; x++) g.grid[H - 1][x] = 1;
  set(0, 0, 6, 5); g.drop();
  assert(g.state == CLEARING && g.clearing(H - 1) && g.lines == 1 && g.score == 2u * (H - 1 - 1 - 5) + 100);
  assert(g.takeEvents() == (E_LOCK | E_LINE)); g.tick(100); assert(g.state == CLEARING);
  g.pause(); assert(g.state == PAUSED); g.press(); assert(g.state == CLEARING);
  g.tick(300); assert(g.state == PLAY); for (int x = 0; x < W; x++) assert(!g.grid[H - 1][x]);
  // Four at once: a carrot; what was above comes down.
  g.newGame(); g.press();
  for (int y = H - 4; y < H; y++) for (int x = 0; x < 9; x++) g.grid[y][x] = 2;
  g.grid[H - 5][0] = 5;
  set(0, 1, 7, 4); assert(cell(0, 1, 2, 0)); g.px = 7; g.drop();
  assert(g.lines == 4 && g.carrots == 1 && g.events & E_FOUR);
  g.tick(400); assert(g.grid[H - 1][0] == 5 && !g.grid[H - 2][0]);
  // Turning beside a wall shifts over; a square stays put.
  g.newGame(); g.press(); set(0, 1, -2, 6); assert(g.fits(0, 1, -2, 6)); assert(g.turn()); assert(g.px == 0);
  // Landing waits a moment, and moving can only put it off so long.
  g.newGame(); g.press(); set(1, 0, 4, H - 2); g.tick(400); assert(!g.takeEvents()); g.move(1); g.tick(400);
  assert(!(g.takeEvents() & E_LOCK)); for (int i = 0; i < 60 && !(g.events & E_LOCK); i++) { g.move(i & 1 ? 1 : -1); g.tick(300); } assert(g.events & E_LOCK);
  // Level and speed.
  g.newGame(); g.lines = 9; assert(g.level() == 0); g.lines = 40; assert(g.level() == 4 && g.fallMs() == 455); g.lines = 990; assert(g.fallMs() == 60);
  // Random games to the end: never outside the board, pieces never overlap.
  uint32_t most = 0;
  for (int s = 1; s < 400; s++) {
    g.seed(s); g.newGame(); g.press(); int n = 0;
    while (g.state != OVER && n++ < 60000) {
      switch (g.roll(9)) { case 0: case 1: g.move(-1); break; case 2: case 3: g.move(1); break; case 4: g.turn(); break; case 5: g.down(); break; case 6: g.drop(); break; default: break; }
      g.tick(16 + g.roll(200));
      if (g.state == PLAY) assert(g.fits(g.kind, g.rot, g.px, g.py) && g.ghostY() >= g.py);
      g.takeEvents();
    }
    assert(g.state == OVER); if (g.lines > most) most = g.lines;
    g.press(); assert(g.state == READY && !g.score && !g.lines);
  }
  printf("blocks ok (luckiest random game %u lines)\n", (unsigned)most);
}

static void sudoku() {
  using namespace sudokucore;
  static Game g; static Solver s;
  int most[3] = {}, least[3] = {81, 81, 81};
  for (int l = 0; l < 3; l++) for (int i = 1; i <= 150; i++) {
    g.make((uint8_t)l, (uint32_t)i * 7919u);
    assert(g.sane() && g.playing());
    int clues = 0; for (int c = 0; c < 81; c++) { clues += g.given[c] != 0; assert(g.given[c] == g.given[80 - c] || (g.given[c] && g.given[80 - c])); }
    if (clues > most[l]) most[l] = clues;
    if (clues < least[l]) least[l] = clues;
    assert(s.count(g.given, 1000000) == 1);                   // one answer, checked with no budget to hide behind
    for (int u = 0; u < 9; u++) { int r = 0, k = 0, b = 0; for (int c = 0; c < 81; c++) { if (c / 9 == u) r |= 1 << g.answer[c]; if (c % 9 == u) k |= 1 << g.answer[c]; if (boxOf(c) == u) b |= 1 << g.answer[c]; } assert(r == 0x3FE && k == 0x3FE && b == 0x3FE); }
  }
  printf("sudoku clues: easy %d-%d, medium %d-%d, hard %d-%d\n", least[0], most[0], least[1], most[1], least[2], most[2]);
  assert(least[0] >= 39 && most[2] <= 36);
  { uint8_t empty[81] = {}; assert(s.count(empty, 100000) == 2); empty[0] = empty[1] = 5; assert(s.count(empty, 100000) == 0); }
  g.make(EASY, 5);
  int c = 0; while (g.given[c]) c++;
  int fixed = 0; while (!g.given[fixed]) fixed++;
  assert(!g.put(fixed, 1) && !g.pencil(fixed, 1) && !g.hint(fixed));
  const int bad = g.answer[c] % 9 + 1;
  assert(g.pencil(c, 3) && g.notes[c] == 8 && g.pencil(c, 3) && !g.notes[c]);
  assert(g.put(c, bad) && g.value[c] == bad && !g.done); assert(!g.pencil(c, 2)); assert(g.put(c, bad) && !g.value[c]);
  int near = c + 1; while (g.given[near] || (near / 9 != c / 9)) { near++; if (near > 80) break; }
  if (near < 81) { g.pencil(near, g.answer[c]); g.put(c, g.answer[c]); assert(!(g.notes[near] & (1 << g.answer[c]))); g.put(c, g.answer[c]); }
  assert(g.hint(c) && g.hints == 2 && g.value[c] == g.answer[c] && !g.hint(c));
  // A wrong last square is not a win.
  int last = -1; for (int k = 0; k < 81; k++) if (!g.given[k]) last = k;
  for (int k = 0; k < 81; k++) if (!g.given[k] && k != last && g.value[k] != g.answer[k]) g.put(k, g.answer[k]);
  assert(g.left() == 1 && !g.done); g.put(last, g.answer[last] % 9 + 1); assert(!g.done && g.clash(last)); g.put(last, g.answer[last]); assert(g.done && !g.playing());
  assert(!g.put(last, 1));
  Game copy; memcpy((void*)&copy, &g, sizeof g); assert(copy.sane()); copy.value[fixed] = 0; assert(!copy.sane());
  static_assert(sizeof(Game) == 416, "saved as it is: a new layout needs a new VERSION");
  puts("sudoku ok");
}
int main() { snake(); blocks(); sudoku(); }
