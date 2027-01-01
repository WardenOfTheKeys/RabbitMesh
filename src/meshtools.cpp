// RabbitMesh's mesh tools on the T-Deck and ThinkNode M9 (see meshtools.h).
#include "meshtools.h"
#include <Preferences.h>
#include "app.h"
#include "backlight.h"
#include "deck_core.h"
#include "fieldtools.h"
#include "gps.h"
#include "haptic.h"
#include "history.h"
#include "logstore.h"
#include "meshtools_core.h"
#include "burrow_draw.h"
#include "meshtools_draw.h"
#include "node.h"
#include "settings.h"
#include "spectrum.h"
#include "ui.h"
#include "warren.h"
#include "wardrive.h"

#if RM_SYSTEM_UI
extern LogStore logs;
extern History history;

namespace meshtools {
namespace core = meshtoolscore;

static bool deaf() { return !g_node || !app::radioOk() || spectrum::ownsRadio(); }      // nothing can be heard just now
static String shortName(const char* raw) { char nm[32]; sanitize(raw, nm, sizeof nm); return String(nm); }
static const char* dbText(int snr4, char* out, size_t cap) { snprintf(out, cap, "%d dB", (int)lroundf(snr4 / 4.0f)); return out; }

static const char* ago(uint32_t s, char* out, size_t cap) { char a[16]; if (s < 10) strlcpy(out, "just now", cap); else snprintf(out, cap, "%s ago", core::span(s, a, sizeof a)); return out; }

// The one contact whose key starts this way. With a single byte two often do: then it can't be told.
struct Found { bool sure = false; uint8_t pub[32]; char name[32]; uint8_t type = 0; };
static Found whose(const uint8_t* pre, uint8_t n, bool relay) {
  Found f;
  f.name[0] = 0;
  if (!n || !g_node) return f;
  int found = 0;
  ContactsIterator it = g_node->startContactsIterator();
  ContactInfo c;
  while (it.hasNext(g_node, c)) {
    if (memcmp(c.id.pub_key, pre, n)) continue;
    if (relay && c.type != ADV_TYPE_REPEATER && c.type != ADV_TYPE_ROOM) continue;
    if (++found > 1) { f.sure = false; return f; }
    memcpy(f.pub, c.id.pub_key, 32);
    strlcpy(f.name, c.name, sizeof f.name);
    f.type = c.type;
    f.sure = true;
  }
  return f;
}

// ---- Repeater watch --------------------------------------------------------------------------------
constexpr int WATCHED = 8;
static core::Repeater s_rep[WATCHED];
static int s_reps = 0;
static bool s_loaded = false;
static uint32_t s_listened = 0, s_listenAt = 0;              // seconds spent listening: the watch's clock
static uint32_t s_hourAt = 0, s_learnedAt = 0;

static void keepWatch() {
  Preferences p;
  if (!p.begin("rm-watch", false)) return;
  uint8_t who[WATCHED * 32];
  uint16_t gap[WATCHED * 2];
  for (int i = 0; i < s_reps; i++) {
    memcpy(who + i * 32, s_rep[i].pub, 32);
    const bool known = s_rep[i].learned();
    gap[i * 2] = known ? (uint16_t)constrain((int)(s_rep[i].usual / 60) + 1, 1, 60000) : 0;      // minutes
    gap[i * 2 + 1] = known ? (uint16_t)constrain((int)(s_rep[i].longest / 60) + 1, 1, 60000) : 0;
  }
  if (s_reps) { p.putBytes("who", who, s_reps * 32u); p.putBytes("gap", gap, s_reps * 4u); }
  else { if (p.isKey("who")) p.remove("who"); if (p.isKey("gap")) p.remove("gap"); }
  p.end();
  s_learnedAt = millis();
}
static void loadWatch() {
  Preferences p;
  if (!p.begin("rm-watch", true)) return;
  uint8_t who[WATCHED * 32];
  uint16_t gap[WATCHED * 2] = {0};
  const size_t n = p.isKey("who") ? p.getBytesLength("who") : 0;
  if (n && n <= sizeof who && n % 32 == 0 && p.getBytes("who", who, sizeof who) == n) {
    s_reps = (int)(n / 32);
    if (p.isKey("gap") && p.getBytesLength("gap") == s_reps * 4u) p.getBytes("gap", gap, sizeof gap);
    for (int i = 0; i < s_reps; i++) {
      s_rep[i] = core::Repeater();
      memcpy(s_rep[i].pub, who + i * 32, 32);
      if (gap[i * 2]) { s_rep[i].usual = gap[i * 2] * 60.0f; s_rep[i].longest = gap[i * 2 + 1] * 60.0f; s_rep[i].gaps = core::Repeater::LEARN; }
    }
  }
  p.end();
}
static int watching(const uint8_t* pub) { for (int i = 0; i < s_reps; i++) if (!memcmp(s_rep[i].pub, pub, 32)) return i; return -1; }
static String repName(int i) {
  ContactInfo* c = g_node ? g_node->contact(s_rep[i].pub) : nullptr;
  if (c) return shortName(c->name);
  char b[20];
  snprintf(b, sizeof b, "Repeater %02X%02X", s_rep[i].pub[0], s_rep[i].pub[1]);
  return String(b);
}
static void tell(const String& what, const char* more) {
  nav.banner("Repeater watch", (what + more).c_str(), 6000, [] { openWatch(); });
  if (ui_settings.vibrate) haptic.buzz(1);
  logs.add(LOG_INFO, "repeater watch: %s%s", what.c_str(), more);
}
static void heardRepeater(const uint8_t* pub, int8_t snr4, bool itself) {
  const int i = watching(pub);
  if (i >= 0 && s_rep[i].hear(s_listened, snr4, itself)) tell(repName(i), " is back");
}
static void watchTick() {
  const uint32_t now = millis();
  if (!s_listenAt) { s_listenAt = s_hourAt = s_learnedAt = now; return; }
  while (now - s_hourAt >= 3600000UL) { s_hourAt += 3600000UL; for (int i = 0; i < s_reps; i++) s_rep[i].hour(); }
  const uint32_t el = now - s_listenAt;
  if (el < 1000) return;
  s_listenAt += el / 1000 * 1000;
  if (deaf()) return;
  s_listened += el / 1000;
  for (int i = 0; i < s_reps; i++) if (s_rep[i].check(s_listened)) tell(repName(i), " has gone quiet");
  bool any = false;
  for (int i = 0; i < s_reps; i++) any |= s_rep[i].learned();
  if (any && now - s_learnedAt >= 6UL * 3600000UL) keepWatch();
}
static int up() { int n = 0; for (int i = 0; i < s_reps; i++) n += s_rep[i].state == core::OK || s_rep[i].state == core::BACK || s_rep[i].state == core::LEARNING; return n; }
String watchText() { return s_reps ? String(up()) + " of " + String(s_reps) + " up" : String("is it still up?"); }

static void watchRow(int i, meshui::WatchRow& r) {
  const core::Repeater& w = s_rep[i];
  strlcpy(r.name, repName(i).c_str(), sizeof r.name);
  r.state = (meshui::WatchState)w.state;
  memcpy(r.hours, w.hours, sizeof r.hours);
  char a[24], b[16];
  if (!w.heardOnce) strlcpy(r.detail, w.state == core::QUIET ? "Not since switched on" : "Not heard yet", sizeof r.detail);
  else if (w.state == core::QUIET) snprintf(r.detail, sizeof r.detail, "%s   every %s", ago(s_listened - w.last, a, sizeof a), core::span((uint32_t)w.usual, b, sizeof b));
  else if (w.direct) snprintf(r.detail, sizeof r.detail, "%s   %s", ago(s_listened - w.last, a, sizeof a), dbText(w.snr4, b, sizeof b));
  else ago(s_listened - w.last, r.detail, sizeof r.detail);
}

// Its first byte is also another repeater's: packets passed on may not say which of them it was.
static bool twin(const uint8_t* pub) { return !whose(pub, 1, true).sure; }

class StoryView : public View {
public:
  explicit StoryView(const uint8_t* pub) { memcpy(_pub, pub, 32); _twin = twin(pub); }
  void tick() override { if (!dimmer.asleep() && millis() - _at >= 260) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override {
    const int i = watching(_pub);
    meshui::WatchStory s = {};
    if (i >= 0) {
      const core::Repeater& w = s_rep[i];
      char a[16];
      watchRow(i, s.row);
      if (w.heardOnce) ago(s_listened - w.last, s.last, sizeof s.last); else strlcpy(s.last, "not yet", sizeof s.last);
      if (w.learned()) snprintf(s.usual, sizeof s.usual, "every %s", core::span((uint32_t)w.usual, a, sizeof a)); else strlcpy(s.usual, "still learning", sizeof s.usual);
      if (w.direct) dbText(w.snr4, s.signal, sizeof s.signal); else strlcpy(s.signal, "not known yet", sizeof s.signal);
      snprintf(s.gaps, sizeof s.gaps, "%u", w.quiets);
      const char* const L[] = {"Haven't heard a peep yet.", "Getting to know this one.", "Solid as a carrot.", "Battery, weather, or the path to you.", "Look who's back!"};
      strlcpy(s.says, _twin ? "Shares its short name, so I count less." : L[w.state], sizeof s.says);
    }
    meshui::watchStory(g, nav.theme(), s, millis());
    burrow::ui::foot(g, nav.theme(), burrow::ui::pick("Tap for its contact page", "Center: its contact page"), "Only listens");
  }
  void press() override { if (g_node && g_node->contact(_pub)) app::openContactDetail(_pub); else nav.toast("not in your contacts any more"); }
  bool touch(const TouchEvent& e) override { if (e.type != TouchEvent::Tap) return false; press(); return true; }
private:
  uint8_t _pub[32];
  bool _twin;
  uint32_t _at = 0;
};

static void pickRepeaters() {
  struct Row { uint8_t pub[32]; char name[32]; uint32_t at; bool on; };
  static std::vector<Row> rows;
  rows.clear();
  if (!g_node) return;
  ContactsIterator it = g_node->startContactsIterator();
  ContactInfo c;
  while (it.hasNext(g_node, c)) {
    if (c.type != ADV_TYPE_REPEATER) continue;
    Row r;
    memcpy(r.pub, c.id.pub_key, 32);
    sanitize(c.name, r.name, sizeof r.name);
    r.at = c.lastmod;
    r.on = watching(r.pub) >= 0;
    rows.push_back(r);
  }
  std::sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) { return a.on != b.on ? a.on : a.at > b.at; });
  if (rows.size() > 40) rows.resize(40);                       // the ones heard last
  auto* m = new MenuView("Pick repeaters");
  if (rows.empty()) {
    m->info("None yet", []() -> String { return String("they show up once heard"); });
  }
  for (size_t i = 0; i < rows.size(); i++) {
    std::vector<uint8_t> pub(rows[i].pub, rows[i].pub + 32);
    m->toggle(rows[i].name, [pub] { return watching(pub.data()) >= 0; }, [pub] {
      const int k = watching(pub.data());
      if (k >= 0) { for (int j = k; j + 1 < s_reps; j++) s_rep[j] = s_rep[j + 1]; s_reps--; }
      else if (s_reps >= WATCHED) { nav.toast("8 is all I can keep an ear on"); return; }
      else { s_rep[s_reps] = core::Repeater(); memcpy(s_rep[s_reps].pub, pub.data(), 32); s_rep[s_reps++].last = s_listened; }
      keepWatch();
    });
  }
  rows.clear();
  rows.shrink_to_fit();
  nav.push(m);
}

// A row of text in place of the footer that is also a button.
static void button(Canvas& g, const char* text, const char* right, bool on) {
  using namespace burrow::ui;
  const Theme& t = nav.theme();
  foot(g, t, text, right);
  if (!on) return;
  const Ink p(t);
  panel(g, 2, 219, 316, 21, p.accent, p.active, true);
  type(g, 9, 225, 300, Tag, text, p.accent, p.active);
}

class WatchView : public View {
public:
  void resume() override { _sel = min(_sel, max(0, s_reps)); follow(); dirty = true; }
  void tick() override { if (!dimmer.asleep() && millis() - _at >= 260) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override {
    static meshui::WatchRow rows[WATCHED];
    meshui::WatchModel m = {};
    m.rows = rows;
    m.n = s_reps;
    m.first = _first;
    m.sel = _keys && _sel < s_reps ? _sel : -1;
    m.up = up();
    m.paused = deaf();
    int quiet = -1, back = -1, learning = 0;
    for (int i = 0; i < s_reps; i++) {
      watchRow(i, rows[i]);
      if (s_rep[i].state == core::QUIET) quiet = i;
      if (s_rep[i].state == core::BACK) back = i;
      learning += s_rep[i].state == core::NEW || s_rep[i].state == core::LEARNING;
    }
    if (!s_reps) { strlcpy(m.says, "Which ones should I listen for?", sizeof m.says); strlcpy(m.hint, burrow::ui::pick("Tap to choose, up to 8", "Center: choose, up to 8"), sizeof m.hint); }
    else if (m.paused) { strlcpy(m.says, "My ears are busy elsewhere.", sizeof m.says); strlcpy(m.hint, app::radioOk() ? "Another tool has the radio for now." : "The radio isn't working.", sizeof m.hint); }
    else if (quiet >= 0) { snprintf(m.says, sizeof m.says, "%.24s has gone quiet on me.", rows[quiet].name); strlcpy(m.hint, "Could be its battery, or the path to you.", sizeof m.hint); }
    else if (back >= 0) { snprintf(m.says, sizeof m.says, "%.24s is back! I missed you.", rows[back].name); strlcpy(m.hint, "Heard again within the hour.", sizeof m.hint); }
    else if (learning) { strlcpy(m.says, "Ears up. Learning their habits.", sizeof m.says); strlcpy(m.hint, "A day or so makes me a better judge.", sizeof m.hint); }
    else { strlcpy(m.says, "All up. I can nap. I won't, though.", sizeof m.says); strlcpy(m.hint, "I'll tell you if one goes quiet.", sizeof m.hint); }
    meshui::watch(g, nav.theme(), m, millis());
    using burrow::ui::pick;
    if (s_reps) button(g, _sel == s_reps && _keys ? "Pick repeaters" : pick("Tap one for its story", "Arrows pick   Center opens"), pick("Pick repeaters", "Only listens"), _keys && _sel == s_reps);
    else burrow::ui::foot(g, nav.theme(), "It only listens: nothing is sent", "");
  }
  void rotate(int d) override { if (!_keys) _keys = true; else _sel = constrain(_sel + d, 0, s_reps); follow(); dirty = true; }
  void press() override {
    if (!s_reps || _sel >= s_reps) { pickRepeaters(); return; }
    if (!_keys) { _keys = true; dirty = true; return; }
    nav.push(new StoryView(s_rep[_sel].pub));
  }
  bool touch(const TouchEvent& e) override {
    if (e.type == TouchEvent::Down) { _drag = 0; return true; }
    if (e.type == TouchEvent::Drag) {
      _drag -= e.dy;
      while (abs(_drag) >= 29) { const int s = _drag > 0 ? 1 : -1; _first = constrain(_first + s, 0, max(0, s_reps - meshui::WATCH_ROWS)); _drag -= s * 29; dirty = true; }
      return true;
    }
    if (e.type != TouchEvent::Tap) return false;
    if (!s_reps || e.y >= 218) { pickRepeaters(); return true; }
    meshui::WatchModel m = {};
    m.n = s_reps;
    m.first = _first;
    const int i = meshui::watchHit(m, e.x, e.y);
    if (i < 0) return false;
    _sel = i;
    nav.push(new StoryView(s_rep[i].pub));
    return true;
  }
private:
  int _sel = 0, _first = 0, _drag = 0;
  bool _keys = burrow::ui::keypad;
  uint32_t _at = 0;
  void follow() {
    const int i = min(_sel, max(0, s_reps - 1));
    if (i < _first) _first = i;
    if (i >= _first + meshui::WATCH_ROWS) _first = i - meshui::WATCH_ROWS + 1;
    _first = constrain(_first, 0, max(0, s_reps - meshui::WATCH_ROWS));
  }
};

// ---- Roll call -------------------------------------------------------------------------------------
constexpr int GROUP = 12, ASKERS = 4;
constexpr uint32_t SEND_GAP_MS = 4000, SEND_WAIT_MS = 15000, ASKER_MS = 3600000UL, CALL_MS = 12UL * 3600000UL;
struct Member {
  uint8_t pub[32];
  uint32_t hist;                     // the question sent to them, 0: none
  bool asked, queued, fine;          // fine: an "I'm OK" is queued
  bool answered;
  core::Answer said;
  uint32_t at;
  char text[32];
};
static Member s_who[GROUP];
static int s_n = 0;
static uint32_t s_askedAt = 0;       // millis, 0: no call
static uint8_t s_asker[ASKERS][32];
static uint32_t s_askerAt[ASKERS];
static int s_askers = 0;
static uint32_t s_sentAt = 0, s_sentId = 0;
static bool s_cheered = false;

static void keepGroup() {
  Preferences p;
  if (!p.begin("rm-roll", false)) return;
  uint8_t b[GROUP * 32];
  for (int i = 0; i < s_n; i++) memcpy(b + i * 32, s_who[i].pub, 32);
  if (s_n) p.putBytes("who", b, s_n * 32u); else if (p.isKey("who")) p.remove("who");
  p.end();
}
static void loadGroup() {
  Preferences p;
  if (!p.begin("rm-roll", true)) return;
  uint8_t b[GROUP * 32];
  const size_t n = p.isKey("who") ? p.getBytesLength("who") : 0;
  if (n && n <= sizeof b && n % 32 == 0 && p.getBytes("who", b, sizeof b) == n) {
    s_n = (int)(n / 32);
    for (int i = 0; i < s_n; i++) { s_who[i] = Member(); memcpy(s_who[i].pub, b + i * 32, 32); }
  }
  p.end();
}
static int member(const uint8_t* pub) { for (int i = 0; i < s_n; i++) if (!memcmp(s_who[i].pub, pub, 32)) return i; return -1; }
static String nameOf(const uint8_t* pub) { ContactInfo* c = g_node ? g_node->contact(pub) : nullptr; return c ? shortName(c->name) : String("Not in contacts"); }
static bool send(const uint8_t* pub, const char* text, uint32_t& id) {
  if (!g_node || !g_node->contact(pub)) { id = 0; return false; }
  id = history.add(ConvKey::contact(pub), HF_OUT, ST_SENDING, g_node->name(), text, app::now());
  return g_node->sendDM(pub, text, id);
}
static bool calling() { return s_askedAt && millis() - s_askedAt < CALL_MS; }
static int waitingOn() { int n = 0; for (int i = 0; i < s_n; i++) n += !s_who[i].answered; return n; }

// One at a time, so a big group doesn't fill the air or the radio's queue.
static void rollTick() {
  const uint32_t now = millis();
  for (int i = 0; i < s_askers;) {
    if (now - s_askerAt[i] < ASKER_MS) { i++; continue; }
    for (int k = i; k + 1 < s_askers; k++) { memcpy(s_asker[k], s_asker[k + 1], 32); s_askerAt[k] = s_askerAt[k + 1]; }
    s_askers--;
  }
  if (deaf() || (s_sentAt && now - s_sentAt < SEND_GAP_MS)) return;
  if (s_sentId && now - s_sentAt < SEND_WAIT_MS) { const HistMsg* m = history.find(s_sentId); if (m && m->status == ST_SENDING) return; }
  for (int i = 0; i < s_n; i++) {
    Member& w = s_who[i];
    if (!w.queued && !w.fine) continue;
    uint32_t id = 0;
    if (w.queued) { w.queued = false; send(w.pub, core::question(), id); w.hist = id; w.asked = true; }
    else { w.fine = false; send(w.pub, core::fine(), id); }
    s_sentAt = max(now, (uint32_t)1);
    s_sentId = id;
    return;
  }
}
static void ask() {
  const bool again = calling() && waitingOn() && waitingOn() < s_n;
  for (int i = 0; i < s_n; i++) {
    Member& w = s_who[i];
    if (again && w.answered) continue;
    w.answered = w.asked = false;
    w.hist = 0;
    w.text[0] = 0;
    w.queued = true;
  }
  s_askedAt = max((uint32_t)millis(), (uint32_t)1);
  s_cheered = false;
  logs.add(LOG_INFO, "roll call: asking");
}
void onDirectMessage(const uint8_t* pub, const char* text) {
  if (core::asks(text)) {
    int k = 0;
    while (k < s_askers && memcmp(s_asker[k], pub, 32)) k++;
    if (k == s_askers) { if (s_askers == ASKERS) k = 0; else s_askers++; }
    memcpy(s_asker[k], pub, 32);
    s_askerAt[k] = millis();
    return;
  }
  const int i = member(pub);
  if (i < 0 || !calling() || !s_who[i].asked) return;
  Member& w = s_who[i];
  const core::Answer a = core::answer(text);
  // A later "thanks" doesn't undo an OK or a call for help; a new OK or help does replace it.
  if (w.answered && a == core::SAYS_OTHER) return;
  w.answered = true;
  w.said = a;
  w.at = millis();
  sanitize(text, w.text, sizeof w.text);
  if (!s_cheered && !waitingOn()) {
    bool all = true;
    for (int k = 0; k < s_n; k++) all &= s_who[k].said == core::SAYS_OK;
    if (all) { s_cheered = true; nav.toast("roll call: everyone is OK!", 4000); warren::addPlayXp(10); }
  }
}
static void groupMenu() {
  auto* m = new MenuView("Your group");
  m->rebuild = [](MenuView& v) {
    for (int i = 0; i < s_n; i++) {
      const String name = nameOf(s_who[i].pub);
      std::vector<uint8_t> pub(s_who[i].pub, s_who[i].pub + 32);
      v.value(name, []() -> String { return String("take off"); }, [pub, name] {
        confirm("Take them off?", name + " won't be asked any more", [pub] {
          const int i = member(pub.data());
          if (i < 0) return;
          for (int k = i; k + 1 < s_n; k++) s_who[k] = s_who[k + 1];
          s_n--;
          keepGroup();
          nav.top()->resume();
        });
      });
    }
    if (s_n < GROUP) v.action("add a friend...", [] {
      app::pickContact("Who's in your group", [](const uint8_t* pub) {
        if (member(pub) >= 0) { nav.toast("they're in it already"); return; }
        if (s_n >= GROUP) return;
        s_who[s_n] = Member();
        memcpy(s_who[s_n++].pub, pub, 32);
        keepGroup();
        nav.top()->resume();
      });
    });
    v.header("how it works");
    v.info("They get", []() -> String { return String("a direct message: everyone OK?"); });
    v.info("They reply", []() -> String { return String("ok, from any firmware or app"); });
    v.info("For emergencies", []() -> String { return String("use MECP or SOS, not this"); });
  };
  m->rebuild(*m);
  nav.push(m);
}

class RollView : public View {
public:
  // The group may have changed: a button stays the same button, and a first group lands on "Ask".
  void resume() override { if (!_n) _focus = s_n; else if (_focus >= _n) _focus += s_n - _n; _n = s_n; _focus = constrain(_focus, 0, s_n + 2); follow(); dirty = true; }
  void tick() override { if (!dimmer.asleep() && millis() - _at >= 260) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override {
    static meshui::RollRow rows[GROUP];
    meshui::RollModel m = {};
    m.rows = rows;
    m.n = s_n;
    m.first = _first;
    m.focus = _keys ? _focus : -1;
    m.asked = calling();
    m.someoneAsked = s_askers > 0;
    int hurt = -1;
    for (int i = 0; i < s_n; i++) {
      row(i, rows[i]);
      m.ok += rows[i].state == meshui::ROLL_OK;
      if (rows[i].state == meshui::ROLL_HELP) { m.help++; hurt = i; }
    }
    if (m.help == 1) snprintf(m.status, sizeof m.status, "Check on %.20s", rows[hurt].name);
    else if (m.help) snprintf(m.status, sizeof m.status, "%d need checking on", m.help);
    else if (!m.asked) strlcpy(m.status, m.someoneAsked ? "You've been asked" : "Ready to ask", sizeof m.status);
    else if (m.ok == m.n) strlcpy(m.status, "Everyone is OK!", sizeof m.status);
    else snprintf(m.status, sizeof m.status, "%d of %d are OK", m.ok, m.n);
    char a[24];
    if (m.asked) snprintf(m.when, sizeof m.when, "Asked %s", ago((millis() - s_askedAt) / 1000, a, sizeof a));
    const int left = waitingOn();
    if (m.asked && left && left < s_n) snprintf(m.left, sizeof m.left, "Ask the other %d", min(left, 99));
    else strlcpy(m.left, m.asked ? "Ask again" : "Ask everyone", sizeof m.left);
    strlcpy(m.right, m.someoneAsked ? "Answer: I'm OK" : "I'm OK", sizeof m.right);
    if (!s_n) { strlcpy(m.status, "Who should I check on?", sizeof m.status); strlcpy(m.left, "Pick your group", sizeof m.left); m.right[0] = 0; }
    meshui::roll(g, nav.theme(), m, millis());
    using burrow::ui::pick;
    if (!s_n) { burrow::ui::foot(g, nav.theme(), "Not for emergencies: use SOS", "Up to 12"); return; }
    const bool on = _keys && _focus == s_n + 2;
    button(g, on ? "Change your group" : pick("Tap someone to write to them", "Arrows pick   Center opens"), pick("Your group", "1 message each"), on);
  }
  void rotate(int d) override { if (!_keys) _keys = true; else _focus = constrain(_focus + d, 0, s_n + 2); follow(); dirty = true; }
  bool roll(int dx, int dy) override {
    if (!s_n || !dy) { rotate(dx ? dx : dy); return true; }
    if (!_keys) { rotate(0); return true; }
    // Two to a row: up and down keep the column, through the people, the buttons and the footer.
    int f = _focus;
    const int d = dy > 0 ? 1 : -1;
    if (f == s_n + 2) { if (d < 0) f = s_n; }
    else if (f >= s_n) f = d > 0 ? s_n + 2 : min(s_n - 1, (s_n - 1) / 2 * 2 + (f - s_n));
    else { const int to = f + 2 * d; f = to < 0 ? f : to < s_n ? to : to / 2 <= (s_n - 1) / 2 ? s_n - 1 : s_n + (f & 1); }
    _focus = f;
    follow();
    dirty = true;
    return true;
  }
  void press() override {
    if (!s_n) { groupMenu(); return; }
    if (!_keys) { _keys = true; dirty = true; return; }
    use(_focus);
  }
  bool touch(const TouchEvent& e) override {
    if (e.type == TouchEvent::Down) { _drag = 0; return true; }
    if (e.type == TouchEvent::Drag) {
      _drag -= e.dy;
      while (abs(_drag) >= 33) { const int s = _drag > 0 ? 1 : -1; _first = constrain(_first + 2 * s, 0, maxFirst()); _drag -= s * 33; dirty = true; }
      return true;
    }
    if (e.type != TouchEvent::Tap) return false;
    if (!s_n) { groupMenu(); return true; }
    if (e.y >= 218) { use(s_n + 2); return true; }
    meshui::RollModel m = {};
    m.n = s_n;
    m.first = _first;
    m.left[0] = m.right[0] = '+';                                // both buttons are always there
    const int i = meshui::rollHit(m, e.x, e.y);
    if (i < 0) return false;
    _focus = i;
    use(i);
    return true;
  }
private:
  int _n = s_n, _focus = s_n, _first = 0, _drag = 0;   // opens on "Ask"
  bool _keys = burrow::ui::keypad;
  uint32_t _at = 0;

  static int maxFirst() { return max(0, (s_n + 1) / 2 * 2 - meshui::ROLL_ROWS); }
  void follow() {
    if (_focus < s_n) {
      const int r = _focus / 2 * 2;
      if (r < _first) _first = r;
      if (r >= _first + meshui::ROLL_ROWS) _first = r - meshui::ROLL_ROWS + 2;
    }
    _first = constrain(_first, 0, maxFirst());
  }
  static void row(int i, meshui::RollRow& r) {
    const Member& w = s_who[i];
    using namespace meshui;
    strlcpy(r.name, nameOf(w.pub).c_str(), sizeof r.name);
    char a[24];
    if (!calling()) { r.state = ROLL_IDLE; where(w.pub, r.detail, sizeof r.detail); if (!r.detail[0]) strlcpy(r.detail, "In your group", sizeof r.detail); return; }
    if (w.answered) {
      r.state = w.said == core::SAYS_OK ? ROLL_OK : w.said == core::SAYS_HELP ? ROLL_HELP : ROLL_REPLIED;
      if (r.state == ROLL_OK) where(w.pub, r.detail, sizeof r.detail); else snprintf(r.detail, sizeof r.detail, "\"%s\"", w.text);
      if (!r.detail[0]) snprintf(r.detail, sizeof r.detail, "OK, %s", ago((millis() - w.at) / 1000, a, sizeof a));
      return;
    }
    if (w.queued || !w.asked) { r.state = ROLL_QUEUED; strlcpy(r.detail, w.queued ? "Next in line" : "Not asked yet", sizeof r.detail); return; }
    const HistMsg* m = w.hist ? history.find(w.hist) : nullptr;
    r.state = ROLL_SENT;
    if (!w.hist) strlcpy(r.detail, "Couldn't send", sizeof r.detail);
    else if (!m) strlcpy(r.detail, "No answer yet", sizeof r.detail);
    else if (m->status == ST_DELIVERED) { r.state = ROLL_GOT_IT; strlcpy(r.detail, "Got it, no reply", sizeof r.detail); }
    else strlcpy(r.detail, m->status == ST_WAITING ? "Out of range" : m->status == ST_FAILED ? "Didn't reach them" : "Sending...", sizeof r.detail);
  }
  // How far off they last said they were, when both places are known.
  static void where(const uint8_t* pub, char* out, size_t cap) {
    out[0] = 0;
    double la, lo;
    const ContactInfo* c = g_node ? g_node->contact(pub) : nullptr;
    if (!c || (!c->gps_lat && !c->gps_lon) || !app::myPosition(la, lo)) return;
    const double la2 = c->gps_lat / 1e6, lo2 = c->gps_lon / 1e6;
    snprintf(out, cap, "%s %s", app::fmtDistance(app::distanceKm(la, lo, la2, lo2)), deckcore::compass(deckcore::bearing(la, lo, la2, lo2)));
  }
  static String people(int n) { return String(n) + (n == 1 ? " person" : " people"); }
  static void use(int f) {
    if (f < s_n) {
      if (g_node && g_node->contact(s_who[f].pub)) app::openThreadForContact(s_who[f].pub); else nav.toast("they're not in your contacts any more");
      return;
    }
    if (f == s_n) {
      const int left = calling() && waitingOn() && waitingOn() < s_n ? waitingOn() : s_n;
      for (int i = 0; i < s_n; i++) if (s_who[i].queued) { nav.toast("still asking, one at a time"); return; }
      confirm("Is everyone OK?", "Sends " + people(left) + " a direct message", [] { ask(); });
      return;
    }
    if (f == s_n + 2) { groupMenu(); return; }
    if (s_askers) {
      int sent = 0;
      for (int i = 0; i < s_askers; i++) { uint32_t id; sent += send(s_asker[i], core::fine(), id); }
      s_askers = 0;
      nav.toast(sent ? "sent: I'm OK" : "couldn't send it", 2500);
      return;
    }
    confirm("Tell them you're OK?", "Sends " + people(s_n) + " a direct message", [] { for (int i = 0; i < s_n; i++) s_who[i].fine = true; nav.toast("telling them, one at a time"); });
  }
};

// ---- Antenna test ----------------------------------------------------------------------------------
constexpr int ROUNDS = 3;
constexpr uint32_t LISTEN_MS = 10000, GPS_MS = 60000, GPS_SETTLE_MS = 10000, GPS_MAX_MS = 300000;
static core::AntSide s_mesh[2], s_new;
static core::GpsSide s_gps[2];
static struct { bool on, gps; int side, round, fails; uint32_t start, asked, stamp, sampled; uint32_t sats, best, samples; bool hadFix; uint16_t fixS; } s_run;

static const char* label(bool g, int i) {
  const char* l = g ? s_gps[i].label : s_mesh[i].label;
  return l[0] ? l : i ? "Antenna B" : "Antenna A";
}
static void keepAntenna() {
  Preferences p;
  if (!p.begin("rm-antenna", false)) return;
  p.putBytes("mesh", s_mesh, sizeof s_mesh);
  p.putBytes("gps", s_gps, sizeof s_gps);
  p.end();
}
static void loadAntenna() {
  Preferences p;
  if (!p.begin("rm-antenna", true)) return;
  if (p.isKey("mesh") && p.getBytesLength("mesh") == sizeof s_mesh) p.getBytes("mesh", s_mesh, sizeof s_mesh);
  if (p.isKey("gps") && p.getBytesLength("gps") == sizeof s_gps) p.getBytes("gps", s_gps, sizeof s_gps);
  p.end();
  for (int i = 0; i < 2; i++) { if (!s_mesh[i].sane()) s_mesh[i] = core::AntSide(); if (!s_gps[i].sane()) s_gps[i] = core::GpsSide(); }
}
bool wantsGps() { return s_run.on && s_run.gps; }
static const char* radioBusy() {
  if (!app::radioOk()) return "The radio isn't working";
  if (spectrum::ownsRadio()) return "Close the spectrum analyzer first";
  if (field::rangeOn()) return "Stop the range test first";
  if (wardrive::running()) return "Stop the wardrive first";
  return nullptr;
}
static void startAntenna(bool g, int side) {
  memset(&s_run, 0, sizeof s_run);
  s_run.on = true;
  s_run.gps = g;
  s_run.side = side;
  s_run.start = millis();
  s_run.hadFix = gps.fresh();
  s_new = core::AntSide();
}
static void endAntenna() {
  s_run.on = false;
  keepAntenna();
  haptic.buzz(2);
  const int other = 1 - s_run.side;
  if (s_run.gps ? s_gps[other].have : s_mesh[other].have) warren::addPlayXp(10);
}
static void meshRound() {
  const uint32_t now = millis();
  if (const char* why = radioBusy()) { s_run.on = false; nav.toast(why, 3000); return; }
  if (s_run.asked) {
    // Something else asked meanwhile (a phone, Discover): these answers aren't ours.
    if (g_node->discoverStarted != s_run.stamp) { s_run.asked = 0; s_run.sampled = now; return; }
    if (now - s_run.asked < LISTEN_MS) return;
    s_run.asked = 0;
    for (int i = 0; i < g_node->discoveredCount; i++) {
      const DiscoverHit& h = g_node->discovered[i];
      if (h.type != ADV_TYPE_REPEATER && h.type != ADV_TYPE_ROOM) continue;
      char nm[20];
      const ContactInfo* c = g_node->contact(h.pub);
      if (c) sanitize(c->name, nm, sizeof nm); else snprintf(nm, sizeof nm, "Repeater %02X%02X", h.pub[0], h.pub[1]);
      s_new.hear(h.pub, nm, h.theirSnr4, h.ourSnr4);
    }
    if (++s_run.round >= ROUNDS) {
      s_new.have = 1;
      s_new.rounds = ROUNDS;
      strlcpy(s_new.label, s_mesh[s_run.side].label, sizeof s_new.label);
      s_mesh[s_run.side] = s_new;
      endAntenna();
      return;
    }
    s_run.sampled = now;
  }
  if (s_run.sampled && now - s_run.sampled < 2000) return;
  if (g_node->discover()) { s_run.asked = max(now, (uint32_t)1); s_run.stamp = g_node->discoverStarted; s_run.fails = 0; }
  else if (++s_run.fails > 5) { s_run.on = false; nav.toast("the radio is too busy: try again in a minute", 3500); }
  else s_run.sampled = now;
}
static void gpsRound() {
  const uint32_t now = millis(), el = now - s_run.start;
  if (!s_run.hadFix && !s_run.fixS && gps.fresh()) s_run.fixS = (uint16_t)max<uint32_t>(1, el / 1000);
  if (now - s_run.sampled < 1000) return;
  s_run.sampled = now;
  if (el < GPS_SETTLE_MS) return;
  s_run.sats += gps.heard();
  s_run.best += gps.bestSignal();
  s_run.samples++;
  // A minute of listening, and up to five to see how soon it gets a fix.
  if (el < GPS_MS || (!s_run.hadFix && !s_run.fixS && el < GPS_MAX_MS && s_run.sats)) return;
  core::GpsSide& s = s_gps[s_run.side];
  s.have = 1;
  s.hadFix = s_run.hadFix;
  s.sats10 = (uint16_t)(s_run.sats * 10 / s_run.samples);
  s.best10 = (uint16_t)(s_run.best * 10 / s_run.samples);
  s.fixS = s_run.fixS;
  endAntenna();
}

class AntennaView : public View {
public:
  ~AntennaView() override { s_run.on = false; }
  void tick() override {
    if (s_run.on) { dimmer.note(); if (s_run.gps) gpsRound(); else meshRound(); }
    if (!dimmer.asleep() && millis() - _at >= 120) { _at = millis(); dirty = true; }
  }
  void draw(Canvas& g) override {
    using namespace meshui;
    AntennaModel m = {};
    m.gps = _gps;
    m.focus = _keys && _focus < 4 ? _focus : -1;
    m.winner = -1;
    const bool run = s_run.on && s_run.gps == _gps;
    m.running = s_run.side;
    const uint32_t el = millis() - s_run.start;
    if (run) m.progress = _gps ? (int)min<uint32_t>(99, el / (GPS_MS / 100)) : min(99, (s_run.round * 100 + (s_run.asked ? (int)((millis() - s_run.asked) * 100 / LISTEN_MS) : 0)) / ROUNDS);
    for (int i = 0; i < 2; i++) { m.side[i].have = !(run && s_run.side == i); strlcpy(m.side[i].name, label(_gps, i), sizeof m.side[i].name); }
    if (_gps) gpsSides(m); else meshSides(m);
    const int have = m.side[0].have + m.side[1].have;
    for (int i = 0; i < 2; i++) if (!m.side[i].have) strlcpy(m.side[i].line1, run && s_run.side == i ? "Testing..." : "Not tested", sizeof m.side[i].line1);
    m.step = run ? ANT_RUNNING : have == 2 ? ANT_BOTH : have == 1 ? ANT_ONE : ANT_EMPTY;
    const char* why = _gps ? nullptr : radioBusy();
    if (why && !run && have < 2) { m.step = ANT_BUSY; strlcpy(m.result, why, sizeof m.result); strlcpy(m.hint, "The antenna test needs the radio to itself", sizeof m.hint); }
    else if (run) {
      if (_gps) { snprintf(m.result, sizeof m.result, el > GPS_MS ? "Waiting for a fix: %lu s" : "Listening to the sky: %lu s", (unsigned long)(el / 1000)); strlcpy(m.hint, "Keep it still, with a clear view up", sizeof m.hint); }
      else { snprintf(m.result, sizeof m.result, "Asking who hears you: %d of %d", min(ROUNDS, s_run.round + 1), ROUNDS); strlcpy(m.hint, "Stand still, hold it the same way", sizeof m.hint); }
    } else if (have == 1) {
      snprintf(m.result, sizeof m.result, "%c is done", m.side[0].have ? 'A' : 'B');      // the warning itself is the drawing's
      strlcpy(m.hint, _gps ? "This one is saved. Then test the other." : "Sending without one can break the radio", sizeof m.hint);
    } else if (!have) {
      strlcpy(m.result, "Is the new one really better?", sizeof m.result);
      strlcpy(m.hint, "Test one, change it, then test the other", sizeof m.hint);
    }
    meshui::antenna(g, nav.theme(), m, millis());
    using burrow::ui::pick;
    const bool on = _keys && _focus == 4;
    button(g, on ? "Names, and start over" : m.hint[0] ? m.hint : pick("Tap a side to test it", "Arrows pick   Center tests"), "Names", on);
  }
  void rotate(int d) override { if (!_keys) _keys = true; else _focus = constrain(_focus + d, 0, 4); dirty = true; }
  bool roll(int dx, int dy) override {
    if (!_keys || !dy) { rotate(dx ? dx : dy); return true; }
    _focus = constrain(_focus == 4 ? 2 + (dy > 0) * 2 : _focus + (dy > 0 ? 2 : -2), 0, 4);
    dirty = true;
    return true;
  }
  void press() override { if (!_keys) { _keys = true; dirty = true; return; } use(_focus); }
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap) return false;
    if (e.y >= 218) { use(4); return true; }
    const int i = meshui::antennaHit(meshui::AntennaModel(), e.x, e.y);
    if (i < 0) return false;
    _focus = i;
    use(i);
    return true;
  }
private:
  bool _gps = false, _keys = burrow::ui::keypad;
  int _focus = 2;
  uint32_t _at = 0;

  void use(int f) {
    dirty = true;
    if (f < 2) { if (s_run.on) nav.toast("let this one finish first"); else _gps = f == 1; return; }
    if (f == 4) { if (s_run.on) nav.toast("let this one finish first"); else names(_gps); return; }
    const int side = f - 2;
    const bool g = _gps;
    if (s_run.on) { if (s_run.side == side) { s_run.on = false; nav.toast("stopped: nothing was changed"); } else nav.toast("one at a time"); return; }
    if (!g) if (const char* why = radioBusy()) { nav.toast(why, 3000); return; }
    const bool again = g ? s_gps[side].have : s_mesh[side].have;
    confirm(String("Test ") + label(g, side) + "?", again ? "Its old result is replaced when this finishes" : g ? "Is it the one fitted now? Go outside, if you can" : "Is it the one fitted now? It asks nearby repeaters 3 times",
            [g, side] { startAntenna(g, side); });
  }
  static void names(bool g) {
    auto* m = new MenuView(g ? "GPS antennas" : "Mesh antennas");
    for (int i = 0; i < 2; i++) m->value(i ? "name of B" : "name of A", [g, i]() -> String { return String(label(g, i)); }, [g, i] {
      prompt(i ? "Antenna B" : "Antenna A", "what do you call it?", g ? s_gps[i].label : s_mesh[i].label, 18, [g, i](const String& s) {
        char* l = g ? s_gps[i].label : s_mesh[i].label;
        sanitize(s.c_str(), l, 20);
        keepAntenna();
      });
    });
    m->action("start over", [g] {
      confirm("Start over?", "Forgets both results. The names stay", [g] {
        for (int i = 0; i < 2; i++) {
          if (g) { char l[20]; memcpy(l, s_gps[i].label, 20); s_gps[i] = core::GpsSide(); memcpy(s_gps[i].label, l, 20); }
          else { char l[20]; memcpy(l, s_mesh[i].label, 20); s_mesh[i] = core::AntSide(); memcpy(s_mesh[i].label, l, 20); }
        }
        keepAntenna();
        nav.toast("cleared");
      });
    });
    m->header("for a fair test");
    m->info("Same spot", []() -> String { return String("same height, same way up"); });
    m->info("Change it", []() -> String { return String("only with the device off"); });
    nav.push(m);
  }
  static void meshSides(meshui::AntennaModel& m) {
    const core::Verdict v = core::compare(s_mesh[0], s_mesh[1]);
    float avg[2];
    for (int i = 0; i < 2; i++) {
      const core::AntSide& s = s_mesh[i];
      meshui::AntennaSide& o = m.side[i];
      o.have = o.have && s.have;
      avg[i] = v.shared ? (i ? v.b : v.a) : s.average();
      if (!s.have) continue;
      if (s.reps) snprintf(o.big, sizeof o.big, "%d", (int)lroundf(avg[i])); else strlcpy(o.big, "-", sizeof o.big);
      strlcpy(o.unit, s.reps ? "dB average" : "no answer", sizeof o.unit);
      snprintf(o.line1, sizeof o.line1, "%d repeater%s", s.reps, s.reps == 1 ? "" : "s");
      if (s.best() >= 0) snprintf(o.line2, sizeof o.line2, "Best: %s", s.rep[s.best()].name);
    }
    core::ears(m.side[0].have, m.side[1].have, v.shared ? avg[0] : s_mesh[0].reps * 2, v.shared ? avg[1] : s_mesh[1].reps * 2, 4, m.ear);
    if (!m.side[0].have || !m.side[1].have) return;
    m.winner = v.winner;
    if (!v.known) { strlcpy(m.result, "Neither one got an answer", sizeof m.result); strlcpy(m.hint, "Try nearer a repeater", sizeof m.hint); return; }
    if (v.winner < 0) strlcpy(m.result, v.shared ? "Too close to call" : "Can't compare them", sizeof m.result);
    else if (v.shared && fabsf(v.diff) >= 1.5f) snprintf(m.result, sizeof m.result, "%s wins: %d dB better", label(false, v.winner), (int)lroundf(fabsf(v.diff)));
    else snprintf(m.result, sizeof m.result, "%s wins: hears %d more", label(false, v.winner), abs(v.more));
    if (v.shared) snprintf(m.hint, sizeof m.hint, v.shared == 1 ? "Measured on the 1 repeater both heard" : "Measured on the %d repeaters both heard", v.shared);
    else strlcpy(m.hint, "They heard different repeaters", sizeof m.hint);
  }
  static void gpsSides(meshui::AntennaModel& m) {
    for (int i = 0; i < 2; i++) {
      const core::GpsSide& s = s_gps[i];
      meshui::AntennaSide& o = m.side[i];
      o.have = o.have && s.have;
      if (!s.have) continue;
      snprintf(o.big, sizeof o.big, "%d", (s.sats10 + 5) / 10);
      strlcpy(o.unit, "satellites", sizeof o.unit);
      snprintf(o.line1, sizeof o.line1, "Signal %d dB", (s.best10 + 5) / 10);
      if (s.hadFix) strlcpy(o.line2, "Had a fix", sizeof o.line2);
      else if (s.fixS) snprintf(o.line2, sizeof o.line2, "Fix in %u:%02u", s.fixS / 60, s.fixS % 60);
      else strlcpy(o.line2, "No fix", sizeof o.line2);
    }
    core::ears(m.side[0].have, m.side[1].have, s_gps[0].sats10 / 10.0f, s_gps[1].sats10 / 10.0f, 4, m.ear);
    if (!m.side[0].have || !m.side[1].have) return;
    if (!s_gps[0].sats10 && !s_gps[1].sats10) { strlcpy(m.result, "No satellites with either", sizeof m.result); strlcpy(m.hint, "Try outside, with a clear view up", sizeof m.hint); return; }
    m.winner = core::gpsWinner(s_gps[0], s_gps[1]);
    const int d = abs(s_gps[0].sats10 - s_gps[1].sats10);
    if (m.winner < 0) strlcpy(m.result, "Too close to call", sizeof m.result);
    else if (d >= 15) snprintf(m.result, sizeof m.result, "%s wins: %d more satellites", label(true, m.winner), (d + 5) / 10);
    else snprintf(m.result, sizeof m.result, "%s wins: stronger signal", label(true, m.winner));
    strlcpy(m.hint, "Averaged over about a minute each", sizeof m.hint);
  }
};

// ---- Carrot hogs -----------------------------------------------------------------------------------
static core::Hogs s_hogs;

static void hogName(const core::Hog& h, char* out, size_t cap) {
  if (h.who == core::YOU) { strlcpy(out, "You", cap); return; }
  if (h.who == core::OTHER) { strlcpy(out, "Can't tell who", cap); return; }
  const Found f = h.len == 4 ? whose(h.key, 4, false) : Found();
  if (f.sure) { sanitize(f.name, out, cap); return; }
  char hex[12] = "";
  for (int i = 0; i < h.len && i < 3; i++) snprintf(hex + i * 2, 3, "%02X", h.key[i]);
  snprintf(out, cap, h.who == core::REPEATER ? "Repeater %s?" : "Radio %s?", hex);
}
static void hogRow(const core::Hog& h, meshui::HogRow& r) {
  hogName(h, r.name, sizeof r.name);
  const unsigned n = core::Hog::sum(h.packets), again = core::Hog::sum(h.repeats), loops = core::Hog::sum(h.circles);
  r.pct = min(100.0f, h.total() * 100 / s_hogs.listenedMs(millis()));
  r.kind = (meshui::HogKind)h.who;
  r.circles = loops > 0;
  if (loops) snprintf(r.detail, sizeof r.detail, "%u went in circles", loops);
  else if (again) snprintf(r.detail, sizeof r.detail, "%u new, %u again", n, again);
  else snprintf(r.detail, sizeof r.detail, "%u packet%s", n, n == 1 ? "" : "s");
}
class HogStoryView : public View {
public:
  explicit HogStoryView(const core::Hog& h) : _h(h) {}
  void tick() override { if (!dimmer.asleep() && millis() - _at >= 250) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override {
    for (const core::Hog& h : s_hogs.hog) if (h.used && h.who == _h.who && h.len == _h.len && !memcmp(h.key, _h.key, h.len)) { _h = h; break; }
    meshui::HogStory s = {};
    hogRow(_h, s.row);
    const unsigned n = core::Hog::sum(_h.packets), again = core::Hog::sum(_h.repeats), loops = core::Hog::sum(_h.circles);
    snprintf(s.packets, sizeof s.packets, "%u", n);
    if (_h.who == core::YOU) { strlcpy(s.repeats, "not counted", sizeof s.repeats); strlcpy(s.circles, "not counted", sizeof s.circles); strlcpy(s.signal, "right here", sizeof s.signal); }
    else {
      snprintf(s.repeats, sizeof s.repeats, "%u", again);
      snprintf(s.circles, sizeof s.circles, "%u", loops);
      dbText(_h.snr4, s.signal, sizeof s.signal);
    }
    strlcpy(s.says, _h.who == core::YOU ? "Every message costs a carrot. Worth it." : _h.who == core::OTHER ? "Their packets don't say who sent them." : loops ? "Round and round the carrot patch." :
            _h.who == core::REPEATER ? "Passing things on is its job." : s.row.pct >= 5 ? "Somebody's hungry." : "Just a nibble.", sizeof s.says);
    meshui::hogStory(g, nav.theme(), s, millis());
    burrow::ui::foot(g, nav.theme(), _h.len && _h.len < 4 ? "?: its packets give only a short name" : "Time on air, last 10 minutes", "Only listens");
  }
private:
  core::Hog _h;
  uint32_t _at = 0;
};
class HogsView : public View {
public:
  HogsView() { collect(); }
  void resume() override { collect(); dirty = true; }
  void tick() override { if (dimmer.asleep()) return; if (millis() - _at >= 2000) { _at = millis(); collect(); dirty = true; } else if (millis() - _drawn >= 250) dirty = true; }
  void draw(Canvas& g) override {
    _drawn = millis();
    _m.rows = _rows;
    _m.sel = _keys ? _sel : -1;
    _m.first = _first;
    meshui::hogs(g, nav.theme(), _m, millis());
    burrow::ui::foot(g, nav.theme(), _m.n ? burrow::ui::pick("Tap one to see why", "Arrows pick   Center opens") : "Time on air, by who sent it", deaf() ? "Radio busy" : "Only listens");
  }
  void rotate(int d) override { if (!_keys) _keys = true; else _sel = constrain(_sel + d, 0, max(0, _m.n - 1)); follow(); dirty = true; }
  void press() override { if (!_keys) { _keys = true; dirty = true; } else if (_sel < _m.n) nav.push(new HogStoryView(_hog[_sel])); }
  bool touch(const TouchEvent& e) override {
    if (e.type == TouchEvent::Down) { _drag = 0; return true; }
    if (e.type == TouchEvent::Drag) {
      _drag -= e.dy;
      while (abs(_drag) >= 29) { const int s = _drag > 0 ? 1 : -1; _first = constrain(_first + s, 0, max(0, _m.n - meshui::HOG_ROWS)); _drag -= s * 29; dirty = true; }
      return true;
    }
    if (e.type != TouchEvent::Tap) return false;
    _m.first = _first;
    const int i = meshui::hogHit(_m, e.x, e.y);
    if (i < 0) return false;
    _sel = i;
    nav.push(new HogStoryView(_hog[i]));
    return true;
  }
private:
  static constexpr int SHOWN = 10;
  core::Hog _hog[SHOWN];
  meshui::HogRow _rows[SHOWN];
  meshui::HogModel _m = {};
  int _sel = 0, _first = 0, _drag = 0;
  bool _keys = burrow::ui::keypad;
  uint32_t _at = 0, _drawn = 0;
  void follow() {
    if (_sel < _first) _first = _sel;
    if (_sel >= _first + meshui::HOG_ROWS) _first = _sel - meshui::HOG_ROWS + 1;
    _first = constrain(_first, 0, max(0, _m.n - meshui::HOG_ROWS));
  }
  void collect() {
    const core::Hog* top[SHOWN];
    s_hogs.roll(millis());
    _m.n = s_hogs.top(top, SHOWN);
    for (int i = 0; i < _m.n; i++) { _hog[i] = *top[i]; hogRow(_hog[i], _rows[i]); }
    _sel = constrain(_sel, 0, max(0, _m.n - 1));
    _first = constrain(_first, 0, max(0, _m.n - meshui::HOG_ROWS));
    const float ms = s_hogs.listenedMs(millis());
    _m.busy = min(100.0f, s_hogs.all() * 100 / ms);
    _m.you = s_hogs.yours() * 100 / ms;
    _m.minutes = constrain((int)((ms + 59999) / 60000), 1, 10);
    const bool mine = _m.n > 1 && _hog[0].who == core::YOU;
    strlcpy(_m.says, mine ? "The carrot thief... is you." : _m.busy >= 25 ? "Somebody's eating all the carrots!" : _m.busy >= 10 ? "Steady munching out there." : "Plenty of carrots for everyone.", sizeof _m.says);
  }
};

// ---- every packet heard or sent ----------------------------------------------------------------------
static void packet(const PacketLogEntry& e) {
  const NodePrefs& p = g_node->prefs();
  const float ms = deckcore::timeOnAirMs(e.len, p.sf, p.bw, p.cr);
  const uint8_t none[4] = {0};
  if (e.tx) { s_hogs.add(e.at, core::YOU, none, 0, ms, 0, 0); return; }
  for (int i = 0; i < s_reps; i++) s_rep[i].other();
  const bool advert = e.srcLen == 4, flood = e.routeType == 0 || e.routeType == 1;
  const Found via = e.viaLen ? whose(e.via, e.viaLen, true) : Found();
  const Found src = e.srcLen ? whose(e.src, e.srcLen, false) : Found();
  // An advert is signed with the whole key, so it counts however far it came.
  if (advert && src.sure) heardRepeater(src.pub, e.snr4, flood && !e.hops);
  if (via.sure) heardRepeater(via.pub, e.snr4, true);
  // Who sent it just now: the last repeater in its path, or with no path whoever wrote it.
  if (via.sure) s_hogs.add(e.at, core::REPEATER, via.pub, 4, ms, e.sum, e.snr4);
  else if (e.viaLen) s_hogs.add(e.at, core::REPEATER, e.via, e.viaLen, ms, e.sum, e.snr4);
  else if (flood && !e.hops && src.sure) s_hogs.add(e.at, src.type == ADV_TYPE_REPEATER ? core::REPEATER : core::PERSON, src.pub, 4, ms, e.sum, e.snr4);
  else if (flood && !e.hops && e.srcLen) s_hogs.add(e.at, core::UNSURE, e.src, e.srcLen == 4 ? 3 : e.srcLen, ms, e.sum, e.snr4);
  else s_hogs.add(e.at, core::OTHER, none, 0, ms, e.sum, e.snr4);
}
void tick() {
  if (!g_node) return;
  static uint32_t gen = 0;
  if (!s_loaded) { s_loaded = true; loadWatch(); loadGroup(); loadAntenna(); gen = g_node->pktGen; s_hogs.roll(millis()); }
  if (g_node->pktGen - gen > InwNode::PKT_LOG_MAX) gen = g_node->pktGen - InwNode::PKT_LOG_MAX;
  // Two a pass: each looks through the contacts.
  for (int k = 0; k < 2 && gen != g_node->pktGen; k++) {
    const uint32_t back = g_node->pktGen - gen;
    gen++;
    packet(g_node->pktLog[(g_node->pktHead + InwNode::PKT_LOG_MAX - back) % InwNode::PKT_LOG_MAX]);
  }
  watchTick();
  rollTick();
}

void openWatch() { nav.push(new WatchView()); }
void openRoll() { nav.push(new RollView()); }
void openAntenna() { nav.push(new AntennaView()); }
void openHogs() { nav.push(new HogsView()); }
void forgetPeople() { s_n = s_reps = s_askers = 0; keepGroup(); keepWatch(); }

}  // namespace meshtools
#else
namespace meshtools {
void tick() {} bool wantsGps() { return false; }
void openWatch() {} void openRoll() {} void openAntenna() {} void openHogs() {}
String watchText() { return String(""); }
void onDirectMessage(const uint8_t*, const char*) {} void forgetPeople() {}
}
#endif
