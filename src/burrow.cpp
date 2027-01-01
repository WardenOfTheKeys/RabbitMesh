// RabbitMesh "The Burrow" on the T-Deck and ThinkNode M9 (see burrow.h).
#include "burrow.h"
#include <Preferences.h>
#include "bricks.h"
#include <esp_heap_caps.h>
#include "app.h"
#include "backlight.h"    // the idle dimmer: a game holds while the screen is dark
#include "audio_jingle.h"
#include "ui.h"
#include "bunny.h"
#include "rain.h"
#include "ringtones.h"
#include "warren.h"
#include "burrow_draw.h"

#if RM_SYSTEM_UI
namespace burrow {

// ---- what's kept ----------------------------------------------------------------------------------
// "rm-game", beside Burrow Breaker's best and the sound setting they share.
static uint32_t s_snakeBest = 0, s_blocksBest = 0, s_solved = 0;
static uint32_t s_fastest[sudokucore::LEVELS] = {0, 0, 0};
static bool s_sound = true, s_loaded = false;
static sudokucore::Game s_sudoku;

static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-game", true)) return;
  s_snakeBest = p.getULong("snake", 0);
  s_blocksBest = p.getULong("blocks", 0);
  s_solved = p.getULong("solved", 0);
  s_sound = p.getBool("sound", true);
  if (p.getBytesLength("fast") == sizeof s_fastest) p.getBytes("fast", s_fastest, sizeof s_fastest);
  if (p.getBytesLength("sudoku") == sizeof s_sudoku) p.getBytes("sudoku", &s_sudoku, sizeof s_sudoku);
  if (!s_sudoku.sane()) s_sudoku = sudokucore::Game();
  p.end();
}
template <class F> static void keep(F write) {
  Preferences p;
  if (!p.begin("rm-game", false)) return;
  write(p);
  p.end();
}
static void toggleSound() {
  // Burrow Breaker has the same switch: read it afresh, in case it was changed there.
  s_sound = !s_sound;
  keep([](Preferences& p) { p.putBool("sound", s_sound); });
  nav.toast(s_sound ? "sound on" : "sound off", 1200);
}
static void readSound() {
  Preferences p;
  if (p.begin("rm-game", true)) { s_sound = p.getBool("sound", true); p.end(); }
}

// Short sounds: the player starts the speaker for each, and one asked for while another plays is
// skipped, so nothing here can hold up a message's.
static const ToneStep EAT[] = {{740, 24}, {1175, 34}};
static const Jingle EAT_J = {"bw-eat", EAT, 2, WAVE_TRIANGLE, false};
static const ToneStep GOLD[] = {{988, 45}, {1319, 45}, {1760, 80}};
static const Jingle GOLD_J = {"bw-gold", GOLD, 3, WAVE_TRIANGLE, false};
static const ToneStep LAND[] = {{196, 18}};
static const Jingle LAND_J = {"bw-land", LAND, 1, WAVE_SQUARE, false};
static const ToneStep ROW[] = {{660, 45}, {990, 70}};
static const Jingle ROW_J = {"bw-row", ROW, 2, WAVE_TRIANGLE, false};
static const ToneStep FOUR[] = {{784, 60}, {988, 60}, {1175, 60}, {1568, 150}};
static const Jingle FOUR_J = {"bw-four", FOUR, 4, WAVE_TRIANGLE, true};
static const ToneStep DONE[] = {{784, 90}, {1047, 90}, {1319, 90}, {1568, 200}};
static const Jingle DONE_J = {"bw-done", DONE, 4, WAVE_TRIANGLE, true};
static const ToneStep OVER[] = {{440, 110}, {349, 110}, {262, 220}};
static const Jingle OVER_J = {"bw-over", OVER, 3, WAVE_TRIANGLE, false};
static void sound(const Jingle& j) { if (s_sound) jingle.playSmall(&j); }

// The scene behind a game, unpacked once (150 KB of PSRAM) and only again when the theme changes.
class Backdrop {
public:
  ~Backdrop() { if (_px) heap_caps_free(_px); }
  const uint16_t* get(Canvas& g, const Theme& t, int dark) {
    if (!_tried) { _tried = true; _px = (uint16_t*)heap_caps_malloc(320 * 240 * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT); }
    if (!_px) return nullptr;
    if (_scene != t.scene) { _scene = t.scene; rmface::backdrop(g, t, _px, dark); }
    return _px;
  }
private:
  uint16_t* _px = nullptr;
  int _scene = -1;
  bool _tried = false;
};

// ---- a game's screen ------------------------------------------------------------------------------
// What the three share: time that stops with the screen, all the keys, no accidental swipe back.
class GameView : public View {
public:
  GameView() { load(); readSound(); _last = millis(); }
  void tick() override {
    const uint32_t now = millis();
    uint32_t el = now - _last;
    _last = now;
    if (dimmer.asleep()) { hold(); return; }
    if (el > 100) el = 100;                        // a slow pass of the loop: don't jump
    _ms += el;
    run(el);
    if (now - _drawn >= 33 && moving()) { _drawn = now; dirty = true; }
  }
  void resume() override { hold(); _last = millis(); dirty = true; }
  bool wantsAllKeys() override { return true; }
  bool coasts() override { return false; }
  bool swipeBack() override { return false; }       // swipes are the game's: the header's "<" leaves
  void rotate(int d) override { roll(d, 0); }
protected:
  virtual void run(uint32_t ms) = 0;
  virtual void hold() = 0;                          // pause: the screen went dark, something came over it, or it's left
  virtual bool moving() const { return true; }
  uint32_t _ms = 0;
private:
  uint32_t _last = 0, _drawn = 0;
};

// ---- Carrot Snake ---------------------------------------------------------------------------------
// The game itself outlives its screen: left and opened again, it's there, paused.
static snakecore::Game s_snake;
class SnakeView : public GameView {
public:
  SnakeView() { if (!s_snake.len) { s_snake.seed(esp_random()); s_snake.newGame(); } else if (s_snake.state == snakecore::OVER || s_snake.state == snakecore::WON) s_snake.newGame(); }
  ~SnakeView() override { s_snake.pause(); }
  void draw(Canvas& g) override { ui::snake(g, nav.theme(), s_snake, s_snakeBest, _record, _xp, _ms); }
  bool roll(int dx, int dy) override {
    if (s_snake.state == snakecore::PAUSED) s_snake.press();     // an arrow goes on, too
    if (abs(dx) >= abs(dy)) s_snake.steer(dx > 0 ? 1 : dx < 0 ? -1 : 0, 0); else s_snake.steer(0, dy > 0 ? 1 : -1);
    dirty = true;
    return true;
  }
  void press() override { _record = false; _xp = 0; s_snake.press(); dirty = true; }
  void key(char c) override {
    switch (tolower((unsigned char)c)) {
      case 'a': case 'j': roll(-1, 0); break;
      case 'd': case 'l': roll(1, 0); break;
      case 'w': case 'i': roll(0, -1); break;
      case 'x': case 'k': roll(0, 1); break;
      case 's': toggleSound(); break;
      case 'p': if (s_snake.state == snakecore::PLAY || s_snake.state == snakecore::PAUSED) press(); break;
      case ' ': case '\n': case '\r': press(); break;
    }
    dirty = true;
  }
  bool touch(const TouchEvent& e) override {
    if (e.type == TouchEvent::Down) { _x = e.x; _y = e.y; return true; }
    if (e.type == TouchEvent::Drag) {                 // turns as soon as the finger has gone far enough, and again after a corner
      const int dx = e.x - _x, dy = e.y - _y;
      if (abs(dx) < 16 && abs(dy) < 16) return true;
      if (s_snake.state == snakecore::PLAY || s_snake.state == snakecore::READY) { if (abs(dx) > abs(dy)) roll(dx, 0); else roll(0, dy); }
      _x = e.x; _y = e.y;
      return true;
    }
    if (e.type == TouchEvent::Tap && e.y >= ui::TOP_Y) press();
    return true;
  }
protected:
  void hold() override { if (s_snake.state == snakecore::PLAY) { s_snake.pause(); dirty = true; } }
  void run(uint32_t ms) override {
    s_snake.tick(ms);
    const uint8_t e = s_snake.events;
    s_snake.events = 0;
    if (e & snakecore::E_OVER) {
      _record = s_snake.score > s_snakeBest;
      if (_record) { s_snakeBest = s_snake.score; keep([](Preferences& p) { p.putULong("snake", s_snakeBest); }); }
      _xp = warren::addPlayXp(s_snake.score > 20 ? 20 : s_snake.score);
      sound(_record || s_snake.state == snakecore::WON ? DONE_J : OVER_J);
    } else if (e & snakecore::E_GOLD) sound(GOLD_J);
    else if (e & snakecore::E_ATE) sound(EAT_J);
  }
private:
  bool _record = false;
  int _xp = 0, _x = 0, _y = 0;
};

// ---- Burrow Blocks --------------------------------------------------------------------------------
static blockscore::Game s_blocks;
static bool s_blocksMade = false;
class BlocksView : public GameView {
public:
  BlocksView() { if (!s_blocksMade || s_blocks.state == blockscore::OVER) { s_blocksMade = true; s_blocks.seed(esp_random()); s_blocks.newGame(); } }
  ~BlocksView() override { s_blocks.pause(); }
  void draw(Canvas& g) override {
    _show.best = s_blocksBest; _show.ms = _ms;
    ui::blocks(g, nav.theme(), s_blocks, _show, _scene.get(g, nav.theme(), 7));
  }
  bool roll(int dx, int dy) override {
    if (still()) return true;                         // only a tap or the center starts and goes on
    const int s = dx > 0 ? 1 : -1;
    for (int i = 0; i < abs(dx) && i < 5; i++) s_blocks.move(s);
    if (dy < 0) s_blocks.turn();
    for (int i = 0; i < dy && i < 3; i++) s_blocks.down();
    dirty = true;
    return true;
  }
  // The trackball's click turns; the M9's center drops (it arrives as Enter).
  void press() override { if (still()) go(); else s_blocks.turn(); dirty = true; }
  void key(char c) override {
    switch (tolower((unsigned char)c)) {
      case ' ': case '\n': case '\r': if (still()) go(); else s_blocks.drop(); break;
      case 'p': if (s_blocks.state == blockscore::OVER) break; if (still()) go(); else s_blocks.pause(); break;
      case 's': toggleSound(); break;
      default: if (still()) break;
        switch (tolower((unsigned char)c)) {
          case 'a': case 'j': s_blocks.move(-1); break;
          case 'd': case 'l': s_blocks.move(1); break;
          case 'w': case 'i': s_blocks.turn(); break;
          case 'q': case 'u': s_blocks.turn(-1); break;
          case 'x': case 'k': s_blocks.down(); break;
        }
    }
    dirty = true;
  }
  bool touch(const TouchEvent& e) override {
    switch (e.type) {
      case TouchEvent::Down: _x = e.x; _y = e.y; _fell = false; break;
      case TouchEvent::Drag: {
        if (still()) break;
        // A column for every 14 px sideways; down only when the finger clearly goes down.
        int n = (e.x - _x) / 14;
        if (n) { for (int i = 0; i < abs(n); i++) s_blocks.move(n > 0 ? 1 : -1); _x += n * 14; _y = e.y; }
        else if (e.y - _y >= 16 && e.y - _y > abs(e.x - _x)) { s_blocks.down(); _y += 16; _fell = true; }
        break;
      }
      case TouchEvent::Swipe: if (!still() && e.dir == 'D') s_blocks.drop(); break;
      case TouchEvent::Tap: if (e.y >= ui::TOP_Y) press(); break;
      default: break;
    }
    dirty = true;
    return true;
  }
protected:
  void hold() override { if (!still()) { s_blocks.pause(); dirty = true; } }
  void run(uint32_t ms) override {
    s_blocks.tick(ms);
    _show.cheer = _show.cheer > ms ? _show.cheer - ms : 0;
    const uint8_t e = s_blocks.takeEvents();
    if (e & blockscore::E_LINE) _show.cheer = e & blockscore::E_FOUR ? 2600 : 900;
    if (e & blockscore::E_OVER) {
      _show.record = s_blocks.score > s_blocksBest;
      if (_show.record) { s_blocksBest = s_blocks.score; keep([](Preferences& p) { p.putULong("blocks", s_blocksBest); }); }
      _show.xp = warren::addPlayXp(s_blocks.lines > 30 ? 30 : s_blocks.lines);
      sound(_show.record ? DONE_J : OVER_J);
    } else if (e & blockscore::E_FOUR) sound(FOUR_J);
    else if (e & blockscore::E_LEVEL) sound(GOLD_J);
    else if (e & blockscore::E_LINE) sound(ROW_J);
    else if (e & blockscore::E_LOCK) sound(LAND_J);
  }
private:
  ui::BlocksShow _show;
  Backdrop _scene;
  int _x = 0, _y = 0;
  bool _fell = false;
  static bool still() { return s_blocks.state == blockscore::READY || s_blocks.state == blockscore::PAUSED || s_blocks.state == blockscore::OVER; }
  void go() { _show.record = false; _show.xp = 0; s_blocks.press(); }
};

// ---- Burrow Sudoku --------------------------------------------------------------------------------
static void keepSudoku() { keep([](Preferences& p) { p.putBytes("sudoku", &s_sudoku, sizeof s_sudoku); }); }

class SudokuView : public GameView {
public:
  SudokuView() { for (int c = 0; c < 81; c++) if (!s_sudoku.value[c]) { _show.sel = c; break; } _keptAt = millis(); }
  ~SudokuView() override { save(); }
  void draw(Canvas& g) override { _show.ms = _ms; ui::sudoku(g, nav.theme(), s_sudoku, _show); }
  bool roll(int dx, int dy) override {
    if (s_sudoku.done) return true;
    const int x = (_show.sel % 9 + dx % 9 + 9) % 9, y = (_show.sel / 9 + dy % 9 + 9) % 9;
    _show.sel = y * 9 + x;
    dirty = true;
    return true;
  }
  void press() override { if (s_sudoku.done) again(); else pencil(); }
  void key(char c) override {
    c = (char)tolower((unsigned char)c);
    if (s_sudoku.done) { if (c == '\n' || c == '\r' || c == ' ') again(); return; }
    // The T-Deck's number keys need its symbol key held: the letters under the numbers do as well.
    static const char* const TOP = "wersdfzxc";
    if (c >= '1' && c <= '9') number(c - '0');
    else if (c == '0') erase();
    else if (c == 'n' || c == ' ' || c == '\n' || c == '\r') pencil();
    else if (c == 'h') hint();
    else if (!rmtools::keypad && c) { const char* at = strchr(TOP, c); if (at) number((int)(at - TOP) + 1); }
    dirty = true;
  }
  // Backspace empties the square; on one already empty (or a given one) it leaves, as elsewhere.
  bool backspace() override {
    if (s_sudoku.done || s_sudoku.given[_show.sel] || (!s_sudoku.value[_show.sel] && !s_sudoku.notes[_show.sel])) return false;
    erase();
    return true;
  }
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap) return true;
    if (s_sudoku.done) { if (e.y >= ui::TOP_Y) again(); return true; }
    if (e.x >= ui::QX && e.x < ui::QX + 171 && e.y >= ui::QY && e.y < ui::QY + 171) { _show.sel = (e.y - ui::QY) / ui::QC * 9 + (e.x - ui::QX) / ui::QC; dirty = true; return true; }
    const int b = ui::sudokuButton(e.x, e.y);
    if (b >= 1 && b <= 9) number(b);
    else if (b == ui::SB_PENCIL) pencil();
    else if (b == ui::SB_HINT) hint();
    dirty = true;
    return true;
  }
protected:
  bool moving() const override { return _ms / 1000 != _shown || (s_sudoku.done && _ms % 200 < 40); }
  void hold() override { save(); }
  void run(uint32_t ms) override {
    if (s_sudoku.done) return;
    _part += ms;
    if (_part >= 1000) { _part -= 1000; s_sudoku.seconds++; _changed = true; dirty = true; }
    _shown = _ms / 1000;
    if (_played && millis() - _keptAt > 60000) save();     // a restart loses a minute at most
  }
private:
  ui::SudokuShow _show;
  uint32_t _part = 0, _shown = 0, _keptAt = 0;
  bool _changed = false, _played = false;
  void save() { _keptAt = millis(); if (!_changed) return; _changed = _played = false; keepSudoku(); }
  void number(int v) {
    if (_show.pencil) { if (!s_sudoku.pencil(_show.sel, v)) return; }
    else if (!s_sudoku.put(_show.sel, v)) { if (s_sudoku.given[_show.sel]) nav.toast("that one came with the puzzle", 1500); return; }
    after();
  }
  void erase() {
    if (s_sudoku.given[_show.sel]) return;
    if (s_sudoku.value[_show.sel]) s_sudoku.put(_show.sel, s_sudoku.value[_show.sel]);
    s_sudoku.notes[_show.sel] = 0;
    after();
  }
  void pencil() { _show.pencil = !_show.pencil; dirty = true; }
  void hint() {
    if (!s_sudoku.hints) { nav.toast("no carrots left: you've got this", 2000); return; }
    if (!s_sudoku.hint(_show.sel)) { nav.toast("pick an empty square first", 1800); return; }
    sound(EAT_J);
    after();
  }
  void after() {
    _changed = _played = true;
    dirty = true;
    if (!s_sudoku.done) return;
    uint32_t& best = s_fastest[s_sudoku.level];
    _show.record = best && s_sudoku.seconds < best;
    if (!best || s_sudoku.seconds < best) best = s_sudoku.seconds;
    s_solved++;
    static const uint8_t XP[] = {15, 25, 40};
    _show.xp = warren::addPlayXp(XP[s_sudoku.level]);
    keep([](Preferences& p) { p.putBytes("fast", s_fastest, sizeof s_fastest); p.putULong("solved", s_solved); });
    save();
    sound(DONE_J);
  }
  void again() { nav.pop(); }                          // back to choosing how hard
};

class SudokuStart : public View {
public:
  SudokuStart() { load(); readSound(); refresh(); }
  void resume() override { refresh(); dirty = true; }
  void tick() override { if (!dimmer.asleep() && millis() - _at >= 100) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override { ui::sudokuStart(g, nav.theme(), _m, _focus, millis()); }
  void rotate(int d) override { _focus = constrain(_focus + d, _m.have ? 0 : 1, 3); dirty = true; }
  bool roll(int dx, int dy) override { rotate(dy ? dy : dx); return true; }
  void press() override { start(_focus); }
  bool wantsAllKeys() override { return true; }
  void key(char c) override {
    c = (char)tolower((unsigned char)c);
    if (c == '\n' || c == '\r' || c == ' ') press();
    else if (c == 'e') start(1); else if (c == 'm') start(2); else if (c == 'h') start(3);
    else if (c == 'g' && _m.have) start(0);
  }
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap || e.x < 136 || e.y < 48) return false;
    const int i = (e.y - 48) / 41 + (_m.have ? 0 : 1);
    if (i > 3) return false;
    _focus = i;
    start(i);
    return true;
  }
private:
  ui::SudokuMenu _m;
  int _focus = 1;
  uint32_t _at = 0;
  void refresh() {
    _m.have = s_sudoku.playing();
    if (_m.have) snprintf(_m.going, sizeof _m.going, "%s, %d squares to go", sudokucore::levelName(s_sudoku.level), s_sudoku.left());
    static const char* const NEW_[] = {"a gentle hop", "takes a carrot or 2", "deep burrow"};
    for (int i = 0; i < 3; i++) {
      if (s_fastest[i]) snprintf(_m.best[i], sizeof _m.best[i], "fastest %lu:%02lu", (unsigned long)(s_fastest[i] / 60), (unsigned long)(s_fastest[i] % 60));
      else strlcpy(_m.best[i], NEW_[i], sizeof _m.best[i]);
    }
    _focus = _m.have ? 0 : _focus < 1 ? 1 : _focus;
  }
  void start(int i) {
    if (i == 0) { nav.push(new SudokuView()); return; }
    if (!s_sudoku.playing()) { fresh((uint8_t)(i - 1)); return; }
    confirm("Start a new one?", "the one you're on will be gone", [i] { fresh((uint8_t)(i - 1)); });
  }
  static void fresh(uint8_t level) {
    s_sudoku.make(level, esp_random());
    keepSudoku();
    nav.push(new SudokuView());
  }
};

// ---- the page -------------------------------------------------------------------------------------
class FrontView : public View {
public:
  FrontView() { load(); refresh(); }
  void resume() override { refresh(); dirty = true; }
  void tick() override {
    if (dimmer.asleep() || millis() - _at < 80) return;
    _at = millis();
    if (++_n % 6 == 0) refresh();                   // a game just left is paused a moment after this shows again
    dirty = true;
  }
  void draw(Canvas& g) override { ui::front(g, nav.theme(), _f, _focus, millis()); }
  void rotate(int d) override { _focus = (_focus + d + ui::CARDS) % ui::CARDS; dirty = true; }
  bool roll(int dx, int dy) override {
    if (dy) _focus = _focus == ui::SIGNAL && dy < 0 ? ui::RAIN : min(_focus + dy * 2, (int)ui::SIGNAL);
    _focus = constrain(_focus + dx, 0, ui::CARDS - 1);
    dirty = true;
    return true;
  }
  void press() override { launch(_focus); }
  bool wantsAllKeys() override { return true; }
  void key(char c) override {
    if (c == '\n' || c == '\r' || c == ' ') { press(); return; }
    if (c >= '1' && c < '1' + ui::CARDS) { _focus = c - '1'; launch(_focus); }
  }
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap) return false;
    for (int i = 0; i < ui::CARDS; i++) {
      int x, y, w, h;
      ui::cardBox(i, x, y, w, h);
      if (e.x >= x && e.x < x + w && e.y >= y && e.y < y + h) { _focus = i; launch(i); return true; }
    }
    return false;
  }
private:
  static int _focus;
  uint8_t _n = 0;
  ui::Front _f;
  uint32_t _at = 0;
  void refresh() {
    memset(&_f, 0, sizeof _f);
    char n[16];
    auto put = [&](int i, const char* s, bool live = false) { strlcpy(_f.stat[i], s, sizeof _f.stat[i]); _f.live[i] = live; };
    if (bricks::best()) snprintf(_f.stat[ui::BREAKER], sizeof _f.stat[0], "Best %s", ui::points(bricks::best(), n)); else put(ui::BREAKER, "Smash servers");
    if (s_snake.state == snakecore::PAUSED && s_snake.len) put(ui::SNAKE, "Paused: go on", true);
    else if (s_snakeBest) snprintf(_f.stat[ui::SNAKE], sizeof _f.stat[0], "Best %s", ui::points(s_snakeBest, n)); else put(ui::SNAKE, "Eat. Grow. Repeat.");
    if (s_blocksMade && s_blocks.state == blockscore::PAUSED) put(ui::BLOCKS, "Paused: go on", true);
    else if (s_blocksBest) snprintf(_f.stat[ui::BLOCKS], sizeof _f.stat[0], "Best %s", ui::points(s_blocksBest, n)); else put(ui::BLOCKS, "Stack them tidy");
    if (s_sudoku.playing()) { snprintf(_f.stat[ui::SUDOKU], sizeof _f.stat[0], "%d to go", s_sudoku.left()); _f.live[ui::SUDOKU] = true; }
    else if (s_solved) snprintf(_f.stat[ui::SUDOKU], sizeof _f.stat[0], "%lu solved", (unsigned long)s_solved); else put(ui::SUDOKU, "Nine by nine");
    put(ui::RAIN, "Who's out there?");
    put(ui::RINGS, ringtones::summary());
    put(ui::SIGNAL, bunny::summary(), bunny::ready());
  }
  static void launch(int i) {
    switch (i) {
      case ui::BREAKER: bricks::open(); break;
      case ui::SNAKE: nav.push(new SnakeView()); break;
      case ui::BLOCKS: nav.push(new BlocksView()); break;
      case ui::SUDOKU: nav.push(new SudokuStart()); break;
      case ui::RAIN: rain::open(); break;
      case ui::RINGS: ringtones::open(); break;
      default: bunny::open(); break;
    }
  }
};
int FrontView::_focus = 0;

void open() { nav.push(new FrontView()); }
const char* tileText() { return "games and fun"; }

}  // namespace burrow
#else
namespace burrow {
void open() { bricks::open(); }
const char* tileText() { return "brick breaker"; }
}  // namespace burrow
#endif
