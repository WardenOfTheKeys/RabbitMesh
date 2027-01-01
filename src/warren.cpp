// RabbitMesh: the companion (see warren.h). The rabbit earns XP and badges for what the Deck tools
// HEAR — never for transmitting anything. See xp_core.h for the scoring.
#include "warren.h"
#include "xp_core.h"
#include "tool_draw.h"
#include "wifidrive.h"
#include "wardrive.h"
#include "watch.h"
#include "watch_core.h"
#include "deck.h"
#include "node.h"
#include "app.h"
#include "audio_jingle.h"
#include "logstore.h"
#include "ui.h"
#include "rabbitmesh_ui.h"
#include <Preferences.h>

#if RABBITMESH && ((defined(INW_TDECK) && INW_TDECK) || (defined(INW_M9) && INW_M9)) && SCREEN_W == 320 && SCREEN_H == 240
#include "warren_companion.h"
#define RM_WARREN_COMPANION 1
#include "holiday_core.h"
#else
#define RM_WARREN_COMPANION 0
#endif

extern LogStore logs;

namespace warren {

using namespace xpcore;

static const char* shortStat(uint8_t st) {
  switch (st) {
    case ST_WIFI: return "networks"; case ST_OPEN: return "open nets"; case ST_BLE: return "bt devices";
    case ST_CAM: return "cameras"; case ST_TRACKER: return "trackers"; case ST_NEWREP: return "repeaters";
    case ST_METERS: return "metres"; case ST_CONTACTS: return "contacts"; default: return statName(st);
  }
}

static Totals s_t;
static bool s_loaded = false, s_dirty = false;
static uint32_t s_savedAt = 0;

// The counters as we last read them, to turn into "how many more since". A gauge that drops (a run
// restarted, a contact deleted) just re-bases: we never take XP away.
struct Last { uint32_t v[ST_COUNT]; bool have = false; };
static Last s_last;
static uint32_t s_meterRem = 0;          // metres not yet worth a 100 m of XP

// For the mood: XP earned in the last minute (a ring of 6 ten-second buckets).
static uint32_t s_bucket[6] = {}, s_bucketAt = 0;
static int s_bucketI = 0;

// Today's three quests, with the day they belong to and each one's base tally.
static Challenge s_q[3];
static uint32_t s_qDay = 0;
static bool s_qHave = false;

// ---- saving -----------------------------------------------------------------------------------
static void load() {
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-warren", true)) return;
  s_t.xp = p.getULong("xp", 0);
  size_t n = p.getBytesLength("stat");
  if (n == sizeof s_t.stat) p.getBytes("stat", s_t.stat, sizeof s_t.stat);
  s_t.badgeMask = p.getULong64("badges", 0);
  s_qDay = p.getULong("qday", 0);
  size_t qn = p.getBytesLength("quests");
  if (qn == sizeof s_q) { p.getBytes("quests", s_q, sizeof s_q); s_qHave = true; }
  p.end();
}
static void save() {
  Preferences p;
  if (!p.begin("rm-warren", false)) return;
  p.putULong("xp", s_t.xp);
  p.putBytes("stat", s_t.stat, sizeof s_t.stat);
  p.putULong64("badges", s_t.badgeMask);
  p.putULong("qday", s_qDay);
  if (s_qHave) p.putBytes("quests", s_q, sizeof s_q);
  p.end();
  s_dirty = false;
  s_savedAt = millis();
}

// ---- sounds -----------------------------------------------------------------------------------
static const ToneStep LEVEL_STEPS[] = {{784, 90}, {1046, 90}, {1318, 150}};
static const Jingle LEVEL_J = {"levelup", LEVEL_STEPS, 3, WAVE_TRIANGLE, true};
static const ToneStep BADGE_STEPS[] = {{1046, 70}, {1318, 70}, {1568, 70}, {2093, 160}};
static const Jingle BADGE_J = {"badge", BADGE_STEPS, 4, WAVE_TRIANGLE, true};

// ---- earning ----------------------------------------------------------------------------------
static void note(uint32_t gained) {
  if (!gained) return;
  s_dirty = true;
  // into the current ten-second bucket, for the mood
  s_bucket[s_bucketI] += gained;
}

// A gauge's rise since last time (never negative), re-basing to the new value.
static uint32_t rise(uint8_t s, uint32_t now) {
  const uint32_t was = s_last.have ? s_last.v[s] : now;
  s_last.v[s] = now;
  return now > was ? now - was : 0;
}

void tick() {
  if (!s_loaded) load();
  const uint32_t now = millis();

  // roll the mood buckets every 10 s
  if (now - s_bucketAt > 10000) {
    s_bucketAt = now;
    s_bucketI = (s_bucketI + 1) % 6;
    s_bucket[s_bucketI] = 0;
  }

  // read the tools (first pass only re-bases, so old totals don't all count as "new")
  const uint32_t wifi = wifidrive::wifiCount(), open = wifidrive::openCount(), ble = wifidrive::bleCount();
  const uint32_t cam = watch::count(watchcore::G_SURVEIL), trk = watch::count(watchcore::G_TRACKER);
  const uint32_t fol = watch::following(), rep = wardrive::newRepeaters();
  const uint32_t con = g_node ? (uint32_t)g_node->getNumContacts() : 0;
  const double distNow = deck::tripDistM();

  if (!s_last.have) {
    s_last.v[ST_WIFI] = wifi; s_last.v[ST_OPEN] = open; s_last.v[ST_BLE] = ble;
    s_last.v[ST_CAM] = cam; s_last.v[ST_TRACKER] = trk; s_last.v[ST_FOLLOW] = fol;
    s_last.v[ST_NEWREP] = rep; s_last.v[ST_CONTACTS] = con;
    s_last.v[ST_METERS] = (uint32_t)distNow;
    s_last.have = true;
  } else {
    note(s_t.bump(ST_WIFI, rise(ST_WIFI, wifi)));
    note(s_t.bump(ST_OPEN, rise(ST_OPEN, open)));
    note(s_t.bump(ST_BLE, rise(ST_BLE, ble)));
    note(s_t.bump(ST_CAM, rise(ST_CAM, cam)));
    note(s_t.bump(ST_TRACKER, rise(ST_TRACKER, trk)));
    note(s_t.bump(ST_FOLLOW, rise(ST_FOLLOW, fol)));
    note(s_t.bump(ST_NEWREP, rise(ST_NEWREP, rep)));
    note(s_t.bump(ST_CONTACTS, rise(ST_CONTACTS, con)));
    // distance: tripDistM resets between trips, so take only rises; XP per full 100 m
    const uint32_t dm = rise(ST_METERS, (uint32_t)distNow);
    if (dm) {
      s_t.stat[ST_METERS] += dm;
      s_meterRem += dm;
      while (s_meterRem >= 100) { s_meterRem -= 100; s_t.addXp(XP_PER_100M); note(XP_PER_100M); }
    }
  }

  // level up?
  static uint32_t s_lastLevel = 0;
  if (!s_lastLevel) s_lastLevel = s_t.level();
  const uint32_t lv = s_t.level();
  if (lv > s_lastLevel) {
    s_lastLevel = lv;
    jingle.play(&LEVEL_J);
    nav.toast((String("the rabbit reached level ") + lv + "!").c_str(), 3500);
    logs.add(LOG_INFO, "RabbitMesh level %lu", (unsigned long)lv);
    s_dirty = true;
  }

  // new badges?
  int got[8];
  const int n = s_t.earn(got, 8);
  if (n > 0) {
    size_t bn; const Badge* B = badges(bn);
    jingle.play(&BADGE_J);
    nav.toast((String("badge: ") + B[got[0]].name + (n > 1 ? " (+more)" : "")).c_str(), 3500);
    for (int i = 0; i < n; i++) logs.add(LOG_INFO, "RabbitMesh badge '%s'", B[got[i]].name);
    s_dirty = true;
  }

  // today's quests
  if (app::timeValid()) {
    const uint32_t day = app::now() / 86400;
    if (!s_qHave || day != s_qDay) {
      s_qDay = day;
      generate(day, s_t, s_q);
      s_qHave = true;
      s_dirty = true;
    }
  }

  // save now and then, not every tick (NVS wear)
  if (s_dirty && now - s_savedAt > 30000) save();
}

int addPlayXp(uint32_t n) {
  if (!s_loaded) load();
  static uint32_t day = 0, given = 0;
  const uint32_t today = app::timeValid() ? app::now() / 86400 : 0;
  if (today != day) { day = today; given = 0; }
  if (n > 60 - given) n = 60 - given;
  given += n;
  if (n) { s_t.addXp(n); note(n); }
  return (int)n;
}

void countMessageSent() {
  if (!s_loaded) load();
  note(s_t.bump(ST_MSGS, 1));
}

uint32_t level() { if (!s_loaded) load(); return s_t.level(); }
void levelProgress(uint32_t& into, uint32_t& cost) {
  if (!s_loaded) load();
  into = s_t.xpIntoLevel();
  cost = s_t.xpForNextLevel();
}
uint8_t mood() {
  uint32_t m = 0;
  for (int i = 0; i < 6; i++) m += s_bucket[i];
  return moodFromRate(m);
}

// ---- the screen -------------------------------------------------------------------------------
class WarrenView : public View {
public:
  void tick() override {
    const uint32_t now = millis();
    uint32_t interval = 500;
#if RM_WARREN_COMPANION
    if (showingRabbit()) interval = 100;
#endif
    if (now - _at >= interval) { _at = now; dirty = true; }
  }
#if RM_WARREN_COMPANION
  bool hasClock() override { return showingRabbit(); }
  bool headerBack() override { return !showingRabbit(); }
  void press() override {
    if (_tab == 0 && rabbitScene(nav.theme().scene)) {
      _stats = !_stats;
      _player.clear();
      dirty = true;
    }
  }
  bool backspace() override {
    if (_tab != 0 || !_stats) return false;
    _stats = false;
    dirty = true;
    return true;
  }
#endif
  void draw(Canvas& g) override {
#if RM_WARREN_COMPANION
    if (showingRabbit()) {
      const uint32_t now = millis();
      const bool valid = app::timeValid();
      const uint32_t epoch = valid ? app::now() : 0;
      const int id = warrencompanion::tile(nav.theme().scene);
      const auto performance = _player.update(id, valid && holidaycore::birthdayToday(), now);
      const warrencompanion::State scene = {
        s_t.level(), s_t.xpIntoLevel(), s_t.xpForNextLevel(), now / 100u,
        warren::mood(), valid ? clockText(epoch) : "--:--",
        valid ? dateText(epoch) : "", performance
      };
#if RM_SYSTEM_UI
      warrencompanion::draw(g,nav.theme(),scene,false);
      rmui::companionNav(g,nav.theme());
#else
      warrencompanion::draw(g,nav.theme(),scene);
#endif
      return;
    }
    drawHeader(g, "RabbitMesh", _tab == 0 && _stats ? "Show companion" : "Left / right");
#else
    drawHeader(g, "RabbitMesh", "</>: tab");
#endif
    tooldraw::WarrenModel m;
    m.tab = _tab;
    m.level = s_t.level(); m.xpInto = s_t.xpIntoLevel(); m.xpNext = s_t.xpForNextLevel(); m.xpTotal = s_t.xp;
    m.mood = warren::mood();
    size_t bn; const Badge* B = badges(bn);
    m.badgeTotal = (int)bn; m.badgeGot = s_t.badgeCount();

    if (_tab == 0) {
      auto head = [&](const char* fmt, uint8_t st) {
        if (m.nHead < 4) snprintf(m.head[m.nHead++], sizeof m.head[0], fmt, (unsigned long)s_t.stat[st]);
      };
      head("%lu networks", ST_WIFI);
      head("%lu cameras", ST_CAM);
      head("%lu trackers", ST_TRACKER);
      snprintf(m.head[m.nHead++], sizeof m.head[0], "%.1f mi driven", s_t.stat[ST_METERS] / 1609.34);
    } else if (_tab == 1) {
      m.total = (int)bn;
      // earned first, then the nearest locked ones
      static int order[64]; int k = 0;
      for (size_t i = 0; i < bn; i++) if (s_t.badgeMask & (1ull << i)) order[k++] = (int)i;
      for (size_t i = 0; i < bn; i++) if (!(s_t.badgeMask & (1ull << i))) order[k++] = (int)i;
      for (int i = 0; i < 6 && _first + i < (int)bn; i++) {
        const int bi = order[_first + i];
        tooldraw::WarrenRow& r = m.rows[m.nRows++];
        strlcpy(r.name, B[bi].name, sizeof r.name);
        strlcpy(r.sub, B[bi].how, sizeof r.sub);
        r.got = s_t.badgeMask & (1ull << bi);
      }
    } else {
      if (s_qHave) {
        for (int i = 0; i < 3; i++) {
          tooldraw::WarrenRow& r = m.rows[m.nRows++];
          r.quest = true;
          static const char* D[] = {"EASY", "MED", "HARD"};
          snprintf(r.name, sizeof r.name, "%s - %lu %s", D[s_q[i].diff], (unsigned long)s_q[i].target, shortStat(s_q[i].stat));
          const uint32_t pr = progress(s_q[i], s_t);
          r.pct = s_q[i].target ? (uint8_t)(pr * 100 / s_q[i].target) : 100;
          r.got = done(s_q[i], s_t);
          snprintf(r.sub, sizeof r.sub, "%lu / %lu", (unsigned long)pr, (unsigned long)s_q[i].target);
          snprintf(r.right, sizeof r.right, "+%lu XP", (unsigned long)challengeXp(s_q[i].diff));
        }
        strlcpy(m.foot, "new quests each day", sizeof m.foot);
      } else {
        strlcpy(m.foot, "quests start once the clock is set", sizeof m.foot);
      }
    }
#if RM_SYSTEM_UI
    rmui::stats(g,nav.theme(),m,millis());
    return;
#endif
    tooldraw::warren(g, nav.theme(), m, millis() / 1000.0f);
  }
  void rotate(int d) override {
    if (_tab != 1) return;
    size_t bn; badges(bn);
    const int maxFirst = (int)bn > 6 ? (int)bn - 6 : 0;
    _first = constrain(_first + d, 0, maxFirst);
    dirty = true;
  }
  bool roll(int dx, int dy) override {
#if RM_WARREN_COMPANION && defined(INW_M9) && INW_M9
    // The M9's Up key is the equivalent of tapping the rabbit. During a
    // scene show, restart it. Calendar greetings run on their own clock.
    if (dy < 0 && !dx && showingRabbit()) {
      _at = millis();
      if (_player.performing()) _player.replay(_at);
      else _player.tap(_at);
      dirty = true;
      return true;
    }
#endif
    if (dx) selectTab((uint8_t)((_tab + (dx > 0 ? 1 : 2)) % 3));
    if (dy) rotate(dy);
    return true;
  }
  void key(char c) override {
    if (c == 'a' || c == 'A') selectTab((_tab + 2) % 3);
    else if (c == 'd' || c == 'D') selectTab((_tab + 1) % 3);
  }
  bool touch(const TouchEvent& e) override {
#if RM_WARREN_COMPANION
    if (showingRabbit()) {
      if (e.type != TouchEvent::Tap) return false;
      if (_player.performing() && e.x >= 216 && e.y >= 101 && e.y < warrencompanion::kFooter) {
        _player.replay(millis()); dirty = true; return true;
      }
      switch (warrencompanion::hit(e.x, e.y)) {
        case warrencompanion::kBack: nav.pop(); return true;
        case warrencompanion::kStats: press(); return true;
        case warrencompanion::kBadges: selectTab(1); return true;
        case warrencompanion::kQuests: selectTab(2); return true;
        case warrencompanion::kPet:
          _at = millis(); _player.tap(_at); dirty = true; return true;
        default: return false;
      }
    }
#endif
    if (e.type == TouchEvent::Tap && e.y >= L::BODY_Y && e.y < L::BODY_Y + 20) {
      selectTab((uint8_t)constrain(e.x / (L::W / 3), 0, 2)); return true;
    }
    return false;
  }
  bool coasts() override { return false; }
private:
  void selectTab(uint8_t tab) {
    _tab = tab;
    _first = 0;
#if RM_WARREN_COMPANION
    _stats = false;
    _player.clear();
#endif
    dirty = true;
  }
#if RM_WARREN_COMPANION
  bool showingRabbit() const {
    return _tab == 0 && !_stats && rabbitScene(nav.theme().scene);
  }
  bool _stats = false;
  warrencompanion::Player _player;
#endif
  uint8_t _tab = 0;
  int _first = 0;
  uint32_t _at = 0;
};

void open() { if (!s_loaded) load(); nav.push(new WarrenView()); }

}  // namespace warren

// Share the existing packed portrait and all nine scenes with startup.
#if RM_WARREN_COMPANION
#include "rabbitmesh_splash.h"
#include "rabbitmesh_face_draw.h"
#if RM_SYSTEM_UI
#include "bricks_scene.h"
#include "burrow_scene.h"
#endif
#endif
