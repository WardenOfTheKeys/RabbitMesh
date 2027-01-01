// Runs the Burrow's real screens (burrow.cpp, rain.cpp, ringtones.cpp, bunny.cpp) on a computer:
// keys, touches, time, a dark screen, messages and packets, with only the hardware stood in for.
// Then draws every screen in all nine themes. Built by burrow.sh.
#include <cassert>
#include <cstdio>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>
#include "Arduino.h"
#include "themes.h"
#include "touch.h"
#include "audio_jingle.h"
#include "bricks.h"
#include "bunny.h"
#include "burrow.h"
#include "rain.h"
#include "ringtones.h"
#include "burrow_draw.h"
#include "bunny_core.h"
#include "handheld.h"

#include "burrow.inc"
#include "rain.inc"
#include "ringtones.inc"
#include "bunny.inc"

// ---- helpers --------------------------------------------------------------------------------------
static Canvas screen;
static void theme(int i) { nav.t.apply(screen, THEMES[i + 6].palette, THEMES[i + 6].style); nav.t.scene = THEMES[i + 6].scene; }
static void run(int ms, int step = 16) { for (int n = 0; n < ms; n += step) { nowMs += step; nav.tick(); rain::tick(); bunny::tick(); } }
static void touch(TouchEvent::Type ty, int x, int y, int x0 = -1, int y0 = -1, char dir = 0) { TouchEvent e{}; e.type = ty; e.x = x; e.y = y; e.x0 = x0 < 0 ? x : x0; e.y0 = y0 < 0 ? y : y0; e.dir = dir; nav.top()->touch(e); }
static void tap(int x, int y) { touch(TouchEvent::Down, x, y); touch(TouchEvent::Up, x, y); touch(TouchEvent::Tap, x, y); }
static void home() { while (nav.stack.size() > 1) nav.pop(); nav.tick(); }
static void go() { if (rmtools::keypad) nav.top()->key('\n'); else tap(160, 130); }
static bool drawn(const char* what) { (void)what; screen.fillRect(0, 0, 320, 240, 0x1234); nav.top()->draw(screen); return true; }
class Root : public View { public: void draw(Canvas&) override {} };
static uint8_t KEY[8][32];

static void snakePlays() {
  using namespace burrow;
  home(); burrow::open();
  nav.top()->key('2'); drawn("snake");
  assert(s_snake.state == snakecore::READY);
  nav.top()->roll(1, 0); assert(s_snake.state == snakecore::PLAY);
  run(300);
  if (!rmtools::keypad) { touch(TouchEvent::Down, 100, 100); touch(TouchEvent::Drag, 103, 125, 100, 100); run(400); assert(s_snake.y[0] > s_snake.y[2] || s_snake.y[0] != s_snake.y[1]); }
  go(); assert(s_snake.state == snakecore::PAUSED);
  const int x = s_snake.x[0], y = s_snake.y[0];
  run(2000); assert(s_snake.x[0] == x && s_snake.y[0] == y);
  go(); assert(s_snake.state == snakecore::PLAY);
  dimmer.dark = true; run(500); assert(s_snake.state == snakecore::PAUSED); dimmer.dark = false;
  go(); nav.pop(); nav.tick(); assert(s_snake.state == snakecore::PAUSED);
  run(700); drawn("front");
  nav.top()->key('2'); assert(s_snake.state == snakecore::PAUSED); go();
  s_snake.score = 23; xpGiven = 0; run(20000);
  assert(s_snake.state == snakecore::OVER && s_snakeBest == s_snake.score && s_snakeBest >= 23 && xpGiven == 20); drawn("over");
  assert(nvs.count("rm-game/snake"));
  go(); assert(s_snake.state == snakecore::PLAY || s_snake.state == snakecore::READY);
  nav.top()->key('s'); assert(!s_sound); nav.top()->key('s'); assert(s_sound);
  puts("Carrot Snake: steering, pause, dark screen, leaving and coming back, best and XP");
}
static void blocksPlay() {
  using namespace burrow;
  using namespace blockscore;
  home(); burrow::open(); nav.top()->key('3'); drawn("blocks");
  assert(s_blocks.state == READY); go(); assert(s_blocks.state == PLAY);
  const int x = s_blocks.px; nav.top()->roll(-1, 0); assert(s_blocks.px == x - 1);
  const int r = s_blocks.rot, k = s_blocks.kind; nav.top()->roll(0, -1); assert(s_blocks.rot != r || k == 1 || k == 3 || shape(k).size == 2);
  if (rmtools::keypad) nav.top()->key('\n');
  else {
    int p = s_blocks.px; touch(TouchEvent::Down, 100, 100); touch(TouchEvent::Drag, 130, 100, 100, 100); assert(s_blocks.px == p + 2);
    touch(TouchEvent::Up, 130, 100); const int was = s_blocks.rot; tap(160, 130); (void)was;
    touch(TouchEvent::Down, 100, 60); touch(TouchEvent::Swipe, 100, 160, 100, 60, 'D');
  }
  assert(s_blocks.score > 0);
  nav.top()->key('p'); assert(s_blocks.state == PAUSED); drawn("paused"); nav.top()->key('a'); assert(s_blocks.state == PAUSED); nav.top()->key('p'); assert(s_blocks.state == PLAY || s_blocks.state == CLEARING);
  dimmer.dark = true; run(200); assert(s_blocks.state == PAUSED); dimmer.dark = false; go();
  for (int i = 0; i < 200 && s_blocks.state != blockscore::OVER; i++) { nav.top()->key(' '); run(400); }
  assert(s_blocks.state == blockscore::OVER && s_blocksBest == s_blocks.score); drawn("over");
  go(); assert(s_blocks.state == PLAY || s_blocks.state == READY);
  noMemory = true; home(); burrow::open(); nav.top()->key('3'); drawn("no memory"); noMemory = false; home();
  puts("Burrow Blocks: moves, turns, drops, pause, dark screen, a full game, no spare memory");
}
static void sudokuPlays() {
  using namespace burrow;
  home(); burrow::open(); nav.top()->key('4'); drawn("start");
  if (rmtools::keypad) nav.top()->key('\n'); else tap(200, 60);
  assert(s_sudoku.playing() && s_sudoku.level == 0); run(3000); assert(s_sudoku.seconds >= 2);
  auto* v = (SudokuView*)nav.top();
  const int c = v->_show.sel; assert(!s_sudoku.value[c]);
  nav.top()->key('n'); nav.top()->key('3'); nav.top()->key('7'); assert(s_sudoku.notes[c] == ((1 << 3) | (1 << 7))); drawn("pencil"); nav.top()->key('n');
  nav.top()->key('5'); assert(s_sudoku.value[c] == 5); assert(nav.top()->backspace() && !s_sudoku.value[c]); assert(!nav.top()->backspace());
  if (!rmtools::keypad) { tap(211, 59); assert(s_sudoku.value[c] == 1); assert(nav.top()->backspace()); nav.top()->key('w'); assert(s_sudoku.value[c] == 1); nav.top()->backspace(); tap(ui::QX + 8 * 19 + 5, ui::QY + 8 * 19 + 5); assert(v->_show.sel == 80); tap(280, 158); assert(v->_show.pencil); tap(280, 158); assert(!v->_show.pencil); }
  v->_show.sel = c; nav.top()->key('h'); assert(s_sudoku.value[c] && s_sudoku.hints == 2);
  const int left = s_sudoku.left();
  nav.pop(); nav.tick();                                        // saved as it's left; a restart reads it back
  { sudokucore::Game keepIt = s_sudoku; s_sudoku = sudokucore::Game(); s_loaded = false; load(); assert(!memcmp(&keepIt, &s_sudoku, sizeof keepIt) && s_sudoku.left() == left); }
  drawn("go on"); nav.top()->press(); v = (SudokuView*)nav.top(); xpGiven = 0;
  for (int i = 0; i < 81; i++) if (!s_sudoku.value[i]) { v->_show.sel = i; const auto was = s_sudoku; for (int d = 1; d <= 9; d++) { if (sudokucore::Game t = was; t.put(i, d)) { s_sudoku = was; nav.top()->key((char)('0' + d)); if (s_sudoku.value[i] == s_sudoku.answer[i]) break; } } }
  assert(s_sudoku.done && xpGiven == 15 && s_fastest[0]); drawn("solved");
  go(); nav.tick(); assert(!s_sudoku.playing()); nav.top()->key('h'); assert(s_sudoku.level == 2 && s_sudoku.playing());
  nav.pop(); nav.tick(); nav.top()->key('e'); assert(s_sudoku.level == 2 && yesFn); yesFn(); assert(s_sudoku.level == 0); yesFn = nullptr;
  puts("Burrow Sudoku: numbers, pencil, erase, hint, saved and read back, solved, a new one");
}
static void rainFalls() {
  home(); node.people.clear();
  static const char* const N[] = {"Ridge", "BaseCamp", "Dave", "Hilltop", "Sam", "Twin A", "Twin B"};
  for (int i = 0; i < 7; i++) { ContactInfo c = {}; memset(c.id.pub_key, i >= 5 ? 0x70 : 0x20 + i, 32); c.id.pub_key[1] = c.id.pub_key[2] = c.id.pub_key[3] = 0x11; if (i >= 5) c.id.pub_key[5] = (uint8_t)i; strcpy(c.name, N[i]); c.type = i == 0 || i == 3 ? ADV_TYPE_REPEATER : ADV_TYPE_CHAT; memcpy(KEY[i], c.id.pub_key, 32); node.people.push_back(c); }
  rain::open(); auto* v = (rain::RainView*)nav.top(); drawn("empty"); run(200); assert(v->_v.sleepy);
  node.hear(0x22, 1, 0x20, -71, 2); run(400); assert(!v->_v.sleepy && v->_v.says[0]);
  assert(v->_r.seen() >= 2);
  const int was = v->_r.seen(); node.hear(0x70, 1, 0, -90, 1); run(100); assert(v->_r.seen() == was);       // two share that byte: no name is guessed
  node.hear(0x21, 4, 0, -60, 0); node.hear(0x24, 1, 0x23, -112, 3); run(1500); drawn("rain");
  rain::onMessage("Dave"); assert(!strcmp(v->_v.says, "That one's for you!")); run(1500);
  bool gold = false; for (auto& d : v->_r.drop) gold |= d.node >= 0 && d.gold; assert(gold);
  nav.top()->roll(1, 0); assert(v->_v.picked >= 0); nav.top()->key('\n'); assert(v->_v.card && v->_v.name[0]); drawn("card");
  assert(nav.top()->backspace() && !v->_v.card); assert(!nav.top()->backspace());
  for (int i = 0; i < raincore::DROPS; i++) if (v->_r.visible(i)) { tap(burrow::ui::COLUMN[i] + 6, (int)v->_r.drop[i].y + 10 > 214 ? 212 : max(20, (int)v->_r.drop[i].y + 10)); assert(v->_v.card); tap(10, 60); assert(!v->_v.card); break; }
  for (int i = 0; i < 400; i++) { node.hear((uint8_t)(0x20 + i % 5), 1, i & 1 ? 0x20 : 0, -50 - i % 70, i % 5); run(48); if (i % 20 == 0) drawn("busy"); }
  home(); rain::onMessage("Dave");                                // closed: nothing to do
  puts("Mesh rain: names only when sure, gold for you, picking, the card, a busy mesh");
}
static void tunesPlay() {
  using namespace ringtones;
  home(); ringtones::open(); nav.tick(); drawn("list");
  ConvKey a = ConvKey::contact(KEY[2]), b = ConvKey::contact(KEY[4]);
  assert(!ring(a, DIRECT));                                       // nothing picked: the theme's own
  for (int i = 1; i <= BUILT; i++) { ringcore::Tune t; assert(get((uint8_t)i, t)); char s[900]; assert(format(t, s, sizeof s) && strlen(s) <= SEND_MAX); assert(tuneMs(t) < 6000); }
  // Make one with the keys.
  nav.top()->key('n'); auto* c = (ComposerView*)nav.top(); drawn("composer");
  for (char k : std::string("4c8e8g")) nav.top()->key(k);
  nav.top()->key('r'); nav.top()->key('g'); assert(c->_t.n == 5 && c->_t.note[0].len == 2 && !c->_t.note[3].pitch);
  nav.top()->roll(0, -1); assert(c->_t.note[4].pitch == 9); nav.top()->key('s'); assert(c->_t.note[4].pitch == 10);
  assert(nav.top()->backspace() && c->_t.n == 4);
  if (!rmtools::keypad) { tap(20, 180); assert(c->_t.n == 5 && c->_t.note[4].pitch == 1); tap(39, 140); assert(c->_t.note[5].pitch == 2); tap(280, 200); assert(c->_t.n == 5); tap(290, 135); assert(c->_oct == 6); tap(240, 170); assert(c->_playing); tap(240, 170); assert(!c->_playing); }
  nav.top()->key(' '); assert(c->_playing); run(200); drawn("playing"); run(6000); assert(!c->_playing);
  nav.pop(); nav.tick(); drawn("list with it");
  int slot = -1; for (int i = 0; i < OWN; i++) if (s_own[i].id) slot = i; assert(slot == 0); const uint8_t id = s_own[slot].id;
  { bool there = false; nav.tick(); for (int r : ((RingsView*)nav.top())->_rows) there |= r == id; assert(there); }
  // A restart reads it back.
  { const auto was = s_own[0].t; free(s_own); s_own = nullptr; load(); assert(s_own[0].id == id && s_own[0].t.n == was.n && !strcmp(s_own[0].t.name, was.name)); }
  // For one person, for direct messages, deleted again.
  chooseFor(a); auto* r = (RingsView*)nav.top(); drawn("choose"); r->rotate(1); nav.top()->press(); assert(chatId(a) == id); nav.pop(); nav.tick();
  jingle.now = nullptr; assert(ring(a, DIRECT) && ringing() && jingle.name == "ringtone"); hush(); assert(!ringing());
  assert(!ring(b, DIRECT)); s_use[DIRECT] = 2; assert(ring(b, DIRECT)); hush(); assert(!ring(b, MESSAGES));
  ui_settings.sound = false; assert(ring(a, DIRECT) && !ringing()); ui_settings.sound = true;
  { ringcore::Tune lng; lng.n = 100; lng.bpm = 40; for (auto& n : lng.note) n = {1, 5, 0, 1}; jingle.now = nullptr; assert(start(lng, 0, RING_MS)); assert(jingle.until - nowMs <= RING_MS + 200); hush(); }
  assert(isTune("Hi:d=8,o=5,b=120:c,e,g") && !isTune("note: see you at 5, ok?"));
  saveFrom("Friend:d=8,o=5,b=120:c,e,g"); assert(s_own[1].id && s_own[1].id != id);
  RingsView::tuneMenu(id); auto* m = (MenuView*)nav.top();
  m->row("send it").press(); toPerson(KEY[2]); assert(node.sent.back().find(":d=") != std::string::npos && isTune(node.sent.back().c_str())); toChannel(0);
  m->row("sd card").press(); assert(card.size() == 1);
  card["/rabbit/ringtones/two.txt"] = "# mine\r\nOne:d=4,o=5,b=100:c,d,e\r\n\r\nTwo:d=4,o=5,b=100:e,d,c\r\nBad:d=4,o=5,b=100:c,zz\r\n";
  fromCard(); m = (MenuView*)nav.top(); m->row("two.txt").press(); assert(nav.toasted == "2 ringtones added"); nav.pop();
  m = (MenuView*)nav.top(); m->row("delete it").press(); yesFn(); yesFn = nullptr; nav.tick(); assert(slotOf(id) < 0 && !chatId(a) && !ring(a, MESSAGES));
  for (int i = 0; i < 9; i++) saveFrom("X:d=8,o=5,b=120:c,e,g"); assert(freeSlot() < 0 && nav.toasted.find("8 of your own") == 0);
  const uint8_t gone = s_own[7].id; s_own[7] = Own(); nvsFull = true; assert(!store(s_own[1].t) && !s_own[7].id); nvsFull = false; (void)gone; saveFrom("X:d=8,o=5,b=120:c,e,g");
  nav.top()->key('n'); assert(dynamic_cast<RingsView*>(nav.top()));
  for (int i = 0; i < 20; i++) { nav.top()->roll(0, 1); drawn("scroll"); }
  RingsView::setup(); m = (MenuView*)nav.top(); for (auto& w : m->rows) if (w.value) w.value(); nav.pop();
  // Text into the composer, wrong and right.
  s_own[7] = Own(); RingsView::make(); c = (ComposerView*)nav.top(); nav.top()->press(); m = (MenuView*)nav.top();
  m->row("write it as text").press(); asked("nonsense"); assert(!c->_t.n && nav.toasted.size()); asked("Hop:d=8,o=5,b=140:c,e,g,c6"); assert(c->_t.n == 4 && nav.top() == c);
  for (int i = 0; i < 120; i++) nav.top()->key('c'); assert(c->_t.n == 100); drawn("full"); for (int i = 0; i < 101; i++) nav.top()->roll(-1, 0); assert(!c->_cur); drawn("start of it");
  nav.top()->press(); m = (MenuView*)nav.top(); m->row("leave without").press(); nav.tick(); assert(!s_own[7].id);
  s_use[DIRECT] = 0; forgetChats(); home(); hush(); nav.tick();
  puts("Ringtones: composing, saving, choosing, ringing, sharing, the card, eight at most, full flash");
}
static void signalSounds() {
  using namespace bunny;
  home(); ui_settings.volume = 0; app::applySound(); jingle.now = nullptr;
  assert(!onDirectMessage(KEY[2], "Dave", "red rabbit red rabbit"));
  bunny::open(); auto* m = (MenuView*)nav.top();
  m->row("bunny signal").press(); m->row("secret phrase").press(); asked("abc"); assert(!s_phrase[0]); asked("Red Rabbit"); m->row("add a friend").press(); picked(KEY[2]); m->row("Dave");
  assert(ready() && s_n == 1);
  s_loaded = false; s_n = 0; s_on = false; s_phrase[0] = 0; assert(ready());                            // a restart
  assert(!onDirectMessage(KEY[4], "Sam", "red rabbit")); assert(!onDirectMessage(KEY[2], "Dave", "red rabbits everywhere"));
  dimmer.dark = true; assert(onDirectMessage(KEY[2], "Dave", "help, RED rabbit!")); assert(!dimmer.dark && jingle.vol == 100 && jingle.name == "bunny"); drawn("signal");
  run(5000); assert(s_until && jingle.playing());
  assert(!onDirectMessage(KEY[2], "Dave", "red rabbit"));
  nav.top()->backspace(); assert(!s_until && jingle.vol == 0 && dynamic_cast<SignalView*>(nav.top())); drawn("stopped"); nav.top()->backspace(); nav.tick(); assert(nav.top() == m);
  run(61000, 100); assert(onDirectMessage(KEY[2], "Dave", "red rabbit")); run(31000, 100); assert(!s_until && jingle.vol == 0);
  const size_t n = node.sent.size(); if (rmtools::keypad) nav.top()->key('\n'); else tap(80, 215); nav.tick(); assert(node.sent.size() == n + 1 && node.sent.back() == "On my way!");
  m->row("a test").press(); nav.top()->press(); nav.tick(); assert(node.sent.size() == n + 1);
  while (nav.stack.size() < 12) nav.push(new Root()); run(61000, 100); assert(!onDirectMessage(KEY[2], "Dave", "red rabbit") && !s_until);
  while (nav.top() != m) nav.pop();
  m->row("Dave").press(); yesFn(); yesFn = nullptr; assert(!s_n); for (auto& w : m->rows) assert(w.label != "Dave"); picked(KEY[2]); assert(s_n == 1);
  home(); m = nullptr; forgetPeople(); assert(!ready()); ui_settings.volume = 60; app::applySound();
  // Muted and not loud: no sound, the screen all the same.
  s_phrase[0] = 0; strcpy(s_phrase, "red rabbit"); s_on = true; s_loud = false; memcpy(s_who[0], KEY[2], 32); s_n = 1; ui_settings.volume = 0; app::applySound(); jingle.now = nullptr; run(61000, 100);
  { const int was = jingle.played; assert(onDirectMessage(KEY[2], "Dave", "red rabbit")); run(3000); assert(jingle.played == was && jingle.vol == 0 && s_until); } home(); s_loud = true; forgetPeople(); ui_settings.volume = 60; app::applySound();
  puts("Bunny signal: only a chosen friend with the phrase, muted and dark, stopping, answering, a test, no room");
}

// ---- pictures -------------------------------------------------------------------------------------
static void save(const std::string& stem) {
  FILE* f = fopen((stem + ".ppm").c_str(), "wb"); assert(f);
  // The status bar, as a plain strip: it isn't these screens' to draw.
  fprintf(f, "P6\n320 240\n255\n");
  for (uint16_t c : screen.px) { const uint8_t p[] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
static void shot(const char* name, int i) { screen.fillRect(0, 0, 320, 240, nav.t.bg); nav.top()->draw(screen); assert(textOps().empty()); save(std::string(name) + "-" + std::to_string(i)); }
static void shots() {
  using namespace burrow;
  for (int i = 0; i < 9; i++) {
    theme(i); rng = 777; home(); jingle.now = nullptr;
    burrow::open(); shot("front", i);
    s_snake.newGame(); nav.top()->key('2'); if (!i) shot("snake-ready", i);
    { auto& s = s_snake; s.state = snakecore::PLAY; s.score = 14; s.len = 0; int x = 14, y = 5; for (int k = 0; k < 17; k++) { s.x[k] = x; s.y[k] = y; s.len++; if (k < 6) x--; else if (k < 10) y++; else x++; } s.carrotX = 19; s.carrotY = 5; s.goldX = 5; s.goldY = 9; s.goldLeft = 30; }
    s_snakeBest = 41; shot("snake", i); s_snake.state = snakecore::PAUSED; if (!i) shot("snake-paused", i);
    ((SnakeView*)nav.top())->_xp = 14; s_snake.state = snakecore::OVER; if (!i) shot("snake-over", i);
    nav.pop(); nav.tick();
    s_blocks = blockscore::Game(); s_blocks.seed(99); s_blocks.newGame(); s_blocksBest = 24800; nav.top()->key('3'); if (!i) shot("blocks-ready", i);
    { auto& b = s_blocks; b.press(); static const char* const R[] = {"1...22....", "111.22.777", "3344.55577", "334466.577", "1112266.44", "1.22266644", "77.5551133", "7755.61133"};
      for (int y = 0; y < 8; y++) for (int x = 0; x < 10; x++) b.grid[blockscore::H - 8 + y][x] = R[y][x] == '.' ? 0 : R[y][x] - '0';
      b.score = 12400; b.lines = 23; b.carrots = 2; b.py = 6; ((BlocksView*)nav.top())->_ms = 1300; }
    shot("blocks", i); s_blocks.state = blockscore::PAUSED; if (!i) shot("blocks-paused", i);
    nav.pop(); nav.tick();
    s_sudoku.make(1, 4242); { int n = 0; for (int c = 0; c < 81 && n < 9; c++) if (!s_sudoku.value[c]) { s_sudoku.value[c] = s_sudoku.answer[c]; n++; } for (int c = 45; c < 62; c++) if (!s_sudoku.value[c]) s_sudoku.notes[c] = (uint16_t)((c * 37) & 0x3FE); s_sudoku.seconds = 254; s_sudoku.hints = 2; }
    s_fastest[0] = 381; nav.top()->key('4'); shot("sudoku-start", i); nav.top()->press(); { auto* v = (SudokuView*)nav.top(); v->_show.sel = 40; for (int c = 30; c < 81; c++) if (s_sudoku.value[c] && !s_sudoku.given[c]) v->_show.sel = c; } shot("sudoku", i);
    home();
    node.pktCount = node.pktHead = 0; node.pktGen = 0; rain::s_counting = false;
    rain::open(); auto* v = (rain::RainView*)nav.top(); drawn("");
    const int R[][4] = {{0x21, 0, -58, 0}, {0x22, 0x20, -71, 2}, {0x24, 0x23, -112, 3}, {0x23, 0, -84, 0}, {0x20, 0, -64, 0}};
    for (auto& e : R) { node.hear((uint8_t)e[0], 1, (uint8_t)e[1], e[2], e[3]); run(700); }
    rain::onMessage("Dave"); run(900); for (auto& e : R) node.hear((uint8_t)e[0], 1, (uint8_t)e[1], e[2], e[3]); run(1200); shot("rain", i);
    if (!i) { nav.top()->roll(1, 0); nav.top()->press(); shot("rain-card", i); }
    home();
    ringtones::open(); nav.tick(); { auto* r = (ringtones::RingsView*)nav.top(); r->rotate(2); ringtones::s_use[1] = ringtones::s_own[1].id; strcpy(ringtones::s_own[0].t.name, "Moonwalk"); strcpy(ringtones::s_own[2].t.name, "Garage door"); r->hearRow(2); run(120); shot("rings", i); }
    ringtones::hush();
    { ringcore::Tune t; ringcore::parse("Moonwalk:d=8,o=5,b=140:c,e,g,4c6,p,16b,16a,4g.,e,g#,2f#,p,d,f,a,4d6,16c6,16b,2g", t); nav.push(new ringtones::ComposerView(ringtones::s_own[1].id, t)); auto* c = (ringtones::ComposerView*)nav.top(); c->_cur = 10; c->_len = 3; shot("composer", i); c->playStop(); run(260); if (!i) { shot("composer-play", i); } c->_changed = false; }
    if (!i) { nav.push(new ringtones::ComposerView(0, ringcore::Tune())); shot("composer-new", i); ((ringtones::ComposerView*)nav.top())->_changed = false; }
    home();
    bunny::sound(KEY[2], "Dave"); nowMs = nowMs / 720 * 720 + 560; shot("signal", i); home();
  }
}
int main() {
  theme(0); nav.push(new Root());
  for (int i = 0; i < 8; i++) memset(KEY[i], 0x20 + i, 32);
  snakePlays(); blocksPlay(); sudokuPlays(); rainFalls(); tunesPlay(); signalSounds();
  for (int i = 0; i < 9; i++) { theme(i); burrow::open(); for (int k = 0; k < 7; k++) { nav.top()->rotate(1); drawn("front"); } home(); }
  shots();
  home(); puts("Every screen drawn in nine themes");
}
