// The Burrow's screens for the 320 x 240 handhelds: the games, the mesh rain, the ringtone maker
// and the Bunny signal. Drawing only: no input, storage or radio. The rabbit and the scenes come
// from burrow_scene.h; preview/burrow.sh draws all of it on a computer.
#pragma once
#include <math.h>
#include "rabbitmesh_ui.h"
#if RM_SYSTEM_UI
#include "snake_core.h"
#include "blocks_core.h"
#include "sudoku_core.h"
#include "rain_core.h"
#include "ring_core.h"
namespace rmface {
void backdrop(lgfx::LovyanGFX&, const Theme&, uint16_t* cache, int dark);
void ambient(lgfx::LovyanGFX&, const Theme&, uint32_t ms);
void figure(lgfx::LovyanGFX&, const Theme&, uint32_t ms, int mood, int lift, int centreX, int id = -1);
int pixels(lgfx::LovyanGFX&, int x, int y, const char*, uint16_t, int scale, int edge);
void portrait(lgfx::LovyanGFX&, const Theme&, int x, int y, int w, int h, uint32_t ms);
}
namespace burrow { namespace ui {
using namespace rmtools;
using GX = lgfx::LovyanGFX;
constexpr C night = rgb565(0x090715), orange = rgb565(0xff8a2a), leaf = rgb565(0x33c98f), red = rgb565(0xc4122e);
constexpr int TOP_Y = 42, FOOT_Y = 218;
inline const char* pick(const char* touch, const char* keys) { return keypad ? keys : touch; }

// ---- little things --------------------------------------------------------------------------------
inline void carrot(GX& g, int x, int y, int s = 1, C body = orange) {
  g.fillTriangle(x - 4 * s, y - 3 * s, x + 4 * s, y - 3 * s, x, y + 7 * s, body);
  g.fillRect(x - 3 * s, y - 4 * s, 6 * s, 2 * s, mix(body, white, .28f));
  g.fillRect(x - s, y - 8 * s, 2 * s, 4 * s, mint);
  g.fillRect(x - 3 * s, y - 7 * s, 2 * s, 3 * s, leaf); g.fillRect(x + s, y - 7 * s, 2 * s, 3 * s, leaf);
}
inline void bunny(GX& g, int x, int y, int s, C fur, C visor) {      // the little head: ears, face, visor
  g.fillRect(x - 4 * s, y - 9 * s, 2 * s, 7 * s, fur); g.fillRect(x + 2 * s, y - 9 * s, 2 * s, 7 * s, fur);
  g.fillRect(x - 5 * s, y - 3 * s, 10 * s, 7 * s, fur); g.fillRect(x - 4 * s, y - 4 * s, 8 * s, 9 * s, fur);
  g.fillRect(x - 4 * s, y - s, 8 * s, 2 * s, visor);
}
inline void noteMark(GX& g, int x, int y, C c) {                     // a pair of quavers, 14 x 14
  g.fillCircle(x + 3, y + 11, 3, c); g.fillCircle(x + 11, y + 9, 3, c);
  g.fillRect(x + 5, y + 1, 2, 10, c); g.fillRect(x + 13, y, 2, 9, c); g.fillRect(x + 5, y, 10, 3, c);
}
inline void sirenMark(GX& g, int x, int y, C c, C bg) {              // a beacon, 16 x 15
  g.fillRect(x + 2, y + 12, 12, 3, c); g.fillRoundRect(x + 4, y + 5, 8, 8, 3, c); g.fillRect(x + 7, y + 7, 2, 4, bg);
  g.drawLine(x + 8, y, x + 8, y + 2, c); g.drawLine(x + 1, y + 2, x + 3, y + 4, c); g.drawLine(x + 15, y + 2, x + 13, y + 4, c);
}
inline void screen(GX& g, const Theme& t, const char* title, const char* right) {
  const Ink p(t);
  g.fillRect(0, TOP_Y, 320, FOOT_Y - TOP_Y, p.bg);
  rmui::header(g, t, title, right);
}
inline void foot(GX& g, const Theme& t, const char* left, const char* right) { rmui::foot(g, t, left, right); }
// The card over a game that isn't running: start, paused, over. line2 and the rabbit are optional.
inline void card(GX& g, const Theme& t, const char* title, const char* line, const char* action, C accent, uint32_t ms, bool rabbit = true) {
  const Ink p(t);
  panel(g, 40, 92, 240, 77, accent, p.bg, true);
  g.fillRect(46, 96, 228, 1, mix(p.bg, accent, .37f));
  int x = 52, w = 216;
  if (rabbit) { rmface::portrait(g, t, 47, 102, 46, 56, ms); g.drawFastVLine(99, 106, 49, p.line); x = 104; w = 168; }
  type(g, x, 104, w, Head, title, accent, p.bg, Centre);
  type(g, x, 123, w, Text, line, white, p.bg, Centre);
  box(g, x + 8, 139, w - 16, 20, mix(p.bg, accent, .18f));
  type(g, x + 10, 145, w - 20, Tag, action, accent, mix(p.bg, accent, .18f), Centre);
}
inline void stat(GX& g, const Ink& p, int x, int y, int w, int h, const char* name, const char* value) {
  panel(g, x, y, w, h, p.line, p.card);
  type(g, x + 8, y + (h - 8) / 2, 44, Tag, name, p.accent, p.card);
  type(g, x + 46, y + (h - 11) / 2, w - 54, fitting(Head, value, w - 54), value, white, p.card, Right);
}
// Points with a comma: 12,400.
inline const char* points(uint32_t v, char* b) {
  if (v < 1000) snprintf(b, 16, "%lu", (unsigned long)v);
  else if (v < 1000000) snprintf(b, 16, "%lu,%03lu", (unsigned long)(v / 1000), (unsigned long)(v % 1000));
  else snprintf(b, 16, "%lu,%03lu,%03lu", (unsigned long)(v / 1000000), (unsigned long)(v / 1000 % 1000), (unsigned long)(v % 1000));
  return b;
}

// ---- the Burrow's front page -----------------------------------------------------------------------
enum Card : uint8_t { BREAKER, SNAKE, BLOCKS, SUDOKU, RAIN, RINGS, SIGNAL, CARDS };
struct Front { char stat[CARDS][44]; bool live[CARDS]; };
inline void cardBox(int i, int& x, int& y, int& w, int& h) {
  x = i == SIGNAL ? 6 : 6 + i % 2 * 156; y = 46 + i / 2 * 43; w = i == SIGNAL ? 308 : 152; h = 40;
}
inline void front(GX& g, const Theme& t, const Front& f, int focus, uint32_t ms) {
  static const char* const NAME[] = {"Burrow Breaker", "Carrot Snake", "Burrow Blocks", "Burrow Sudoku", "Mesh rain", "Ringtones", "Bunny signal"};
  static const char KEY[] = "1234567";
  const Ink p(t);
  screen(g, t, "The Burrow", "Games and fun");
  for (int i = 0; i < CARDS; i++) {
    int x, y, w, h;
    cardBox(i, x, y, w, h);
    const bool on = i == focus;
    const C bg = on ? p.active : p.card, c = on ? p.accent : rmui::accent(i, p);
    panel(g, x, y, w, h, on ? p.accent : p.line, bg, on);
    const int cx = x + 19, cy = y + 20;
    switch (i) {
      case BREAKER: for (int r = 0; r < 2; r++) for (int k = 0; k < 3; k++) g.fillRect(cx - 11 + k * 8, cy - 11 + r * 6, 7, 5, r ? mix(c, white, .4f) : c);
        g.fillCircle(cx + 2 + (int)(ms / 160 % 4), cy + 4, 2, white); g.fillRect(cx - 7, cy + 10, 15, 3, c); break;
      case SNAKE: bunny(g, cx, cy + 3, 2, white, c); break;
      case BLOCKS: { static const int8_t B[4][2] = {{0, 1}, {1, 1}, {2, 1}, {1, 0}};
        for (auto& b : B) { const int bx = cx - 12 + b[0] * 8, by = cy - 8 + b[1] * 8; g.fillRect(bx, by, 7, 7, c); g.fillRect(bx, by, 7, 2, mix(c, white, .5f)); } break; }
      case SUDOKU: for (int k = 0; k < 4; k++) { g.drawFastHLine(cx - 10, cy - 10 + k * 7, 22, c); g.drawFastVLine(cx - 10 + k * 7, cy - 10, 22, c); }
        g.fillRect(cx - 7, cy - 7, 3, 3, white); g.fillRect(cx + 7, cy + 7, 3, 3, white); g.fillRect(cx, cy, 3, 3, gold); break;
      case RAIN: for (int k = 0; k < 4; k++) { const int d = (int)(ms / 90 + k * 7) % 18; g.fillRect(cx - 11 + k * 7, cy - 11 + d, 2, 6, k & 1 ? mix(c, white, .4f) : c); } break;
      case RINGS: noteMark(g, cx - 8, cy - 7, c); break;
      default: sirenMark(g, cx - 8, cy - 8, coral, bg); break;
    }
    const char key[2] = {KEY[i], 0};
    type(g, x + w - 14, y + 7, 9, Tag, key, c, bg);
    type(g, x + 38, y + 8, w - 54, Tag, NAME[i], on ? c : white, bg);
    type(g, x + 38, y + 23, w - 44, Text, f.stat[i], f.live[i] ? mint : fog, bg);
  }
  foot(g, t, pick("Tap one, or press its number", "Arrows move   Center opens"), "Have fun");
}

// ---- Carrot Snake ---------------------------------------------------------------------------------
constexpr int SC = 12, SX = 10, SY = 48;
inline void snake(GX& g, const Theme& t, const snakecore::Game& s, uint32_t best, bool record, int xp, uint32_t ms) {
  using namespace snakecore;
  const Ink p(t);
  char b[24], n[16];
  snprintf(b, sizeof b, "Best %s", points(best, n));
  screen(g, t, "Carrot Snake", b);
  for (int y = 0; y < H; y++) for (int x = y & 1; x < W; x += 2) g.fillRect(SX + x * SC, SY + y * SC, SC, SC, mix(p.bg, p.card, .45f));
  g.drawRect(SX - 2, SY - 2, W * SC + 4, H * SC + 4, p.accent);
  for (int i = s.len - 1; i > 0; i--) {
    const C c = mix(white, p.accent, .15f + .6f * i / s.len);
    const int x = SX + s.x[i] * SC, y = SY + s.y[i] * SC;
    g.fillRoundRect(x + 1, y + 1, 10, 10, 4, c);
    const int dx = s.x[i - 1] - s.x[i], dy = s.y[i - 1] - s.y[i];     // joined to the one ahead
    if (dx) g.fillRect(dx > 0 ? x + 9 : x - 3, y + 3, 6, 6, c); else g.fillRect(x + 3, dy > 0 ? y + 9 : y - 3, 6, 6, c);
  }
  if (s.carrotX >= 0) carrot(g, SX + s.carrotX * SC + 6, SY + s.carrotY * SC + 6);
  if (s.goldLeft && (s.goldLeft > 12 || ms / 130 % 2)) {
    const int x = SX + s.goldX * SC + 6, y = SY + s.goldY * SC + 6;
    g.drawCircle(x, y, 7 + (int)(ms / 150 % 2), mix(p.bg, gold, .55f)); carrot(g, x, y, 1, gold);
  }
  bunny(g, SX + s.x[0] * SC + 6, SY + s.y[0] * SC + 8, 1, s.state == OVER ? coral : white, s.state == OVER ? night : p.accent);
  g.drawRect(SX + s.x[0] * SC, SY + s.y[0] * SC - 1, 1, 1, white);
  if (s.state != READY) {
    snprintf(b, sizeof b, s.score == 1 ? "%lu carrot" : "%lu carrots", (unsigned long)s.score);
    const int w = length(Tag, b) + 14, x = s.x[0] > 12 && s.y[0] < 4 ? SX + 6 : SX + W * SC - w - 6;   // out of the way of his head
    if (s.state == PLAY) { panel(g, x, SY + 5, w, 17, gold, p.card); type(g, x + 1, SY + 10, w - 2, Tag, b, gold, p.card, Centre); }
  }
  char l[48];
  if (s.state == READY) card(g, t, "CARROT SNAKE", "Don't bite your tail.", pick("Swipe or roll to hop off", "Press an arrow to go"), p.accent, ms);
  else if (s.state == PAUSED) { snprintf(l, sizeof l, "%lu carrots so far", (unsigned long)s.score); card(g, t, "PAUSED", l, pick("Tap to go on", "Center to go on"), p.accent, ms); }
  else if (s.state == OVER || s.state == WON) {
    if (xp) snprintf(l, sizeof l, "%lu carrots    +%d XP", (unsigned long)s.score, xp); else snprintf(l, sizeof l, "%lu carrots", (unsigned long)s.score);
    card(g, t, s.state == WON ? "THE WHOLE FIELD!" : record ? "NEW BEST!" : "OUCH!", l, pick("Tap to try again", "Center to try again"), record || s.state == WON ? gold : coral, ms);
  }
  foot(g, t, pick("Swipe or roll steers", "Arrows steer   S sound"), pick("Tap pauses", "Center pauses"));
}

// ---- Burrow Blocks --------------------------------------------------------------------------------
constexpr int BC = 10, BX = 110, BY = 46;
// Seven colours that stand apart, the theme's own first.
inline C pieceColour(const Ink& p, int k) {
  if (!k) return p.accent;
  static constexpr C S[] = {turquoise, gold, lilac, mint, coral, blue, orange, rose};
  auto far = [](C a, C b) { const int r = (a >> 11) - (b >> 11), gr = ((a >> 5 & 63) - (b >> 5 & 63)) / 2, bl = (a & 31) - (b & 31); return r * r + gr * gr + bl * bl; };
  int near1 = 0, near2 = -1;                       // the two nearest the theme's colour sit out
  for (int i = 1; i < 8; i++) if (far(S[i], p.accent) < far(S[near1], p.accent)) near1 = i;
  for (int i = 0; i < 8; i++) if (i != near1 && (near2 < 0 || far(S[i], p.accent) < far(S[near2], p.accent))) near2 = i;
  int n = 0;
  for (int i = 0; i < 8; i++) if (i != near1 && i != near2 && ++n == k) return S[i];
  return white;
}
inline void block(GX& g, int x, int y, int c, C col) {
  g.fillRect(x, y, c - 1, c - 1, mix(col, night, .32f));
  g.fillRect(x + 1, y + 1, c - 3, c - 3, col);
  g.fillRect(x + 1, y + 1, c - 3, 2, mix(col, white, .55f));
}
struct BlocksShow { uint32_t best = 0; bool record = false; int xp = 0; uint32_t ms = 0; uint32_t cheer = 0; };   // cheer: ms left of the rabbit's joy
inline void blocks(GX& g, const Theme& t, const blockscore::Game& s, const BlocksShow& v, const uint16_t* scene) {
  using namespace blockscore;
  const Ink p(t);
  char b[24], n[16];
  if (scene) g.pushImage(0, 18, 320, 196, (const lgfx::swap565_t*)(scene + 320 * 18), lgfx::swap565_t(0xffff));
  else g.fillRect(0, TOP_Y, 320, FOOT_Y - TOP_Y, p.bg);
  g.fillRect(0, 214, 320, 4, night);
  snprintf(b, sizeof b, "Best %s", points(v.best, n));
  rmui::header(g, t, "Burrow Blocks", b);
  g.fillRect(BX, BY, W * BC, SHOWN * BC, night);
  for (int y = 0; y < SHOWN; y++) for (int x = 0; x < W; x++) g.drawPixel(BX + x * BC + 4, BY + y * BC + 4, p.line);
  g.drawRect(BX - 2, BY - 2, W * BC + 3, SHOWN * BC + 3, p.accent);
  C col[7];
  for (int k = 0; k < 7; k++) col[k] = pieceColour(p, k);
  const bool hidden = s.state == PAUSED;                       // a pause isn't time to plan
  for (int y = HIDDEN; y < H; y++) {
    const int py = BY + (y - HIDDEN) * BC;
    if (s.clearing(y) && !hidden) {
      const int half = (int)(s.clearMs * 50 / Game::CLEAR_MS);   // the row shuts from its ends
      g.fillRect(BX + 50 - half, py, hi(1, 2 * half), BC - 1, s.clearMs > 190 ? white : p.accent);
      continue;
    }
    for (int x = 0; x < W; x++) if (s.grid[y][x]) block(g, BX + x * BC, py, BC, hidden ? p.line : col[s.grid[y][x] - 1]);
  }
  if (s.state == PLAY || s.state == READY || s.state == OVER) {
    const C c = col[s.kind];
    const int gy = s.state == PLAY ? s.ghostY() : -1;
    for (int pass = 0; pass < 2; pass++) for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) {
      if (!cell(s.kind, s.rot, i, j)) continue;
      const int x = BX + (s.px + i) * BC, y = (pass ? s.py : gy) + j - HIDDEN;
      if (y < 0 || (!pass && gy < 0)) continue;
      if (pass) block(g, x, BY + y * BC, BC, c); else g.drawRect(x + 1, BY + y * BC + 1, BC - 3, BC - 3, mix(c, night, .35f));
    }
  }
  panel(g, 8, 46, 92, 40, p.line, p.card);
  type(g, 16, 52, 76, Tag, "SCORE", p.accent, p.card);
  number(g, 16, 65, 78, points(s.score, n), white, p.card);
  snprintf(b, sizeof b, "%lu", (unsigned long)s.lines); stat(g, p, 8, 91, 92, 34, "LINES", b);
  snprintf(b, sizeof b, "%d", s.level() + 1); stat(g, p, 8, 130, 92, 34, "LEVEL", b);
  panel(g, 8, 169, 92, 44, s.carrots ? gold : p.line, p.card);
  carrot(g, 26, 194, 2);
  if (s.carrots) { snprintf(b, sizeof b, "x %lu", (unsigned long)s.carrots); type(g, 44, 185, 50, Head, b, gold, p.card); }
  else { type(g, 42, 180, 54, Tag, "4 LINES", gold, p.card); type(g, 42, 194, 54, Tag, "= carrot", fog, p.card); }
  panel(g, 220, 46, 92, 52, p.line, p.card);
  type(g, 228, 52, 60, Tag, "NEXT", p.accent, p.card);
  const int sz = shape(s.next).size, nx = 266 - sz * 11 / 2, ny = s.next == 0 ? 60 : 68;
  for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) if (cell(s.next, 0, i, j)) block(g, nx + i * 11, ny + j * 11, 11, col[s.next]);
  panel(g, 220, 103, 92, 110, v.cheer ? gold : p.line, p.card);
  g.setClipRect(222, 105, 88, 106);
  rmface::figure(g, t, v.ms, s.state == OVER ? 0 : v.cheer ? 3 : 1, -88 + (v.cheer ? (int)(v.ms / 120 % 2) * 4 : 0), 266);
  g.clearClipRect();
  char l[48];
  if (s.state == READY) card(g, t, "BURROW BLOCKS", "Fill a row and it's gone.", pick("Tap to start", "Center to start"), p.accent, v.ms);
  else if (s.state == PAUSED) card(g, t, "PAUSED", "The blocks are napping.", pick("Tap to go on", "Center to go on"), p.accent, v.ms);
  else if (s.state == OVER) {
    if (v.xp) snprintf(l, sizeof l, "%s points    +%d XP", points(s.score, n), v.xp); else snprintf(l, sizeof l, "%s points", points(s.score, n));
    card(g, t, v.record ? "NEW BEST!" : "THE BURROW'S FULL", l, pick("Tap to play again", "Center to play again"), v.record ? gold : coral, v.ms);
  }
  foot(g, t, pick("Swipe moves   Tap turns", "Arrows move   Up turns"), pick("Space drops   P pause", "Center drops  P pause"));
}

// ---- Burrow Sudoku --------------------------------------------------------------------------------
constexpr int QC = 19, QX = 8, QY = 45;
inline void tiny(GX& g, int x, int y, int v, C c) {            // 3 x 5 digits, for the pencil marks
  static const uint16_t D[] = {0, 0x2C97, 0x62A7, 0x628E, 0x5BC9, 0x798E, 0x39EF, 0x7292, 0x7BEF, 0x7BCE};
  for (int j = 0; j < 5; j++) for (int i = 0; i < 3; i++) if (D[v] >> (14 - j * 3 - i) & 1) g.drawPixel(x + i, y + j, c);
}
enum SudokuButton { SB_NONE = 0, SB_PENCIL = 10, SB_HINT = 11 };   // 1-9: that number
inline int sudokuButton(int x, int y) {
  if (x >= 190 && x < 314 && y >= 45 && y < 141) return lo(2, (y - 45) / 32) * 3 + lo(2, (x - 190) / 41) + 1;
  if (x >= 254 && y >= 141 && y < 176) return SB_PENCIL;
  if (x >= 190 && y >= 176 && y < 217) return SB_HINT;
  return SB_NONE;
}
struct SudokuShow { int sel = 40; bool pencil = false; uint32_t ms = 0; int xp = 0; bool record = false; };
inline void sudoku(GX& g, const Theme& t, const sudokucore::Game& s, const SudokuShow& v) {
  using namespace sudokucore;
  const Ink p(t);
  char b[24];
  screen(g, t, "Burrow Sudoku", levelName(s.level));
  const int here = s.value[v.sel];
  for (int c = 0; c < 81; c++) {
    const int x = QX + c % 9 * QC, y = QY + c / 9 * QC;
    const bool on = c == v.sel, near = c / 9 == v.sel / 9 || c % 9 == v.sel % 9 || boxOf(c) == boxOf(v.sel);
    const bool same = here && s.value[c] == here && !on;
    const C bg = on ? p.active : same ? mix(p.card, p.accent, .30f) : near ? mix(p.card, p.accent, .10f) : p.card;
    g.fillRect(x, y, QC - 1, QC - 1, bg);
    if (s.value[c]) { b[0] = (char)('0' + s.value[c]); b[1] = 0; type(g, x, y + 4, QC, Head, b, s.clash(c) ? coral : s.given[c] ? white : p.accent, bg, Centre); }
    else if (s.notes[c]) for (int k = 1; k <= 9; k++) if (s.notes[c] >> k & 1) tiny(g, x + 2 + (k - 1) % 3 * 5, y + 1 + (k - 1) / 3 * 6, k, fog);
    if (on) { g.drawRect(x, y, QC - 1, QC - 1, p.accent); g.drawRect(x + 1, y + 1, QC - 3, QC - 3, p.accent); }
  }
  for (int k = 0; k <= 9; k += 3) {
    g.fillRect(QX + k * QC - 1, QY - 1, k % 9 ? 2 : 1, 172, p.accent);
    g.fillRect(QX - 1, QY + k * QC - 1, 172, k % 9 ? 2 : 1, p.accent);
  }
  for (int i = 1; i <= 9; i++) {
    const int x = 192 + (i - 1) % 3 * 41, y = 45 + (i - 1) / 3 * 32;
    const bool all = s.count(i) >= 9, on = here == i && !all;
    const C bg = on ? p.active : p.card;
    panel(g, x, y, 38, 29, on ? p.accent : p.line, bg, on);
    b[0] = (char)('0' + i); b[1] = 0;
    type(g, x, y + 9, 38, Head, b, all ? mix(p.card, fog, .35f) : v.pencil ? p.accent : white, bg, Centre);
  }
  panel(g, 192, 143, 59, 30, p.line, p.card);
  const unsigned m = s.seconds / 60;
  if (m < 100) snprintf(b, sizeof b, "%u:%02u", m, (unsigned)(s.seconds % 60)); else snprintf(b, sizeof b, "%uh%02u", m / 60, m % 60);
  type(g, 193, 153, 57, Head, b, white, p.card, Centre);
  panel(g, 254, 143, 58, 30, v.pencil ? p.accent : p.line, v.pencil ? p.active : p.card, v.pencil);
  type(g, 255, 154, 56, Tag, pick("Pencil", "N pencil"), v.pencil ? p.accent : fog, v.pencil ? p.active : p.card, Centre);
  panel(g, 192, 178, 120, 36, p.line, p.card);
  for (int i = 0; i < 3; i++) carrot(g, 209 + i * 18, 197, 1, i < s.hints ? orange : p.line);
  snprintf(b, sizeof b, keypad ? "H %u hint%s" : "%u hint%s", s.hints, s.hints == 1 ? "" : "s");
  type(g, 256, 192, 54, Tag, b, s.hints ? gold : fog, p.card, Centre);
  if (s.done) {
    char l[48];
    int k = snprintf(l, sizeof l, "%s in %u:%02u", levelName(s.level), m, (unsigned)(s.seconds % 60));
    if (v.xp) snprintf(l + k, sizeof l - k, "    +%d XP", v.xp);
    card(g, t, v.record ? "FASTEST YET!" : "SOLVED!", l, pick("Tap for another", "Center for another"), gold, v.ms);
  }
  foot(g, t, pick("Tap a square, then a number", "Arrows move   type a number"), "Saves itself");
}
struct SudokuMenu { bool have = false; char going[32] = ""; char best[3][20] = {"", "", ""}; };
inline void sudokuStart(GX& g, const Theme& t, const SudokuMenu& m, int focus, uint32_t ms) {
  const Ink p(t);
  screen(g, t, "Burrow Sudoku", "One answer each");
  g.setClipRect(0, 43, 136, 171);
  rmface::figure(g, t, ms, 1, -18, 70);
  g.clearClipRect();
  static const char* const N[] = {"Go on", "Easy", "Medium", "Hard"};
  for (int i = m.have ? 0 : 1; i < 4; i++) {
    const int y = 50 + (m.have ? i : i - 1) * 41;
    const bool on = i == focus;
    const C bg = on ? p.active : p.card;
    panel(g, 140, y, 172, 37, on ? p.accent : p.line, bg, on);
    type(g, 152, y + 7, 150, Head, N[i], on ? p.accent : white, bg);
    type(g, 152, y + 22, 152, Text, i ? m.best[i - 1] : m.going, i ? fog : mint, bg);
  }
  g.fillRect(0, 214, 320, 4, p.bg);
  foot(g, t, pick("Tap one to play", "Arrows move   Center plays"), "Saves itself");
}

// ---- mesh rain ------------------------------------------------------------------------------------
constexpr int COLUMN[raincore::DROPS] = {14, 36, 84, 226, 274, 300};
struct RainShow {
  uint32_t ms = 0;
  int perk = 0;                     // ms left with his ears up
  bool sleepy = false;
  int picked = -1;                  // a drop
  bool card = false;
  char name[40] = "", line1[40] = "", line2[48] = "";   // who the card is about
  char says[40] = "";               // "" : nothing
  char right[24] = "";
};
inline C rainColour(const Theme& t, const Ink& p) {
  const int id = rabbitScene(t.scene) ? t.scene - SCENE_NEONRABBIT : 0;
  static constexpr C S[] = {0, 0, 0, lilac, gold, mint, gold, rose, white};
  return id < 3 ? p.accent : S[id];
}
inline C messageColour(const Theme& t) {           // gold, but white where gold is the theme's own
  const int id = rabbitScene(t.scene) ? t.scene - SCENE_NEONRABBIT : 0;
  return id == 4 || id == 6 ? white : gold;
}
// What falls with a strong name on a holiday: a bat, a leaf, a snowflake, a firework, a petal.
inline void motif(GX& g, int id, int x, int y, C c, int k) {
  auto burst = [&](C l) {
    static const int8_t D[8][2] = {{2, 0}, {1, 1}, {0, 2}, {-1, 1}, {-2, 0}, {-1, -1}, {0, -2}, {1, -1}};
    for (auto& d : D) g.drawLine(x + d[0] * 2, y + d[1] * 2, x + d[0] * 3 + (d[0] > 0) - (d[0] < 0), y + d[1] * 3 + (d[1] > 0) - (d[1] < 0), l);
  };
  switch (id) {
    case 3: g.fillTriangle(x - 6, y - 2, x, y + 2, x - 3, y + 3, c); g.fillTriangle(x + 6, y - 2, x, y + 2, x + 3, y + 3, c); g.fillRect(x - 1, y - 2, 3, 5, c); break;
    case 4: g.fillEllipse(x, y, 4, 3, k & 1 ? orange : rgb565(0xd8452e)); g.drawLine(x - 6, y + 4, x + 3, y - 2, rgb565(0x7a2d16)); break;
    case 5: g.drawFastHLine(x - 3, y, 7, white); g.drawFastVLine(x, y - 3, 7, white); g.drawPixel(x - 2, y - 2, white); g.drawPixel(x + 2, y + 2, white); g.drawPixel(x - 2, y + 2, white); g.drawPixel(x + 2, y - 2, white); break;
    case 6: burst(k & 1 ? gold : rose); break;
    case 8: burst(k % 3 == 0 ? coral : k % 3 == 1 ? white : blue); break;
    case 7: g.fillRect(x - 3, y - 1, 3, 3, rose); g.fillRect(x + 1, y - 1, 3, 3, rose); g.fillRect(x - 1, y - 3, 3, 3, rose); g.fillRect(x - 1, y + 1, 3, 3, rose); g.fillRect(x - 1, y - 1, 3, 3, gold); break;
    default: break;
  }
}
inline void rain(GX& g, const Theme& t, const raincore::Rain& r, const RainShow& v, const uint16_t* scene) {
  using namespace raincore;
  const Ink p(t);
  const int id = rabbitScene(t.scene) ? t.scene - SCENE_NEONRABBIT : 0;
  if (scene) g.pushImage(0, 18, 320, 196, (const lgfx::swap565_t*)(scene + 320 * 18), lgfx::swap565_t(0xffff));
  else rmface::backdrop(g, t, nullptr, 2);
  rmface::ambient(g, t, v.ms);
  g.setClipRect(0, TOP, 320, BOTTOM - TOP);
  const C own = rainColour(t, p), yours = messageColour(t);
  static const char CODE[] = "0A7F3C9E1B5D";
  // Two faint columns of plain code, so an empty mesh still rains a little.
  for (int k = 0; k < 2; k++) {
    const int x = k ? 252 : 58, y = (int)((v.ms / 28 + k * 150) % 300) - 60;
    for (int i = 0; i < 5; i++) { const char c[2] = {CODE[(i * 5 + k * 3 + v.ms / 400) % 12], 0}; rmface::pixels(g, x, y + i * STEP, c, mix(own, night, .55f), 1, 0); }
  }
  for (int i = 0; i < DROPS; i++) {
    const Drop& d = r.drop[i];
    if (d.node < 0) continue;
    const int x = COLUMN[i], y = (int)d.y, end = y + d.len * STEP;
    const C body = d.gold ? yours : mix(own, night, d.tone == 0 ? .38f : d.tone == 1 ? .14f : 0.f);
    for (int k = 1; k <= 3; k++) if (y - k * STEP > TOP - 8) { const char c[2] = {CODE[(k * 7 + i + v.ms / 300) % 12], 0}; rmface::pixels(g, x, y - k * STEP, c, mix(body, night, .35f + k * .13f), 1, 0); }
    for (int k = 0; k < d.len; k++) { const char c[2] = {d.text[k], 0}; rmface::pixels(g, x, y + k * STEP, c, k == d.len - 1 && !d.gold ? white : body, 1, 1); }
    if (d.tone == 2 && end > TOP) { if (d.gold) carrot(g, x + 2, end + 9, 1, id == 4 || id == 6 ? white : orange); else motif(g, id, x + 2, end + 7, own, i); }
    if (i == v.picked) { g.drawRoundRect(x - 5, y - 5, 15, d.len * STEP + 8, 3, p.accent); g.drawRoundRect(x - 6, y - 6, 17, d.len * STEP + 10, 4, night); }
  }
  g.clearClipRect();
  rmface::figure(g, t, v.ms, v.sleepy ? 0 : v.perk ? 3 : 1, v.perk ? 3 : 0, 160);
  g.fillRect(0, 214, 320, 4, p.bar);
  // The way back, where every page has it (the M9 has a key for it).
  if (!keypad) g.fillRoundRect(5, 21, 20, 18, 4, mix(night, own, .12f));
  if (!keypad) for (int i = 0; i < 6; i++) { g.fillRect(11 + i, 29 - i, 2, 2, p.accent); g.fillRect(11 + i, 29 + i, 2, 2, p.accent); }
  if (v.says[0] && !v.card) {
    const int w = length(Tag, v.says) + 18;
    panel(g, 160 - w / 2, 190, w, 18, p.accent, p.card); type(g, 161 - w / 2, 195, w - 2, Tag, v.says, white, p.card, Centre);
  }
  if (v.card) {
    panel(g, 70, 150, 180, 56, p.accent, p.card, true);
    rmui::label(g, 80, 157, 160, Head, v.name, white, p.card);
    type(g, 80, 175, 162, Text, v.line1, fog, p.card);
    rmui::label(g, 80, 189, 162, Text, v.line2, fog, p.card);
  }
  foot(g, t, v.card ? pick("Tap away to close", "Center or Back closes") : pick("Tap a name to see who", "Arrows pick   Center opens"), v.right);
}

// ---- ringtones ------------------------------------------------------------------------------------
struct RingRow { const char* name; char detail[48]; char use[20]; bool own, playing, make; };
constexpr int RR_H = 35, RR_N = 5, RR_Y = 43;
inline void ringRow(GX& g, const Theme& t, int slot, const RingRow& r, bool on, uint32_t ms, bool picking) {
  const Ink p(t);
  const int y = RR_Y + slot * RR_H;
  const C bg = on ? p.active : p.card;
  panel(g, 5, y, 309, RR_H - 3, on ? p.accent : p.line, bg, on);
  const C c = r.make ? mint : r.own ? p.accent : lilac;
  if (r.make) { g.fillRect(18, y + 9, 3, 14, c); g.fillRect(13, y + 14, 13, 3, c); }
  else noteMark(g, 12, y + 9, c);
  type(g, 36, y + 6, 170, Tag, r.name, on ? p.accent : white, bg);
  type(g, 36, y + 19, 176, Text, r.detail, fog, bg);
  int right = 304;
  if (!keypad && !picking && !r.make) { for (int k = 0; k < 3; k++) g.fillCircle(286 + k * 6, y + 16, 1, p.accent); right = 276; }
  if (r.playing) for (int k = 0; k < 9; k++) {
    const int h = 3 + (int)((k * 7 + ms / 90 * (k % 3 + 2)) % 14);
    g.fillRect(right - 46 + k * 5, y + 24 - h, 3, h, p.accent);
  } else if (r.use[0]) {
    const int w = length(Tag, r.use) + 12;
    chip(g, right - w, y + 8, w, r.use, mint, bg);
  }
}

// The composer. Keys: the letters are the notes, the arrows move and tune.
struct ComposerShow { const ringcore::Tune* t; int cur; int len, oct; bool dot; int playing; uint32_t ms; bool dirty; };   // cur: 0..n, before that note; playing: a note or -1
enum ComposerHit : uint8_t { CH_NONE, CH_KEY, CH_LEN = 20, CH_DOT = 30, CH_REST, CH_DEL, CH_OCT_DOWN, CH_OCT_UP, CH_PLAY, CH_ROLL = 40, CH_MORE };
constexpr int KEYS_Y = 128, KEYS_H = 58, KEY_W = 30, KEYS_X = 8;
constexpr int BLACK[5][2] = {{0, 2}, {1, 4}, {3, 7}, {4, 9}, {5, 11}};       // after which white key, which pitch
constexpr int WHITE[7] = {1, 3, 5, 6, 8, 10, 12};
// Where a touch lands. CH_KEY + a pitch (1-12), CH_LEN + a length, CH_ROLL: the picture of the tune.
inline int composerHit(int x, int y) {
  if (y >= 42 && y < 106) return CH_ROLL;
  if (y >= KEYS_Y - 4 && y < KEYS_Y + KEYS_H + 2 && x >= KEYS_X && x < KEYS_X + 7 * KEY_W) {
    if (y < KEYS_Y + 34) for (auto& b : BLACK) { const int bx = KEYS_X + (b[0] + 1) * KEY_W - 10; if (x >= bx && x < bx + 20) return CH_KEY + b[1] - 1; }
    return CH_KEY + WHITE[(x - KEYS_X) / KEY_W] - 1;
  }
  if (x >= 222 && y >= KEYS_Y - 4 && y < KEYS_Y + 28) return x < 252 ? CH_OCT_DOWN : x >= 284 ? CH_OCT_UP : CH_NONE;
  if (x >= 222 && y >= KEYS_Y + 28 && y < KEYS_Y + KEYS_H + 2) return x < 272 ? CH_PLAY : CH_MORE;
  if (y >= 188 && y < 218) { if (x < 188) return CH_LEN + bound((x - 8) / 30, 0, 5); if (x < 216) return CH_DOT; if (x < 262) return CH_REST; return CH_DEL; }
  return CH_NONE;
}
inline void composer(GX& g, const Theme& t, const ComposerShow& v) {
  using namespace ringcore;
  const Ink p(t);
  const Tune& u = *v.t;
  char b[48];
  snprintf(b, sizeof b, "%u bpm   %d/%d", (unsigned)u.bpm, u.n, NOTES_MAX);
  screen(g, t, u.name[0] ? u.name : "New ringtone", b);
  // The tune as a picture: left to right in time, up in pitch. The cursor stays in view.
  constexpr int X0 = 8, WIDE = 304, RY = 46, RH = 58;
  panel(g, X0, RY, WIDE, RH, p.line, night);
  int low = 24, high = 25;
  for (int i = 0; i < u.n; i++) if (u.note[i].pitch) {
    const int k = (u.note[i].oct - OCT_LOW) * 12 + u.note[i].pitch - 1;
    if (low == 24 && high == 25) low = high = k; else { low = lo(low, k); high = hi(high, k); }
  }
  if (high - low < 11) { const int mid = (low + high) / 2; low = mid - 5; high = mid + 6; }
  auto wide = [&](const Note& n) { return hi(9, (32 >> n.len) * (n.dot ? 3 : 2) / 2 + 6); };
  int at = 0, curX = 0;
  const int focus = v.playing >= 0 ? v.playing : v.cur;
  for (int i = 0; i < u.n; i++) { if (i == focus) curX = at; at += wide(u.note[i]) + 2; }
  if (focus >= u.n) curX = at;
  const int shiftX = bound(curX - WIDE / 2, 0, hi(0, at + 24 - WIDE));
  g.setClipRect(X0 + 2, RY + 2, WIDE - 4, RH - 4);
  for (int k = 0; k <= 4; k++) g.drawFastHLine(X0 + 2, RY + 7 + k * 11, WIDE - 4, mix(night, p.line, .55f));
  if (!u.n) type(g, X0 + 4, RY + 18, WIDE - 8, Head, "Your tune starts here", white, night, Centre);
  if (!u.n) type(g, X0 + 4, RY + 34, WIDE - 8, Text, pick("Tap a key below, or type c d e f g a b", "Type c d e f g a b"), fog, night, Centre);
  int x = X0 + 8 - shiftX;
  for (int i = 0; i <= u.n; i++) {
    if (i == v.cur && v.playing < 0 && u.n) g.fillRect(x - 2, RY + 3, 1, RH - 6, p.accent);
    if (i == u.n) break;
    const Note& n = u.note[i];
    const int w = wide(n);
    const bool lit = i == v.playing || (v.playing < 0 && i == v.cur - 1);         // the one just before the cursor is the one the arrows tune
    if (n.pitch) {
      const int k = (n.oct - OCT_LOW) * 12 + n.pitch - 1, y = RY + RH - 11 - (k - low) * (RH - 16) / (high - low);
      const C c = lit ? white : pieceColour(p, n.pitch % 7);
      g.fillRect(x, y, w, 5, c); g.fillRect(x, y, w, 1, mix(c, white, .5f));
      if (n.dot) g.fillRect(x + w - 2, y - 4, 2, 2, c);
    } else { g.drawFastHLine(x + 2, RY + RH / 2, w - 4, lit ? white : p.line); g.drawFastHLine(x + 2, RY + RH / 2 + 1, w - 4, lit ? white : p.line); }
    x += w + 2;
  }
  g.clearClipRect();
  // The same as text, the way a Nokia showed it, the note at the cursor in the middle.
  const int sel = v.playing >= 0 ? v.playing : v.cur - 1;
  auto wordOf = [&](int i, char* o) { const Note& n = u.note[i]; if (n.pitch) snprintf(o, 16, "%d%s%s%d", 1 << n.len, n.dot ? "." : "", pitchName(n.pitch), n.oct); else snprintf(o, 16, "%d%s-", 1 << n.len, n.dot ? "." : ""); };
  g.fillRect(8, 107, 304, 17, p.bg);
  if (u.n) {
    const int mid = bound(sel, 0, u.n - 1);
    char o[24];
    wordOf(mid, o);
    const int w = length(Head, o) + 12;
    box(g, 160 - w / 2, 107, w, 16, p.active);
    type(g, 160 - w / 2, 110, w, Head, o, p.accent, p.active, Centre);
    int xl = 160 - w / 2 - 8, xr = 160 + w / 2 + 8;
    for (int i = mid - 1; i >= 0; i--) { wordOf(i, o); const int k = length(Tag, o); if (xl - k < 8) break; type(g, xl - k, 111, k + 1, Tag, o, fog, p.bg); xl -= k + 9; }
    for (int i = mid + 1; i < u.n; i++) { wordOf(i, o); const int k = length(Tag, o); if (xr + k > 312) break; type(g, xr, 111, k + 1, Tag, o, fog, p.bg); xr += k + 9; }
  }
  // A piano, one octave.
  const int down = v.playing >= 0 ? u.note[v.playing].pitch : 0;
  static const char* const LETTER[] = {"C", "D", "E", "F", "G", "A", "B"};
  for (int i = 0; i < 7; i++) {
    const int kx = KEYS_X + i * KEY_W;
    const C c = down == WHITE[i] ? p.accent : rgb565(0xe9e6f5);
    g.fillRoundRect(kx, KEYS_Y, KEY_W - 1, KEYS_H, 3, c);
    type(g, kx, KEYS_Y + KEYS_H - 14, KEY_W, Head, LETTER[i], night, c, Centre);
  }
  for (auto& k : BLACK) g.fillRoundRect(KEYS_X + (k[0] + 1) * KEY_W - 9, KEYS_Y, 17, 34, 2, down == k[1] ? p.accent : night);
  // Octave, play, more.
  panel(g, 224, KEYS_Y, 88, 26, p.line, p.card);
  type(g, 226, KEYS_Y + 8, 26, Head, "-", p.accent, p.card, Centre); type(g, 284, KEYS_Y + 8, 26, Head, "+", p.accent, p.card, Centre);
  snprintf(b, sizeof b, "Oct %d", v.oct); type(g, 250, KEYS_Y + 9, 36, Tag, b, white, p.card, Centre);
  const bool on = v.playing >= 0;
  panel(g, 224, KEYS_Y + 30, 46, 28, on ? coral : mint, mix(p.card, on ? coral : mint, .2f));
  if (on) g.fillRect(242, KEYS_Y + 39, 10, 10, coral); else g.fillTriangle(241, KEYS_Y + 37, 241, KEYS_Y + 51, 253, KEYS_Y + 44, mint);
  panel(g, 273, KEYS_Y + 30, 39, 28, p.line, p.card);
  type(g, 274, KEYS_Y + 40, 37, Tag, "More", p.accent, p.card, Centre);
  static const char* const LEN[] = {"1", "1/2", "1/4", "1/8", "1/16", "1/32"};
  for (int i = 0; i < 6; i++) { const bool k = i == v.len; panel(g, 8 + i * 30, 191, 28, 23, k ? p.accent : p.line, k ? p.active : p.card); type(g, 9 + i * 30, 199, 26, Tag, LEN[i], k ? p.accent : fog, k ? p.active : p.card, Centre); }
  panel(g, 190, 191, 24, 23, v.dot ? p.accent : p.line, v.dot ? p.active : p.card); g.fillRect(200, 201, 4, 4, v.dot ? p.accent : fog);
  panel(g, 218, 191, 42, 23, p.line, p.card); type(g, 219, 199, 40, Tag, "Rest", fog, p.card, Centre);
  panel(g, 264, 191, 48, 23, p.line, p.card); type(g, 265, 199, 46, Tag, "Delete", coral, p.card, Centre);
  foot(g, t, pick("Type a-g   Roll: move, tune", "a-g notes  r rest  k l length"), pick("Space plays", "Space plays"));
}

// ---- the Bunny signal -----------------------------------------------------------------------------
inline void signal(GX& g, const Theme& t, const char* who, bool ringing, int focus, uint32_t ms) {
  const C dark = rgb565(0x5e0718);
  g.fillRect(0, 0, 320, 240, dark);
  g.setClipRect(0, 0, 320, 174);
  const int beat = (int)(ms / 40 % 22);
  for (int r = 214 + beat; r > 40; r -= 22) g.fillCircle(160, 110, r, mix(dark, red, bound(190 - r, 0, 150) / 150.f));
  if (ringing) for (int i = 0; i < 3; i++) if ((int)(ms / 180 % 4) >= i) for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; k++) {
    const int r = 74 + i * 18 + k;
    for (int y = -30; y <= 30; y++) g.drawPixel(160 + s * (int)sqrtf((float)(r * r - y * y)), 118 + y, white);   // sound, both sides
  }
  rmface::figure(g, t, ms, 3, ringing ? (int)(ms / 150 % 2) * 2 : 0, 160, 1);
  g.clearClipRect();
  g.fillRect(0, 0, 320, 34, red); g.drawFastHLine(0, 34, 320, white);
  rmface::pixels(g, 82, 10, "BUNNY SIGNAL!", white, 2, 1);
  g.fillRect(0, 174, 320, 66, night); g.drawFastHLine(0, 174, 320, white);
  char l[72];
  snprintf(l, sizeof l, "%s set off your secret phrase", who);
  if (rmui::printable(l) && length(Head, l) <= 304) type(g, 8, 183, 304, Head, l, white, night, Centre);
  else rmui::label(g, 8, 183, 304, Tag, l, white, night, Centre);
  const char* const A = "On my way!";
  const char* const B = ringing ? "Stop the siren" : "Close";
  for (int i = 0; i < 2; i++) {
    const C c = i ? white : mint, bg = i == focus ? mix(night, c, .32f) : mix(night, c, .08f);
    panel(g, 14 + i * 152, 203, 140, 29, i == focus ? c : mix(night, c, .5f), bg, i == focus);
    type(g, 18 + i * 152, 213, 132, Tag, i ? B : A, c, bg, Centre);
  }
}
} }  // namespace burrow::ui
#endif
