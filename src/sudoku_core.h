// Burrow Sudoku's rules (Deck > Burrow): makes puzzles that have exactly one answer, and keeps the
// one being played. Pure logic: test/games_core_test.cpp runs it.
#pragma once
#include <stdint.h>
#include <string.h>

namespace sudokucore {

inline int boxOf(int c) { return c / 27 * 3 + c % 9 / 3; }

// Counts answers, up to 2. budget: squares it may try before giving up (then 2: "not sure" is
// treated as "more than one", so the puzzle keeps the clue).
struct Solver {
  uint16_t row[9], col[9], box[9];
  uint8_t g[81];
  int budget;
  static int bits(uint16_t v) { int n = 0; while (v) { v &= (uint16_t)(v - 1); n++; } return n; }
  int count(const uint8_t* in, int maxTries) {
    memcpy(g, in, 81); memset(row, 0, sizeof row); memset(col, 0, sizeof col); memset(box, 0, sizeof box);
    budget = maxTries;
    for (int c = 0; c < 81; c++) if (g[c]) {
      const uint16_t b = (uint16_t)(1u << g[c]);
      if ((row[c / 9] | col[c % 9] | box[boxOf(c)]) & b) return 0;
      row[c / 9] |= b; col[c % 9] |= b; box[boxOf(c)] |= b;
    }
    return go();
  }
  // Its own stack, not the task's: a call per empty square would be deep for the main loop.
  uint8_t at[81], val[81];
  uint16_t left[81];
  void set(int c, int v) { const uint16_t b = (uint16_t)(1u << v); g[c] = (uint8_t)v; row[c / 9] |= b; col[c % 9] |= b; box[boxOf(c)] |= b; }
  void unset(int c) { const uint16_t b = (uint16_t)~(1u << g[c]); g[c] = 0; row[c / 9] &= b; col[c % 9] &= b; box[boxOf(c)] &= b; }
  int go() {
    int d = 0, found = 0;
    for (bool down = true;;) {
      if (down) {
        if (--budget < 0) return 2;
        int best = -1, few = 10; uint16_t can = 0;
        for (int c = 0; c < 81; c++) if (!g[c]) {             // the square with the fewest choices first
          const uint16_t m = (uint16_t)(~(row[c / 9] | col[c % 9] | box[boxOf(c)]) & 0x3FE);
          const int n = bits(m);
          if (n < few) { few = n; best = c; can = m; if (n < 2) break; }
        }
        if (best < 0) { if (++found == 2) return 2; }
        else { at[d] = (uint8_t)best; val[d] = 0; left[d] = can; d++; }
      }
      if (!d) return found;
      const int c = at[d - 1];
      if (val[d - 1]) { unset(c); val[d - 1] = 0; }
      if (!left[d - 1]) { d--; down = false; continue; }
      int v = 1;
      while (!(left[d - 1] >> v & 1)) v++;
      left[d - 1] &= (uint16_t)~(1u << v);
      set(c, v); val[d - 1] = (uint8_t)v;
      down = true;
    }
  }
};

enum Level : uint8_t { EASY, MEDIUM, HARD, LEVELS };
inline const char* levelName(int l) { static const char* N[] = {"Easy", "Medium", "Hard"}; return N[l >= 0 && l < 3 ? l : 0]; }

// Saved as it is (Preferences), so its layout is fixed: a new field changes VERSION.
struct Game {
  static constexpr uint8_t VERSION = 1;
  uint8_t version = 0, level = 0, hints = 0, done = 0;
  uint32_t seconds = 0;
  uint8_t given[81] = {}, value[81] = {}, answer[81] = {};
  uint8_t pad = 0;
  uint16_t notes[81] = {};                // bit v: v is pencilled in

  bool playing() const { return version == VERSION && !done && level < LEVELS; }
  // Read back from flash: only one that makes sense is used.
  bool sane() const {
    if (version != VERSION || level >= LEVELS || hints > 3) return false;
    for (int c = 0; c < 81; c++) {
      if (given[c] > 9 || value[c] > 9 || !answer[c] || answer[c] > 9) return false;
      if (given[c] && (value[c] != given[c] || answer[c] != given[c])) return false;
    }
    return true;
  }
  void make(uint8_t lvl, uint32_t seed) {
    uint32_t r = seed ? seed : 1;
    auto roll = [&](uint32_t n) { r ^= r << 13; r ^= r >> 17; r ^= r << 5; return r % n; };
    auto mix = [&](int* a, int n) { for (int i = n - 1; i > 0; i--) { const int j = (int)roll((uint32_t)i + 1), t = a[i]; a[i] = a[j]; a[j] = t; } };
    // A full board: a known one with its digits, rows, columns and thirds shuffled.
    int digit[9], rows[9], cols[9];
    for (int i = 0; i < 9; i++) digit[i] = i + 1;
    mix(digit, 9);
    for (int k = 0; k < 2; k++) {
      int* line = k ? cols : rows;
      int band[3] = {0, 1, 2};
      mix(band, 3);
      for (int b = 0; b < 3; b++) { int in[3] = {0, 1, 2}; mix(in, 3); for (int i = 0; i < 3; i++) line[b * 3 + i] = band[b] * 3 + in[i]; }
    }
    const bool flip = roll(2);
    for (int y = 0; y < 9; y++) for (int x = 0; x < 9; x++) {
      const int a = flip ? cols[x] : rows[y], b = flip ? rows[y] : cols[x];
      answer[y * 9 + x] = (uint8_t)digit[(a * 3 + a / 3 + b) % 9];
    }
    // Take clues away in pairs, mirrored, while it still has one answer.
    static const uint8_t KEEP[] = {40, 33, 27};
    memcpy(given, answer, 81);
    int order[41], left = 81;
    for (int i = 0; i < 41; i++) order[i] = i;
    mix(order, 41);
    static Solver s;
    for (int i = 0; i < 41 && left > KEEP[lvl]; i++) {
      const int c = order[i], d = 80 - c;
      given[c] = given[d] = 0;
      if (s.count(given, 400) == 1) left -= c == d ? 1 : 2;
      else { given[c] = answer[c]; given[d] = answer[d]; }
    }
    memcpy(value, given, 81);
    memset(notes, 0, sizeof notes);
    version = VERSION; level = lvl; hints = 3; done = 0; seconds = 0; pad = 0;
  }
  // Another of the same number in its row, column or box.
  bool clash(int c) const {
    if (!value[c]) return false;
    for (int d = 0; d < 81; d++)
      if (d != c && value[d] == value[c] && (d / 9 == c / 9 || d % 9 == c % 9 || boxOf(d) == boxOf(c))) return true;
    return false;
  }
  bool put(int c, int v) {
    if (done || c < 0 || c > 80 || given[c] || v < 0 || v > 9) return false;
    value[c] = (uint8_t)(value[c] == v ? 0 : v);        // the same again takes it back
    if (value[c]) {
      notes[c] = 0;
      for (int d = 0; d < 81; d++)                      // and its pencil marks nearby are answered
        if (d / 9 == c / 9 || d % 9 == c % 9 || boxOf(d) == boxOf(c)) notes[d] &= (uint16_t)~(1u << value[c]);
    }
    check();
    return true;
  }
  bool pencil(int c, int v) {
    if (done || c < 0 || c > 80 || value[c] || v < 1 || v > 9) return false;
    notes[c] ^= (uint16_t)(1u << v);
    return true;
  }
  bool hint(int c) {
    if (done || !hints || c < 0 || c > 80 || given[c] || value[c] == answer[c]) return false;
    hints--;
    value[c] = 0;
    return put(c, answer[c]);
  }
  int left() const { int n = 0; for (int c = 0; c < 81; c++) n += !value[c]; return n; }
  int count(int v) const { int n = 0; for (int c = 0; c < 81; c++) n += value[c] == v; return n; }
  void check() { for (int c = 0; c < 81; c++) if (value[c] != answer[c]) return; done = 1; }
};

}  // namespace sudokucore
