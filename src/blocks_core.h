// Burrow Blocks' rules (Deck > Burrow): falling blocks, ten wide. Pure logic, no screen and no
// clock of its own: test/games_core_test.cpp runs it.
#pragma once
#include <stdint.h>
#include <string.h>

namespace blockscore {

constexpr int W = 10, HIDDEN = 2, SHOWN = 17, H = SHOWN + HIDDEN;   // pieces come in above the top row shown
enum State : uint8_t { READY, PLAY, CLEARING, PAUSED, OVER };
enum Event : uint8_t { E_LOCK = 1, E_LINE = 2, E_FOUR = 4, E_LEVEL = 8, E_OVER = 16, E_TURN = 32 };

// Seven shapes in a 4 x 4 box (3 x 3 for most), turned by arithmetic. Bit 15 is the top left.
struct Shape { uint8_t size; uint16_t bits; };
inline const Shape& shape(int k) {
  static const Shape S[7] = {
    {4, 0x0F00},   // four in a row
    {2, 0xCC00},   // square
    {3, 0x4E00},   // T
    {3, 0x6C00},   // S
    {3, 0xC600},   // Z
    {3, 0x8E00},   // J
    {3, 0x2E00},   // L
  };
  return S[k];
}
// Is square (cx, cy) of piece k, turned r quarter turns to the right, filled?
inline bool cell(int k, int r, int cx, int cy) {
  const Shape& s = shape(k);
  const int n = s.size;
  if (cx < 0 || cy < 0 || cx >= n || cy >= n) return false;
  int x = cx, y = cy;
  for (int i = 0; i < (r & 3); i++) { const int t = x; x = y; y = n - 1 - t; }
  return (s.bits >> (15 - (y * 4 + x))) & 1;
}

struct Game {
  uint8_t grid[H][W];                    // 0 empty, 1-7 a colour
  int kind = 0, rot = 0, px = 0, py = 0, next = 0;
  uint32_t score = 0, lines = 0, carrots = 0;
  int startLevel = 0;
  State state = READY, before = PLAY;
  uint8_t events = 0;
  uint16_t clearMask32[2] = {0, 0};      // rows being cleared: bit per row (two halves)
  uint32_t fall = 0, rest = 0, clearMs = 0, rng = 1;
  uint8_t nudges = 0;                    // moves that put off the landing: not for ever
  uint8_t bag[7], bagN = 0;

  static constexpr uint32_t CLEAR_MS = 260, LAND_MS = 480;

  void seed(uint32_t s) { rng = s ? s : 1; }
  uint32_t roll(uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng % n; }
  int deal() {                           // all seven, shuffled, before any comes again
    if (!bagN) { for (int i = 0; i < 7; i++) bag[i] = (uint8_t)i; bagN = 7; }
    const int i = (int)roll(bagN), k = bag[i];
    bag[i] = bag[--bagN];
    return k;
  }
  int level() const { return startLevel + (int)(lines / 10); }
  uint32_t fallMs() const {
    static const uint16_t MS[] = {800, 700, 610, 530, 455, 385, 320, 260, 210, 170, 140, 120, 100, 85, 72, 60};
    const int l = level();
    return MS[l > 15 ? 15 : l];
  }

  void newGame() {
    memset(grid, 0, sizeof grid);
    score = lines = carrots = 0; events = 0; bagN = 0; fall = rest = clearMs = 0; nudges = 0;
    clearMask32[0] = clearMask32[1] = 0;
    next = deal();
    spawn();
    state = READY;
  }
  bool fits(int k, int r, int x, int y) const {
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
      if (!cell(k, r, i, j)) continue;
      const int gx = x + i, gy = y + j;
      if (gx < 0 || gx >= W || gy >= H || gy < 0 || grid[gy][gx]) return false;
    }
    return true;
  }
  void spawn() {
    kind = next; next = deal(); rot = 0;
    px = (W - shape(kind).size) / 2; py = kind == 0 ? HIDDEN - 2 : HIDDEN - 2;
    fall = rest = 0; nudges = 0;
    if (!fits(kind, rot, px, py)) { state = OVER; events |= E_OVER; }
  }
  bool landed() const { return !fits(kind, rot, px, py + 1); }
  int ghostY() const { int y = py; while (fits(kind, rot, px, y + 1)) y++; return y; }
  void putOff() { if (rest && nudges < 12) { rest = 0; nudges++; } }

  bool move(int d) {
    if (state == READY) state = PLAY;
    if (state != PLAY || !fits(kind, rot, px + d, py)) return false;
    px += d; putOff();
    return true;
  }
  bool turn(int d = 1) {
    if (state == READY) state = PLAY;
    if (state != PLAY) return false;
    const int r = (rot + d) & 3;
    // Beside a wall or the pile, the piece may shift over (or up one) to turn.
    static const int8_t KX[] = {0, -1, 1, 0, -2, 2, -1, 1}, KY[] = {0, 0, 0, -1, 0, 0, -1, -1};
    for (int i = 0; i < 8; i++) {
      if ((i == 4 || i == 5) && shape(kind).size < 4) continue;
      if (!fits(kind, r, px + KX[i], py + KY[i])) continue;
      px += KX[i]; py += KY[i]; rot = r; events |= E_TURN; putOff();
      return true;
    }
    return false;
  }
  // One row down, by hand: a point.
  bool down() {
    if (state == READY) state = PLAY;
    if (state != PLAY) return false;
    if (landed()) { rest = LAND_MS; return false; }        // already down: set it now
    py++; score++; fall = 0; rest = 0;
    return true;
  }
  void drop() {
    if (state == READY) state = PLAY;
    if (state != PLAY) return;
    const int y = ghostY();
    score += 2u * (uint32_t)(y - py);
    py = y;
    lock();
  }
  void press() {                         // the pause key, and start or again
    if (state == READY) state = PLAY;
    else if (state == PAUSED) state = before;
    else if (state == PLAY || state == CLEARING) pause();
    else newGame();
  }
  void pause() { if (state == PLAY || state == CLEARING) { before = state; state = PAUSED; } }

  bool clearing(int row) const { return (clearMask32[row >> 4] >> (row & 15)) & 1; }
  void lock() {
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++)
      if (cell(kind, rot, i, j)) grid[py + j][px + i] = (uint8_t)(kind + 1);
    events |= E_LOCK;
    int n = 0;
    clearMask32[0] = clearMask32[1] = 0;
    for (int y = 0; y < H; y++) {
      bool full = true;
      for (int x = 0; x < W; x++) if (!grid[y][x]) { full = false; break; }
      if (full) { clearMask32[y >> 4] |= (uint16_t)(1u << (y & 15)); n++; }
    }
    if (!n) { spawn(); return; }
    static const uint16_t P[] = {0, 100, 300, 500, 800};
    const int was = level();
    score += (uint32_t)P[n] * (uint32_t)(was + 1);
    lines += (uint32_t)n;
    events |= E_LINE;
    if (n == 4) { carrots++; events |= E_FOUR; }
    if (level() > was) events |= E_LEVEL;
    state = CLEARING; clearMs = CLEAR_MS;
  }
  void collapse() {
    int to = H - 1;
    for (int y = H - 1; y >= 0; y--) if (!clearing(y)) { if (to != y) memcpy(grid[to], grid[y], W); to--; }
    while (to >= 0) memset(grid[to--], 0, W);
    clearMask32[0] = clearMask32[1] = 0;
  }
  // Time passes. Events since the last tick stay set until the caller clears them (takeEvents).
  void tick(uint32_t ms) {
    if (state == CLEARING) {
      if (clearMs > ms) { clearMs -= ms; return; }
      collapse(); state = PLAY; spawn();
      return;
    }
    if (state != PLAY) return;
    if (landed()) {
      fall = 0;
      rest += ms;
      if (rest >= LAND_MS) lock();
      return;
    }
    fall += ms;
    while (state == PLAY && fall >= fallMs() && !landed()) { fall -= fallMs(); py++; }
  }
  uint8_t takeEvents() { const uint8_t e = events; events = 0; return e; }
};

}  // namespace blockscore
