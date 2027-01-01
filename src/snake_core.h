// Carrot Snake's rules (Deck > Burrow): a rabbit train eating carrots on a 25 x 13 field. Pure
// logic, no screen and no clock of its own: test/games_core_test.cpp runs it.
#pragma once
#include <stdint.h>

namespace snakecore {

constexpr int W = 25, H = 13, MAX = W * H;
enum State : uint8_t { READY, PLAY, PAUSED, OVER, WON };
enum Event : uint8_t { E_ATE = 1, E_GOLD = 2, E_OVER = 4, E_GOLD_IN = 8 };

struct Game {
  int8_t x[MAX], y[MAX];                 // the head first
  int len = 0;
  int8_t dx = 1, dy = 0;
  int8_t turnX[2], turnY[2];             // turns asked for since the last step: two quick ones both count
  uint8_t turns = 0;
  int8_t carrotX = -1, carrotY = -1;
  int8_t goldX = -1, goldY = -1;         // the golden carrot: worth five, but it doesn't wait
  int goldLeft = 0;                      // steps until it's gone
  int grow = 0;
  uint32_t score = 0, eaten = 0;
  State state = READY;
  uint8_t events = 0;
  uint32_t acc = 0, rng = 1;

  void seed(uint32_t s) { rng = s ? s : 1; }
  uint32_t roll(uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng % n; }

  void newGame() {
    len = 4;
    for (int i = 0; i < len; i++) { x[i] = (int8_t)(8 - i); y[i] = H / 2; }
    dx = 1; dy = 0; turns = 0; grow = 0; score = eaten = 0; acc = 0; events = 0;
    goldX = goldY = -1; goldLeft = 0;
    carrotX = 16; carrotY = H / 2;       // straight ahead: the first one is a gift
    state = READY;
  }
  bool on(int cx, int cy) const { for (int i = 0; i < len; i++) if (x[i] == cx && y[i] == cy) return true; return false; }
  // An empty square, or false when the field is full.
  bool freeSpot(int8_t& fx, int8_t& fy) {
    int open = 0;
    for (int c = 0; c < MAX; c++) if (empty(c)) open++;
    if (!open) return false;
    int k = (int)roll((uint32_t)open);
    for (int c = 0; c < MAX; c++) if (empty(c) && !k--) { fx = (int8_t)(c % W); fy = (int8_t)(c / W); return true; }
    return false;
  }
  bool empty(int c) const {
    const int cx = c % W, cy = c / W;
    return !on(cx, cy) && !(cx == carrotX && cy == carrotY) && !(goldLeft && cx == goldX && cy == goldY);
  }

  // Steers. Straight back onto itself isn't a turn. Steering also starts the game.
  void steer(int sx, int sy) {
    if ((sx != 0) == (sy != 0)) return;
    if (state != READY && state != PLAY) return;
    const int px = turns ? turnX[turns - 1] : dx, py = turns ? turnY[turns - 1] : dy;
    if (sx == -px && sy == -py) { if (state == READY) state = PLAY; return; }
    if (state == READY) state = PLAY;
    if ((sx == px && sy == py) || turns == 2) return;
    turnX[turns] = (int8_t)sx; turnY[turns] = (int8_t)sy; turns++;
  }
  void press() {
    if (state == READY || state == PAUSED) state = PLAY;
    else if (state == PLAY) state = PAUSED;
    else newGame();
  }
  void pause() { if (state == PLAY) state = PAUSED; }

  uint32_t stepMs() const { const uint32_t f = eaten * 3; return f >= 90 ? 80 : 170 - f; }   // faster as it grows

  void tick(uint32_t ms) {
    events = 0;
    if (state != PLAY) { acc = 0; return; }
    acc += ms;
    while (state == PLAY && acc >= stepMs()) { acc -= stepMs(); step(); }
  }
  void step() {
    if (turns) { dx = turnX[0]; dy = turnY[0]; turnX[0] = turnX[1]; turnY[0] = turnY[1]; turns--; }
    const int nx = x[0] + dx, ny = y[0] + dy;
    bool hit = nx < 0 || ny < 0 || nx >= W || ny >= H;
    const int body = grow ? len : len - 1;          // the tail's own square is free by the time the head is there
    for (int i = 0; i < body && !hit; i++) if (x[i] == nx && y[i] == ny) hit = true;
    if (hit) { state = OVER; events |= E_OVER; return; }
    if (grow && len < MAX) { len++; grow--; }
    for (int i = len - 1; i > 0; i--) { x[i] = x[i - 1]; y[i] = y[i - 1]; }
    x[0] = (int8_t)nx; y[0] = (int8_t)ny;
    if (goldLeft && --goldLeft == 0) goldX = goldY = -1;
    if (goldLeft && nx == goldX && ny == goldY) {
      score += 5; goldLeft = 0; goldX = goldY = -1; grow++; events |= E_GOLD;
    }
    if (nx == carrotX && ny == carrotY) {
      score++; eaten++; grow++; events |= E_ATE;
      carrotX = carrotY = -1;
      if (!freeSpot(carrotX, carrotY)) { state = WON; events |= E_OVER; return; }
      if (eaten % 6 == 0 && !goldLeft && freeSpot(goldX, goldY)) { goldLeft = 45; events |= E_GOLD_IN; }
    }
  }
};

}  // namespace snakecore
