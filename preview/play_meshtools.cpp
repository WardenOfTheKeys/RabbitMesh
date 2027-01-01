// Runs the mesh tools' real screens (meshtools.cpp) on a computer: packets, answers, keys, touches
// and time, with only the hardware stood in for. Then draws them in all nine themes. Built by
// meshtools.sh.
#include <cassert>
#include <cmath>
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
#include "burrow_draw.h"
#include "deck_core.h"
#include "meshtools.h"
#include "meshtools_core.h"
#include "meshtools_draw.h"
#include "handheld.h"
namespace spectrum { bool owns = false; bool ownsRadio() { return owns; } }
namespace field { bool range = false; bool rangeOn() { return range; } }
namespace wardrive { bool on = false; bool running() { return on; } }
struct { bool fix = false; int sats = 0, best = 0; bool fresh() { return fix; } int heard() { return sats; } int bestSignal() { return best; } } gps;
#include "meshtools.inc"

static Canvas screen;
class Root : public View { public: void draw(Canvas&) override {} };
static void theme(int i) { nav.t.apply(screen, THEMES[i + 6].palette, THEMES[i + 6].style); nav.t.scene = THEMES[i + 6].scene; }
static void run(uint32_t ms, int step = 100) { for (uint32_t n = 0; n < ms; n += step) { nowMs += step; nav.tick(); meshtools::tick(); } }
static void draw() { screen.fillRect(0, 0, 320, 240, 0); nav.top()->draw(screen); }
static void touch(TouchEvent::Type ty, int x, int y, int dy = 0) { TouchEvent e{}; e.type = ty; e.x = x; e.y = y; e.dy = dy; nav.top()->touch(e); }
static void tap(int x, int y) { touch(TouchEvent::Down, x, y); touch(TouchEvent::Up, x, y); touch(TouchEvent::Tap, x, y); }
static void home() { while (nav.stack.size() > 1) nav.pop(); nav.tick(); }
static void yes() { assert(yesFn); auto f = yesFn; yesFn = nullptr; f(); }
static void save(const std::string& stem) {
  FILE* f = fopen((stem + ".ppm").c_str(), "wb"); assert(f);
  fprintf(f, "P6\n320 240\n255\n");
  for (uint16_t c : screen.px) { const uint8_t p[] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
static uint8_t KEY[20][32];
static void person(int i, const char* name, int type, float lat = 0, float lon = 0) {
  ContactInfo c; memset(KEY[i], 0x20 + i, 32); memcpy(c.id.pub_key, KEY[i], 32); strlcpy(c.name, name, 32); c.type = (uint8_t)type;
  c.lastmod = 100 + i; c.gps_lat = (int32_t)(lat * 1e6); c.gps_lon = (int32_t)(lon * 1e6); node.people.push_back(c);
}
static uint32_t sum = 1000;
static void hear(int via, uint32_t carried = 0, int snr4 = 40, int src = -1, int len = 60) {
  PacketLogEntry e = {}; e.at = nowMs; e.len = (uint8_t)len; e.snr4 = (int8_t)snr4; e.routeType = 1; e.rssi = -80; e.sum = carried ? carried : ++sum;
  if (via >= 0) { e.viaLen = 1; e.via[0] = KEY[via][0]; e.hops = 1; }
  if (src >= 0) { e.srcLen = 4; memcpy(e.src, KEY[src], 4); }
  node.pktLog[node.pktHead] = e; node.pktHead = (node.pktHead + 1) % InwNode::PKT_LOG_MAX; if (node.pktCount < InwNode::PKT_LOG_MAX) node.pktCount++; node.pktGen++;
  meshtools::tick();
}
using namespace meshtools;

static void watches() {
  openWatch(); draw(); save("watch-empty");
  if (rmtools::keypad) nav.top()->press(); else tap(100, 180);
  auto* m = (MenuView*)nav.top(); assert(m->title == "Pick repeaters" && m->rows.size() == 10 && m->rows[0].label == "Lodge");   // heard last first
  m->row("Hilltop").press(); m->row("Ridge").press(); m->row("Old Mill").press(); m->row("Water").press(); m->row("Lodge").press();
  assert(s_reps == 5); m->row("Lodge").press(); assert(s_reps == 4 && watching(KEY[0]) == 0); m->row("Lodge").press();
  for (const char* n : {"Summit", "Barn", "Pier"}) m->row(n).press();
  assert(s_reps == 8); m->row("Ninth").press(); assert(s_reps == 8 && nav.toasted.find("8 is all") == 0);
  for (const char* n : {"Summit", "Barn", "Pier"}) m->row(n).press();
  assert(s_reps == 5 && nvs["rm-watch/who"].size() == 160);
  nav.pop(); nav.tick();
  // Every 10 minutes for 5 hours, all but Lodge; then Ridge stops.
  for (int k = 0; k < 30; k++) { for (int i : {0, 1, 2, 3}) { hear(i, 0, 40 - 12 * i); run(1000, 500); } run(596000, 1000); }
  draw(); for (int i = 0; i < 4; i++) assert(s_rep[i].state == meshtoolscore::OK);
  assert(s_rep[4].state == meshtoolscore::NEW && nav.bannered.empty() && std::string(watchText().c_str()) == "4 of 5 up");
  // The mesh asleep for 8 hours: no alarm. Another tool with the radio: none either.
  run(8 * 3600000u, 5000); assert(nav.bannered.empty());
  spectrum::owns = true; const uint32_t was = s_listened; run(3600000, 5000); assert(s_listened == was); draw(); save("watch-paused"); spectrum::owns = false;
  for (int k = 0; k < 30; k++) { for (int i : {0, 2, 3}) hear(i); hear(1); run(600000, 5000); }
  nav.bannered.clear();
  for (int k = 0; k < 36; k++) { for (int i : {0, 2, 3}) hear(i); run(600000, 5000); }
  assert(s_rep[1].state == meshtoolscore::QUIET && nav.bannered == "Repeater watch: Ridge has gone quiet");
  nav.bannered.clear(); run(600000, 5000); assert(nav.bannered.empty());                       // told once
  for (int i : {0, 2, 3}) hear(i);
  s_rep[2].state = meshtoolscore::BACK; s_rep[2].backAt = s_listened;
  draw();
  if (rmtools::keypad) { nav.top()->rotate(1); nav.top()->press(); } else tap(100, 99 + 29 + 10);
  assert(nav.stack.size() == 3); draw(); save("watch-story"); nav.top()->press(); assert(app::opened == 1); nav.pop(); nav.tick();
  for (int i = 0; i < 12; i++) { nav.top()->rotate(1); draw(); } nav.top()->press(); assert(((MenuView*)nav.top())->title == "Pick repeaters"); nav.pop();
  hear(1); assert(nav.bannered == "Repeater watch: Ridge is back");
  // What it learned survives a restart, and a repeater gone since then is still noticed.
  keepWatch(); loadWatch(); assert(s_reps == 5 && s_rep[1].learned() && !s_rep[1].heardOnce && !s_rep[4].learned());
  // Two repeaters whose keys start alike: a packet passed on can't say which, an advert can.
  person(18, "Twin", ADV_TYPE_REPEATER); node.people.back().id.pub_key[0] = KEY[0][0];
  hear(0); assert(!s_rep[0].heardOnce); hear(-1, 0, 20, 0); assert(s_rep[0].heardOnce && s_rep[0].direct); node.people.pop_back();
  home();
}
static void calls() {
  openRoll(); draw(); save("roll-empty");
  if (rmtools::keypad) nav.top()->press(); else tap(100, 180);
  auto* m = (MenuView*)nav.top(); assert(m->title == "Your group");
  for (int i = 10; i < 16; i++) { m->row("add a friend").press(); picked(KEY[i]); m->resume(); } picked(KEY[10]); assert(s_n == 6 && nav.toasted == "they're in it already");
  m->rows[5].press(); yes(); m->resume(); assert(s_n == 5); m->row("add a friend").press(); picked(KEY[15]);
  nav.pop(); nav.tick(); loadGroup(); assert(s_n == 6);
  onDirectMessage(KEY[10], "ok"); assert(!s_who[0].answered);                                   // nobody was asked
  draw(); node.sent.clear();
  if (!rmtools::keypad) tap(60, 200); else nav.top()->press();
  assert(node.sent.empty()); yes(); assert(node.sent.empty());
  run(3000); assert(node.sent.size() == 1 && node.sent[0] == meshtoolscore::question());
  run(8000); assert(node.sent.size() == 1);                                                     // the first is still going
  history.all.back().status = ST_DELIVERED; run(200); assert(node.sent.size() == 2);
  for (int i = 0; i < 4; i++) { run(5000); history.all.back().status = i == 2 ? ST_WAITING : ST_DELIVERED; run(300); }
  assert(node.sent.size() == 6); run(60000); assert(node.sent.size() == 6);
  onDirectMessage(KEY[10], "ok"); onDirectMessage(KEY[11], "I'm OK"); onDirectMessage(KEY[11], "see you soon"); onDirectMessage(KEY[12], "yes all good");
  onDirectMessage(KEY[13], "twisted my ankle, need help"); onDirectMessage(KEY[9], "help");
  assert(s_who[1].said == meshtoolscore::SAYS_OK && s_who[3].said == meshtoolscore::SAYS_HELP && waitingOn() == 2);
  draw(); save("roll-help");
  // Ask again only asks the two who haven't answered.
  if (!rmtools::keypad) tap(60, 200); else nav.top()->press();
  yes(); node.sent.clear(); for (int i = 0; i < 6; i++) { run(5000); history.all.back().status = ST_DELIVERED; } assert(node.sent.size() == 2);
  onDirectMessage(KEY[13], "ok now"); onDirectMessage(KEY[14], "ok"); nav.toasted.clear(); onDirectMessage(KEY[15], "fine");
  assert(nav.toasted == "roll call: everyone is OK!" && xpGiven == 10);
  draw(); save("roll-ok");
  // Someone asks us: one press answers them alone, and nothing went out by itself.
  node.sent.clear(); onDirectMessage(KEY[9], meshtoolscore::question()); onDirectMessage(KEY[9], meshtoolscore::question()); run(10000); assert(node.sent.empty() && s_askers == 1);
  draw(); save("roll-asked"); if (!rmtools::keypad) tap(240, 200); else { nav.top()->rotate(1); nav.top()->press(); }
  assert(node.sent.size() == 1 && node.sent[0] == "I'm OK" && !s_askers);
  for (int i = 0; i < 20; i++) { nav.top()->roll(0, i < 10 ? 1 : -1); draw(); } for (int i = 0; i < 30; i++) { nav.top()->rotate(i < 15 ? 1 : -1); draw(); }
  nav.top()->press(); assert(app::opened == 2);
  run(13 * 3600000u, 60000); draw(); assert(!calling());                                         // old news by now
  home();
}
static void hits(int n, int snr) { for (int i = 0; i < n; i++) { DiscoverHit h = {}; memcpy(h.pub, KEY[i], 32); h.type = ADV_TYPE_REPEATER; h.theirSnr4 = (int8_t)(snr - 8 * i); h.ourSnr4 = (int8_t)(snr - 8 * i); node.discovered[node.discoveredCount++] = h; } }
static void antennas() {
  openAntenna(); draw(); save("antenna-empty");
  auto side = [](int i) { if (rmtools::keypad) { for (int k = 0; k < 6; k++) nav.top()->rotate(-1); for (int k = 0; k < 2 + i; k++) nav.top()->rotate(1); nav.top()->press(); } else tap(i ? 260 : 50, 120); };
  field::range = true; side(0); assert(!yesFn && nav.toasted.find("range test") != std::string::npos); draw(); save("antenna-busy"); field::range = false;
  for (int a = 0; a < 2; a++) {
    node.asks = 0; side(a); assert(!s_run.on); yes(); assert(s_run.on);
    while (s_run.on) { const int asks = node.asks; run(1000, 100); if (node.asks != asks) hits(a ? 5 : 3, a ? 40 : 24); if (node.asks == 2 && !a) { draw(); save("antenna-run"); } assert(nowMs < 4000000000u); }
    assert(node.asks == 3 && s_mesh[a].have && s_mesh[a].reps == (a ? 5 : 3) && s_mesh[a].rep[0].n == 3);
    draw(); if (!a) save("antenna-one");
  }
  loadAntenna();                                                                                // as after the switch-off between them
  const auto v = meshtoolscore::compare(s_mesh[0], s_mesh[1]); assert(v.shared == 3 && v.winner == 1 && fabsf(v.diff - 4) < .01f);
  // Names.
  if (!rmtools::keypad) tap(280, 230); else { for (int k = 0; k < 5; k++) nav.top()->rotate(1); nav.top()->press(); }
  auto* m = (MenuView*)nav.top(); m->row("name of A").press(); asked("Stock stubby"); m->row("name of B").press(); asked("Long whip"); nav.pop(); nav.tick();
  draw(); save("antenna-both");
  // A phone asks in the middle: that round is asked again, not counted.
  side(0); yes(); run(300); node.discoverStarted = nowMs + 1; node.discoveredCount = 0; hits(2, 0); run(3000); assert(s_run.round == 0 && s_run.on);
  spectrum::owns = true; run(300); assert(!s_run.on); spectrum::owns = false; assert(s_mesh[0].reps == 3);       // the old result is kept
  side(0); yes(); run(300); side(0); assert(!s_run.on && s_mesh[0].reps == 3);                   // stopped by hand
  node.canAsk = false; side(0); yes(); run(60000); assert(!s_run.on && nav.toasted.find("too busy") != std::string::npos); node.canAsk = true;
  // The GPS page.
  if (rmtools::keypad) { for (int k = 0; k < 6; k++) nav.top()->rotate(-1); nav.top()->rotate(1); nav.top()->press(); } else tap(240, 55);
  gps.sats = 7; gps.best = 31; side(0); yes(); assert(wantsGps()); run(108000, 200); assert(s_run.on); draw(); save("gps-run"); gps.fix = true; run(2000, 200); assert(!s_run.on && !wantsGps() && abs(s_gps[0].fixS - 109) <= 1);
  gps.fix = false; gps.sats = 12; gps.best = 42; side(1); yes(); run(35000, 200); gps.fix = true; run(27000, 200); assert(!s_run.on && abs(s_gps[1].fixS - 36) <= 1 && s_gps[1].sats10 == 120);
  draw(); save("gps-both");
  side(1); yes(); run(500); home(); assert(!s_run.on && !wantsGps());                            // leaving stops it
  gps.sats = 0; openAntenna(); home();
}
static void carrots() {
  for (auto& h : s_hogs.hog) h.used = false;
  s_hogs.started = false; s_hogs.roll(nowMs);
  openHogs(); draw(); save("hogs-empty");
  for (int i = 0; i < 40; i++) { const uint32_t c = 5000 + i; hear(3, c); run(200); if (i < 30) hear(0, c); run(200); if (i % 4 == 0) { hear(1, c); run(300); hear(1, c); } if (i % 5 == 0) hear(-1, 0, 10, 10, 30); run(4000); }
  PacketLogEntry e = {}; e.at = nowMs; e.len = 50; e.tx = true; node.pktLog[node.pktHead] = e; node.pktHead = (node.pktHead + 1) % InwNode::PKT_LOG_MAX; node.pktGen++; run(3000);
  auto* v = (HogsView*)nav.top(); assert(v->_m.n == 5 && !strcmp(v->_rows[0].name, "Water Tower") && v->_rows[2].circles && v->_m.you > 0 && !strcmp(v->_rows[4].name, "You"));
  draw(); save("hogs-list");
  if (rmtools::keypad) { nav.top()->rotate(1); nav.top()->rotate(1); nav.top()->press(); } else tap(100, 99 + 58 + 8);
  assert(nav.stack.size() == 3); draw(); save("hogs-story"); nav.pop(); nav.tick();
  for (int i = 0; i < 12; i++) { nav.top()->rotate(i < 6 ? 1 : -1); draw(); } for (int i = 0; i < 12; i++) touch(TouchEvent::Drag, 100, 100, i < 6 ? -40 : 40);
  run(11 * 60000u, 1000); draw(); assert(v->_m.n == 0); home();
  for (int i = 0; i < 300; i++) { hear(i % 9, 0, 20, -1, 20 + i % 200); run(50, 50); } openHogs(); draw(); nav.top()->rotate(1); home();
}
int main() {
  theme(0); nav.push(new Root());
  const char* const R[] = {"Hilltop", "Ridge", "Old Mill", "Water Tower", "Summit", "Barn", "Pier", "Ninth", "A very long repeater name here", "Lodge"};
  const char* const P[] = {"Clover", "Bramble", "Hopper", "Dave", "Sam", "Hazel"};
  for (int i = 0; i < 9; i++) person(i, R[i], ADV_TYPE_REPEATER);
  person(9, R[9], ADV_TYPE_REPEATER);
  for (int i = 0; i < 6; i++) person(10 + i, P[i], ADV_TYPE_CHAT, i < 2 ? 47.01f + .01f * i : 0, i < 2 ? -122.01f : 0);
  meshtools::tick();
  watches(); calls(); antennas(); carrots();
  for (int i = 0; i < 9; i++) {
    theme(i);
    hear(0); hear(1); s_rep[2].state = meshtoolscore::QUIET; openWatch(); draw(); save("watch-" + std::to_string(i)); home();
    openRoll(); s_askedAt = nowMs - 240000; for (int k = 0; k < s_n; k++) { s_who[k].asked = true; s_who[k].answered = k < 4; s_who[k].said = k == 3 ? meshtoolscore::SAYS_HELP : meshtoolscore::SAYS_OK; strlcpy(s_who[k].text, "need help", 32); } draw(); save("roll-" + std::to_string(i)); home();
    openAntenna(); draw(); save("antenna-" + std::to_string(i)); home();
    for (int k = 0; k < 6; k++) { hear(3, 90000 + k + i * 10); hear(0, 90000 + k + i * 10); } hear(1, 7); hear(1, 7); openHogs(); draw(); save("hogs-" + std::to_string(i)); home();
  }
  forgetPeople(); assert(!s_reps && !s_n && !nvs.count("rm-roll/who") && !nvs.count("rm-watch/who"));
  puts("The mesh tools, played and drawn in nine themes");
}
