// Runs the Meshtastic visit's real code (visit.cpp) against a pretend radio with neighbours on it:
// there and back, sending, retries, relays, private messages, running out of time. Then draws it in
// all nine themes. Built by meshtools.sh.
#include <cassert>
#include <cmath>
#include <cstdio>
#include <deque>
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
#include "visit.h"
#include "visit_core.h"
#include "visit_draw.h"
#include "handheld.h"
#include "visit_aes.h"
#include "both_core.h"
uint32_t micros() { return nowMs * 1000; }
void delay(uint32_t ms) { nowMs += ms; }
namespace spectrum { bool owns = false; bool ownsRadio() { return owns; } }
namespace field { bool range = false, sos = false; bool rangeOn() { return range; } bool sosOn() { return sos; } }
namespace deck { bool logging = false; bool packetLogOn() { return logging; } }
namespace wardrive { bool on = false; bool running() { return on; } }

// The radio: what reaches it, what it was told, and that nobody uses it while it's MeshCore's.
namespace visitradio {
  bool there = false, free = true, works = true, sending = false; int tunes = 0, homes = 0; float mhz = 0; uint32_t until = 0;
  std::deque<std::vector<uint8_t>> air; std::vector<std::vector<uint8_t>> out;
  constexpr uint32_t MODEL = 50;
  visitcore::Aes key(visitcore::PUBLIC_KEY);
  void aes(const uint8_t* i, uint8_t* o) { key(i, o); }
  bool ready() { return free && !sending; }
  bool tune(float f, float, uint8_t, uint8_t, int dbm) { assert(!sending && dbm <= 30); there = works; mhz = f; tunes++; return works; }
  int receiveTimed(uint8_t* b); void tripEnds();
  bool home() { assert(!sending); if (there) tripEnds(); there = false; homes++; return true; }
  int receive(uint8_t* b, int n) { assert(there && !sending); if (air.empty()) return receiveTimed(b); auto p = air.front(); air.pop_front(); assert((int)p.size() <= n); memcpy(b, p.data(), p.size()); return (int)p.size(); }
  uint32_t airtime(int n) { return 200 + n * 8; }
  bool send(const uint8_t* b, int n) { assert(there && !sending && n > 16 && n <= 255); out.emplace_back(b, b + n); sending = true; until = nowMs + airtime(n); return true; }
  bool sent() { return sending && nowMs >= until; }
  void finish() { assert(sending); sending = false; }
  float snr() { return 6.25f; }
  // Looking over and back. Packets with a time to them: a tone first, then the rest; whoever isn't there
  // while the tone lasts misses it.
  enum Look : int8_t { FAILED = -1, NOTHING = 0, TONE = 1 };
  struct Timed { uint32_t at, end; std::vector<uint8_t> b; };
  std::deque<Timed> timed; bool onto = false, broken = false, ghost = false, quiet = true; int looks = 0, missed = 0; uint32_t lookedAt = 0, longest = 0, awaySince = 0, awayMs = 0;
  bool quietHere() { assert(!there); return quiet && !sending; }
  bool arriving() { return onto || (!timed.empty() && there && nowMs >= timed[0].at && nowMs < timed[0].end && nowMs < timed[0].at + 82); }
  void tidy() { while (!timed.empty() && !onto && nowMs > timed[0].at + 82) { timed.pop_front(); missed++; } }
  Look look(float f, float, uint8_t, uint8_t, uint32_t) {
    assert(!there && !sending && free && quiet); mhz = f; looks++;
    if (lookedAt && nowMs - lookedAt > longest) longest = nowMs - lookedAt;
    lookedAt = nowMs; awaySince = nowMs; there = true; nowMs += 6; const uint32_t from = nowMs; nowMs += 22;
    if (broken) return FAILED;
    tidy();
    if (ghost) { ghost = false; return TONE; }
    if (!timed.empty() && timed[0].at <= from) { onto = true; return TONE; }
    return NOTHING;
  }
  bool back() { assert(there); nowMs += 5; there = false; awayMs += nowMs - awaySince; return !broken; }
  void settle() {}
  uint16_t preambleHere(uint8_t sf) { return sf <= 8 ? 32 : 16; }
  void tripEnds() { if (onto) { onto = false; timed.pop_front(); missed++; } }
  int receiveTimed(uint8_t* b) { if (!timed.empty() && there && nowMs >= timed[0].at && nowMs <= timed[0].at + 82) onto = true; if (!onto || nowMs < timed[0].end) return 0; auto p = timed[0].b; timed.pop_front(); onto = false; memcpy(b, p.data(), p.size()); return (int)p.size(); }
}
#include "visit.inc"
using namespace visitcore;

static Canvas screen;
class Root : public View { public: void draw(Canvas&) override {} bool isHome() override { return true; } };
static void theme(int i) { nav.t.apply(screen, THEMES[i + 6].palette, THEMES[i + 6].style); nav.t.scene = THEMES[i + 6].scene; }
static void run(uint32_t ms, int step = 50) { for (uint32_t n = 0; n < ms; n += step) { nowMs += step; nav.tick(); visit::tick(); assert(visitradio::there == visit::ownsRadio()); } }
static void draw() { screen.fillRect(0, 0, 320, 240, 0); nav.top()->draw(screen); }
static void tap(int x, int y) { TouchEvent e{}; e.x = x; e.y = y; e.type = TouchEvent::Down; nav.top()->touch(e); e.type = TouchEvent::Tap; nav.top()->touch(e); }
static void yes() { assert(yesFn); auto f = yesFn; yesFn = nullptr; f(); }
static void save(const std::string& stem) {
  draw();
  FILE* f = fopen((stem + ".ppm").c_str(), "wb"); assert(f);
  fprintf(f, "P6\n320 240\n255\n");
  for (uint16_t c : screen.px) { const uint8_t p[] = {(uint8_t)((c >> 11) * 255 / 31), (uint8_t)(((c >> 5) & 63) * 255 / 63), (uint8_t)((c & 31) * 255 / 31)}; fwrite(p, 1, 3, f); }
  fclose(f);
}
// 0 the left button, 1 the right one, 2 the footer: by key or by finger.
static void pick(int i) {
  const bool empty = !visit::s_msgs, two = visit::s_both || visit::s_where != visit::GOING;
  if (rmtools::keypad) { for (int k = 0; k < 3; k++) nav.top()->rotate(-1); for (int k = two ? 0 : 1; k < i; k++) nav.top()->rotate(1); nav.top()->press(); }
  else tap(i == 2 ? 280 : i == 0 ? (empty ? 150 : 50) : 250, i == 2 ? 230 : 200);
}
static uint32_t ids = 100;
static Header from(uint32_t who, uint32_t to = EVERYONE, int used = 0) { Header h = {}; h.to = to; h.from = who; h.id = ++ids; h.start = 3; h.limit = (uint8_t)(3 - used); h.wantAck = true; h.channel = 8; return h; }
static void air(const uint8_t* b, int n) { visitradio::air.emplace_back(b, b + n); }
static void text(uint32_t who, const char* s, uint32_t to = EVERYONE, int used = 0) { uint8_t b[255]; const Header h = from(who, to, used); const int n = makeText(visitradio::aes, h, s, b); air(b, n); }
static void nameCard(uint32_t who, const char* name, uint32_t to = EVERYONE, bool ask = false) { uint8_t b[255]; const int n = makeCard(visitradio::aes, from(who, to), name, "XX", 50, ask, b); air(b, n); }
static uint32_t portOf(std::vector<uint8_t> p, Header& h, Data& d, std::vector<uint8_t>& keep) { assert(readHeader(p.data(), (int)p.size(), h)); crypt(visitradio::aes, h.from, h.id, p.data() + 16, (int)p.size() - 16); keep = p; assert(readData(keep.data() + 16, (int)keep.size() - 16, d)); return d.port; }
using namespace visit;
struct Tool : View { void draw(Canvas&) override {} };       // a radio tool's screen: not an everyday one
static void later(uint32_t wait, std::vector<uint8_t> b) { const uint32_t at = nowMs + wait; visitradio::timed.push_back({at, at + 131 + 300 + (uint32_t)b.size() * 7, b}); }
static std::vector<uint8_t> say(uint32_t who, const char* s, uint32_t to = EVERYONE, bool react = false) {
  uint8_t b[255]; const Header h = from(who, to);
  if (!react) { const int n = makeText(visitradio::aes, h, s, b); return std::vector<uint8_t>(b, b + n); }
  Writer w(b + HEADER, MOST - HEADER); w.number(1, PORT_TEXT); w.bytes(2, s, (int)strlen(s)); w.fixed(7, 4711); w.fixed(8, 1);      // a reaction, as their phone app sends one
  const int n = seal(visitradio::aes, h, b, w); return std::vector<uint8_t>(b, b + n);
}
static void bothAtOnce() {
  auto& V = visitradio::timed; auto& R = visitradio::out;
  s_msgs = s_radios = 0; R.clear(); visitradio::air.clear(); theme(0);
  visit::open(); assert(!both()); save("both-start"); pick(0); assert(!both()); yes(); assert(both() && s_where == HOME); run(3000, 2);
  // With nobody about: looks often enough that no tone goes by, and home long enough between them.
  printf("  looks every %u ms at most, %d in 3 s\n", visitradio::longest, visitradio::looks);
  assert(visitradio::looks > 30 && visitradio::longest < 80 && !visitradio::there); save("both-on");
  // A chatty evening: packets at any moment. Nearly all are heard, emoji and all.
  int sent = 0; const int looks0 = visitradio::looks;
  for (int i = 0; i < 60; i++) { later(500 + esp_random() % 3000, say(0x5000 + i % 7, i % 3 ? "Carrots at noon 🥕🐰" : "👍", EVERYONE, i % 3 == 0)); sent++; run(6000, 2); }
  printf("  both at once: %d of %d Meshtastic packets heard, %d looks\n", sent - visitradio::missed, sent, visitradio::looks - looks0);
  assert(V.empty() && visitradio::missed <= 2 && s_caught >= 58); assert(strstr(s->msg[s_msgs - 1].text, "🐰")); int reacts = 0; for (int i = 0; i < s_msgs; i++) reacts += s->msg[i].emoji && !strcmp(s->msg[i].text, "👍"); assert(reacts > 8); save("both-talk");
  assert(!app::alerts && !s_unread);                                     // it was all on the screen
  // Away from the screen: it says so. Only what's just for you is a loud one.
  nav.pop(); nav.tick(); assert(both()); later(400, say(0x5001, "Anyone up? 🌙")); run(4000, 2); assert(app::alerts == 1 && !app::alertDirect && app::alerted == nameOf(0x5001) + ": Anyone up? 🌙" && s_unread == 1 && line() == "1 new");
  R.clear(); later(400, say(0x5001, "psst 🤫", s_me)); run(6000, 2); assert(app::alerts == 2 && app::alertDirect); Header h; Data d; std::vector<uint8_t> k; assert(R.size() == 1 && portOf(R[0], h, d, k) == PORT_ROUTING && h.to == 0x5001 && s_where == HOME);   // acknowledged, and home again
  dimmer.dark = true; later(400, say(0x5001, "night")); run(4000, 2); assert(app::alerts == 3); dimmer.dark = false; app::alertOpens(); run(10); assert(!s_unread && nav.top() == s_view); s_tell = false; nav.pop(); nav.tick(); later(400, say(0x5001, "x")); run(4000, 2); assert(app::alerts == 3 && s_unread == 1); s_tell = true;
  // MeshCore first: not a single look while it's busy, waiting for an answer, or hearing a packet.
  auto still = [&](const char* what) { const int n = visitradio::looks; run(5000, 2); if (visitradio::looks != n || visitradio::there) { printf("looked during %s\n", what); abort(); } };
  node.working = true; still("a send"); node.working = false; node.awaits = true; still("a message's ack"); node.awaits = false; visitradio::quiet = false; still("a packet arriving"); visitradio::quiet = true;
  // Any tool, open or running, has the radio to itself; also with a menu of its own on top.
  nav.push(new Tool()); run(2, 2); still("a tool"); nav.push(new MenuView("its menu")); still("a tool's menu"); nav.pop(); nav.pop(); nav.tick();
  wardrive::on = true; still("a wardrive"); wardrive::on = false; field::range = true; still("a range test"); field::range = false; field::sos = true; still("SOS"); field::sos = false; deck::logging = true; still("the packet log");
  visit::open(); run(100, 2); save("both-paused"); assert(std::string(s_paused) == "packet log"); deck::logging = false; { const int n = visitradio::looks; run(500, 2); assert(visitradio::looks > n); }
  // Opened in the middle of a Meshtastic packet, a tool still gets the radio at once; the spectrum analyzer the very instant.
  later(100, say(0x5002, std::string(190, 'x').c_str())); for (int i = 0; i < 400 && !ownsRadio(); i++) run(2, 2); assert(ownsRadio()); nav.push(new Tool()); run(4, 2); assert(!ownsRadio() && !visitradio::there); nav.pop(); nav.tick(); V.clear();
  later(100, say(0x5002, std::string(190, 'x').c_str())); for (int i = 0; i < 400 && !ownsRadio(); i++) run(2, 2); assert(ownsRadio()); stepAside(); assert(!ownsRadio() && !visitradio::there); V.clear(); run(200, 2);
  // A tone that comes to nothing: back within a third of a second.
  visitradio::ghost = true; { uint32_t t = 0; for (int i = 0; i < 400 && !ownsRadio(); i++) run(2, 2); t = nowMs; for (int i = 0; i < 400 && ownsRadio(); i++) run(2, 2); assert(!ownsRadio() && nowMs - t < 360); }
  // Writing, with emoji: over, sent, home. The name first if it's due; tried again until somebody passes it on.
  R.clear(); s_cardAt = 0; s_draft = ""; pick(0); assert(askedEmoji); asked("Both ears up 🐰👂"); run(5000, 2); assert(R.size() == 2 && portOf(R[1], h, d, k) == PORT_TEXT && std::string((const char*)d.body, d.len) == "Both ears up 🐰👂" && s_where == HOME);
  { auto p = R[1]; p[12]--; later(300, p); } run(20000, 2); assert(R.size() == 2 && s->msg[s_msgs - 1].state == PASSED_ON && !s_outs);
  R.clear(); pick(0); asked("nobody near"); run(60000, 2); assert(R.size() == 3 && s->msg[s_msgs - 1].state == SENT && !s_outs && s_where == HOME);
  // MeshCore busy for a while: it waits its turn and goes after.
  R.clear(); node.working = true; pick(0); asked("after you"); run(8000, 2); assert(R.empty()); node.working = false; run(3000, 2); assert(R.size() == 1);
  // A very busy place may not take MeshCore's time: a fifth at most, once the first allowance is used.
  for (int i = 0; i < 400; i++) later(600 + i * 1900, say(0x6000 + i % 40, std::string(150, 'w').c_str())); run(700000, 2); V.clear(); run(2000, 2);
  printf("  a channel that never stops: %d%% of the time over there\n", s_share.awayPct()); assert(s_share.awayPct() <= 25 && s_share.awayPct() > 5);
  // Options say what's going on.
  pick(2); { auto* m = (MenuView*)nav.top(); m->resume(); for (auto& r : m->rows) if (r.value) assert(r.value().size() < 40); printf("  it says: MeshCore %s, Meshtastic %s, looks %s\n", m->row("hears of MeshCore").value().c_str(), m->row("hears of Meshtastic").value().c_str(), m->row("looks over").value().c_str()); m->row("channel").step(1); run(500, 2); assert(!ownsRadio()); m->row("channel").step(-1); nav.pop(); nav.tick(); }
  // Left on, it's on again after a restart.
  s_loaded = false; s_both = false; nowMs = max(nowMs, (uint32_t)20000); run(300, 2); assert(both());
  // Somebody using the screen: fewer looks.
  run(30000, 2);
  { int n = visitradio::looks; run(5000, 2); const int calm = visitradio::looks - n; dimmer.idleFor = 100; n = visitradio::looks; run(5000, 2); assert((visitradio::looks - n) * 2 < calm); dimmer.idleFor = 60000; }
  for (int i = 0; i < 9; i++) { theme(i); save("both-" + std::to_string(i)); } theme(0);
  // Noise does no harm there either.
  for (int i = 0; i < 400; i++) { std::vector<uint8_t> z(1 + esp_random() % 255); for (auto& b : z) b = (uint8_t)esp_random(); later(200, z); run(2600, 4); }
  // Switched off with something still to send: home, and it's marked.
  pick(0); asked("too late"); node.working = true; run(50, 2); pick(1); assert(!both() && !s_outs && s->msg[s_msgs - 1].state == NOT_SENT); node.working = false; still("off"); assert(s_where == HOME);
  // A radio that stops answering: five tries, then it's off and says so, and MeshCore has it.
  pick(0); yes(); run(300, 2); visitradio::broken = true; run(3000, 2); assert(!both() && !visitradio::there && nav.toasted.find("off") != std::string::npos); visitradio::broken = false;
  nav.pop(); nav.tick(); run(100);
}

int main() {
  setvbuf(stdout, nullptr, _IONBF, 0);
  theme(0); nav.push(new Root());
  auto& R = visitradio::out;
  visit::tick(); visit::open(); save("visit-start");
  const uint32_t me = s_me; assert(me >= 16 && me != EVERYONE && !visitradio::tunes);                     // opening it touches nothing
  // Reasons not to go.
  field::sos = true; pick(1); assert(s_where == HOME && nav.toasted.find("SOS") != std::string::npos); save("visit-busy"); field::sos = false;
  wardrive::on = true; pick(1); assert(s_where == HOME); wardrive::on = false;
  // MeshCore is in the middle of something: wait, give up after 20 s, or change your mind.
  visitradio::free = false; pick(1); assert(s_where == GOING); run(5000); assert(!visitradio::tunes); save("visit-going"); run(16000); assert(s_where == HOME && !visitradio::tunes);
  pick(1); pick(1); assert(s_where == HOME); visitradio::free = true;
  visitradio::works = false; pick(1); run(100); assert(s_where == HOME && visitradio::homes == 1); visitradio::works = true;
  pick(1); run(100); assert(s_where == AWAY && fabsf(visitradio::mhz - 906.875f) < .001f); save("visit-away");
  // What's heard there.
  nameCard(0x11112222, "Hilltop Base"); text(0x11112222, "Morning all! Anyone near the lake today?"); text(0x33334444, "Yes, by the north dock until noon 🎣", EVERYONE, 2); run(300);
  assert(s_msgs == 2 && nameOf(0x11112222) == "Hilltop Base" && nameOf(0x33334444) == "Radio 4444" && s->msg[1].hops == 2 && s_radios == 2);
  { uint8_t b[255]; Header h = from(0x33334444); const int n = makeText(visitradio::aes, h, "twice", b); air(b, n); b[12]--; air(b, n); run(300); assert(s_msgs == 3); }           // a relay's copy isn't a second message
  { uint8_t b[60]; Header h = from(0x55556666); for (int i = 16; i < 60; i++) b[i] = (uint8_t)esp_random(); writeHeader(b, h); b[13] = 77; air(b, 60); b[13] = 8; b[8] ^= 9; air(b, 60); run(300); assert(s_msgs == 3 && s_locked == 2); }   // other channels stay closed
  // Writing: the name goes first, then the text; nobody passes it on, so it's sent three times.
  R.clear(); pick(0); assert(askedFor == "To everyone there" && askedEmoji); asked("Hi from a MeshCore rabbit 🐰"); assert(s_msgs == 4 && s->msg[3].state == WAITS); run(1000); assert(R.size() == 1);
  Header h; Data d; std::vector<uint8_t> k; Card c;
  assert(portOf(R[0], h, d, k) == PORT_NAME && h.from == me && h.to == EVERYONE && readCard(d.body, d.len, c) && !strcmp(c.name, node.name()));
  run(3000); assert(R.size() == 2 && portOf(R[1], h, d, k) == PORT_TEXT && h.wantAck); run(60000); assert(R.size() == 4 && R[1] == R[3] && s->msg[3].state == SENT && !s_outs);
  // Passed on by a neighbour: no more tries.
  R.clear(); pick(0); asked("Second one"); run(2000); assert(R.size() == 1 && s->msg[4].state == SENT); { auto p = R[0]; p[12]--; air(p.data(), (int)p.size()); } run(30000); assert(R.size() == 1 && s->msg[4].state == PASSED_ON && !s_outs && s_msgs == 5);
  // A private message is acknowledged, each time it's asked; someone else's isn't shown.
  R.clear(); text(0x11112222, "Welcome! You're loud here.", me); visitradio::air.push_back(visitradio::air.back()); run(3000);
  assert(s_msgs == 6 && s->msg[5].direct && R.size() == 2 && portOf(R[0], h, d, k) == PORT_ROUTING && h.to == 0x11112222 && d.request == s->msg[5].id);
  text(0x11112222, "secret", 0x99); run(300); assert(s_msgs == 6);
  save("visit-talk");
  R.clear(); nameCard(0x33334444, "Dock Dave", me, true); run(2000); assert(R.size() == 1 && portOf(R[0], h, d, k) == PORT_NAME && h.to == 0x33334444 && !d.wantReply && nameOf(0x33334444) == "Dock Dave");
  // A busy channel: it waits, then goes anyway.
  R.clear(); visitradio::free = false; pick(0); asked("busy"); run(5000); assert(R.empty()); run(8000); assert(R.size() >= 1); visitradio::free = true; run(60000);
  // Options: another channel retunes at once; the menus.
  pick(2); auto* m = (MenuView*)nav.top(); assert(m->title == "Meshtastic"); m->resume(); const int tunes = visitradio::tunes; m->row("channel").step(-1); run(100); assert(visitradio::tunes == tunes + 1 && preset().bw == 500); m->row("channel").step(1); run(100); assert(fabsf(visitradio::mhz - 906.875f) < .001f);
  for (int i = 0; i < 4; i++) { m->row("region").step(1); m->resume(); } assert(s_region == 255); m->row("lasts").step(-1); assert(s_mins == 5); m->row("lasts").step(1);
  s_preset = 7; s_region = 1; assert(!strcmp(preset().name, "LongFast") && fabsf(mhz(region(), preset()) - 869.525f) < .001f); s_preset = 0; s_region = 255; run(100);      // too wide for Europe
  { uint8_t b[60] = {0}; Header x = from(0x77778888); makeAck(visitradio::aes, x, 1, b); air(b, 30); run(200); }
  m->row("who's there").press(); m = (MenuView*)nav.top(); m->resume(); assert(m->rows.size() == 4); R.clear(); m->row("Radio 8888").press(); yes(); run(1500); assert(R.size() == 1 && portOf(R[0], h, d, k) == PORT_NAME && d.wantReply && h.to == 0x77778888); nav.pop(); nav.pop(); nav.tick();
  // Time's up in the middle of sending: it finishes, then goes home. What was being written is kept.
  s_until = nowMs + 1000; R.clear(); const int homes = visitradio::homes; pick(0); assert(s_until - nowMs == 180000); auto late = asked; s_until = nowMs + 100; run(1000); assert(s_where == HOME && visitradio::homes == homes + 1); late("still typing this"); assert(s_draft == "still typing this" && R.empty());
  save("visit-home"); pick(1); run(100); assert(s_where == AWAY); asked(s_draft); s_draft = ""; asked("last words"); run(600); assert(visitradio::sending); pick(1); assert(s_where == LEAVING); run(50); assert(visitradio::there); run(6000); assert(s_where == HOME && !visitradio::sending && !s_outs);
  // Leaving the screen brings the radio home, whatever else is going on.
  pick(1); run(100); assert(ownsRadio()); nav.pop(); nav.tick(); run(100); assert(!ownsRadio() && s_where == HOME);
  // A full log, long texts, scrolling, a crowd of radios.
  visit::open(); pick(1); run(100); std::string longText; for (int i = 0; i < 40; i++) longText += "word" + std::to_string(i) + " ";
  for (int i = 0; i < 70; i++) { text(0xA0000000u + i, i % 5 ? "short" : longText.substr(0, 200).c_str(), EVERYONE, i % 4); run(100); if (i % 7 == 0) draw(); }
  assert(s_msgs == LOG_N && s_radios == RADIOS_N); for (int i = 0; i < 60; i++) { nav.top()->roll(0, i < 45 ? -1 : 1); draw(); }
  TouchEvent e{}; e.type = TouchEvent::Drag; for (int i = 0; i < 80; i++) { e.dy = i < 40 ? 35 : -35; nav.top()->touch(e); draw(); }
  text(0xB0000001, std::string(199, 'W').c_str()); text(0xB0000001, "🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰🐰"); run(200); save("visit-long");
  // Noise of every length does no harm.
  for (int i = 0; i < 3000; i++) { std::vector<uint8_t> z(1 + esp_random() % 255); for (auto& b : z) b = (uint8_t)esp_random(); if (z.size() > 13 && i % 2) z[13] = 8; air(z.data(), (int)z.size()); run(50); } draw();
  nav.pop(); nav.tick(); run(200);
  // The themes.
  s_msgs = s_radios = 0; visit::open(); pick(1); run(100); nameCard(1111, "Hilltop Base"); text(1111, "Morning all! Anyone near the lake today?"); nameCard(2222, "Dock Dave"); text(2222, "Yes, at the north dock until noon. Bring carrots if you have any, the rabbit is hungry.", EVERYONE, 2); run(300); pick(0); asked("On my way!"); run(2500); { auto p = visitradio::out.back(); p[12]--; air(p.data(), (int)p.size()); } run(200);
  for (int i = 0; i < 9; i++) { theme(i); save("visit-" + std::to_string(i)); }
  nav.pop(); nav.tick(); run(200); assert(!visitradio::there);
  bothAtOnce();
  s_loaded = false; s_me = 0; load(); assert(s_me == me && s_mins == 10);
  puts("The Meshtastic visit, played and drawn in nine themes");
}
