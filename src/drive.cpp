// RabbitMesh Drive mode (see drive.h).
#include "drive.h"
#include "deck.h"
#include "deck_core.h"
#include "drive_core.h"
#include "wardrive.h"
#include "wifidrive.h"
#include "flock.h"
#include "watch.h"
#include "watch_core.h"
#include "fieldtools.h"
#include "logstore.h"
#include "settings.h"
#include "needs.h"
#include "ui.h"
#include "rabbitmesh_ui.h"
#include "tool_draw.h"
#include "finds.h"

extern LogStore logs;

namespace drive {

static bool s_on = false;
static uint32_t s_startedAt = 0;
static bool s_startedTrip = false, s_startedWd = false, s_startedWifi = false;
static bool s_surveyed = false, s_scanned = false;   // it ran for some of the drive, at least
static char s_skipped[80] = "";              // what couldn't start, and why
// What happened on this drive and nothing from before it (drive_core.h): a trip, survey or WiFi
// wardrive already going carries its own totals, and one restarted on the way begins again at 0.
static struct { drivecore::Since<double> distM; drivecore::Since<uint32_t> movingS, stops, answered, newRep, wifi, open, bt, rows; } s_fig;
static drivecore::Slice s_found;             // which of the wardrive's finds are this drive's
struct Feed { template <typename F, typename V> void operator()(F& f, V now) const { f.feed(now); } };
struct Begin { template <typename F, typename V> void operator()(F& f, V now) const { f.begin(now); } };
template <typename Fn> static void eachFigure(Fn fn) {
  fn(s_fig.distM, deck::tripDistM()); fn(s_fig.movingS, (uint32_t)deck::tripMovingS());
  fn(s_fig.stops, (uint32_t)wardrive::stops()); fn(s_fig.answered, wardrive::answeredStops()); fn(s_fig.newRep, wardrive::newRepeaters());
  fn(s_fig.wifi, wifidrive::wifiCount()); fn(s_fig.open, wifidrive::openCount()); fn(s_fig.bt, wifidrive::bleCount());
  fn(s_fig.rows, wifidrive::rowsLogged());
}
static uint32_t findsNow() { const findscore::Finds* t = wifidrive::sessionFinds(); return t ? t->n : 0; }
static void feed() {
  eachFigure(Feed());
  s_found.feed(wifidrive::runId(), findsNow());
  s_surveyed |= wardrive::running();
  s_scanned |= wifidrive::running();
}
void tick() { if (s_on) feed(); }

// The figures at the end, kept for the summary page.
struct Summary {
  uint32_t secs = 0, movingS = 0, stops = 0, answered = 0, newRep = 0, wifi = 0, open = 0, bt = 0, rows = 0, cams = 0;
  uint32_t watch[watchcore::G_COUNT] = {};    // Watch's finds on this drive, by group
  uint16_t following = 0;
  double distM = 0;
  bool surveyUsed = false, wirelessUsed = false, camMap = false;
  char missing[56] = "";                      // gps or sd card not there at the end
  char trip[64] = "", wd[64] = "", wigle[64] = "", watchLog[64] = "";
};
static Summary s_last;
// The drive's own finds are still in memory: a wardrive started since has taken their place.
static bool reviewAvailable() {
  return !s_on && s_last.wirelessUsed && wifidrive::sessionFinds() && s_found.shows(wifidrive::runId());
}

bool on() { return s_on; }

static String fileOf(const char* path) {
  const char* f = strrchr(path, '/');
  return String(f ? f + 1 : path);
}
static String dist(double m) {
  char b[24];
  deckcore::distText(b, sizeof b, m, ui_settings.miles);
  return String(b);
}
// Minutes only, for the summary's TIME / MOVING box: "1h20m / 53m" fits, seconds don't.
static String hm(uint32_t s) {
  char b[16];
  if (s >= 3600) snprintf(b, sizeof b, "%luh%02lum", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60));
  else snprintf(b, sizeof b, "%lum", (unsigned long)((s + 30) / 60));
  return String(b);
}
static String hms(uint32_t s) {
  char b[16];
  if (s >= 3600) snprintf(b, sizeof b, "%luh%02lum", (unsigned long)(s / 3600), (unsigned long)(s / 60 % 60));
  else snprintf(b, sizeof b, "%lum%02lus", (unsigned long)(s / 60), (unsigned long)(s % 60));
  return String(b);
}

static void start() {
  s_skipped[0] = 0;
  s_startedTrip = !deck::tripOn();
  if (s_startedTrip) deck::tripSet(true);
  s_startedWd = false;
  if (field::rangeOn()) strlcat(s_skipped, "mesh survey (range test on) ", sizeof s_skipped);
  else if (!wardrive::running()) {
    wardrive::setRunning(true);
    s_startedWd = wardrive::running();
    if (!s_startedWd) strlcat(s_skipped, "mesh survey (couldn't start) ", sizeof s_skipped);
  }
  s_startedWifi = false;
  if (flockhunt::listening()) strlcat(s_skipped, "wifi/bt (watch listening) ", sizeof s_skipped);
  else if (!wifidrive::running()) {
    wifidrive::setRunning(true);
    s_startedWifi = wifidrive::running();
    if (!s_startedWifi) strlcat(s_skipped, "wifi/bt (couldn't start) ", sizeof s_skipped);
  }
  flockhunt::driveAlerts(true);
  watch::driveBegin();
  // after starting what it starts: those begin from 0
  eachFigure(Begin());
  s_found.begin(wifidrive::runId(), s_startedWifi ? 0 : findsNow());
  s_surveyed = s_scanned = false;
  s_startedAt = millis();
  s_on = true;
  logs.add(LOG_INFO, "drive mode on");
}

static void stop() {
  if (!s_on) return;
  Summary& m = s_last;
  m = Summary();
  m.secs = (millis() - s_startedAt) / 1000;
  feed();
  m.surveyUsed = s_surveyed;
  m.wirelessUsed = s_scanned;
  m.distM = s_fig.distM.value(); m.movingS = s_fig.movingS.value();
  m.stops = s_fig.stops.value(); m.answered = s_fig.answered.value(); m.newRep = s_fig.newRep.value();
  m.wifi = s_fig.wifi.value(); m.open = s_fig.open.value(); m.bt = s_fig.bt.value(); m.rows = s_fig.rows.value();
  for (uint8_t g = 1; g < watchcore::G_COUNT; g++) m.watch[g] = watch::driveCount(g);
  m.cams = flockhunt::camerasPassed();
  m.camMap = flockhunt::mappedCount() > 0;
  m.following = watch::driveFollowing();
  strlcpy(m.missing, needs::missing(needs::GPS | needs::SD_CARD).c_str(), sizeof m.missing);
  // only the files this drive put something in
  if (watch::driveLogged()) strlcpy(m.watchLog, watch::logPath(), sizeof m.watchLog);
  if (deck::tripGpxPoints()) strlcpy(m.trip, deck::tripGpx(), sizeof m.trip);
  if (m.stops) strlcpy(m.wd, wardrive::logPath(), sizeof m.wd);
  if (m.rows) strlcpy(m.wigle, wifidrive::logPath(), sizeof m.wigle);
  if (s_startedTrip) deck::tripSet(false);
  if (s_startedWd) wardrive::setRunning(false);
  if (s_startedWifi) wifidrive::setRunning(false);
  flockhunt::driveAlerts(false);
  s_on = false;
  logs.add(LOG_INFO, "drive mode off: %.0f m, %lu stops, %lu wifi, %lu bt", m.distM, (unsigned long)m.stops,
           (unsigned long)m.wifi, (unsigned long)m.bt);
}

// What Watch picked out, by group, only the ones it found ("3 surveillance, 12 trackers"); a
// tracker that looks like it's following you gets a line of its own, first.
static void watchLines(std::vector<String>& out, const uint32_t* n, uint16_t following) {
  if (following) out.push_back(String("!! ") + following + (following == 1 ? " tracker" : " trackers") + " may be following you: watch > watch live");
  String w;
  for (uint8_t g = 1; g < watchcore::G_COUNT; g++) {
    if (!n[g]) continue;
    if (w.length()) w += ", ";
    w += String(n[g]) + " " + watchcore::groupName(g);
  }
  out.push_back(String("watch  ") + (w.length() ? w : String("nothing flagged")));
}

// The dashboard (tool_draw.h): idle, driving, or the summary of the drive just stopped.
static void fill(tooldraw::DriveModel& m, tooldraw::DriveModel::Page page) {
  const uint8_t want = needs::GPS | needs::SD_CARD;
  m.page = page;
#if RM_SYSTEM_UI
  m.illustration=rmui::tripArt;
#endif
  m.needsMet = needs::met(want);
  strlcpy(m.needs, needs::missing(want).c_str(), sizeof m.needs);   // shown only when something is missing
  if (page == tooldraw::DriveModel::SUMMARY) {
    const Summary& s = s_last;
    strlcpy(m.time, hm(s.secs).c_str(), sizeof m.time);
    strlcpy(m.moving, hm(s.movingS).c_str(), sizeof m.moving);
    strlcpy(m.dist, dist(s.distM).c_str(), sizeof m.dist);
    m.stops = s.stops; m.answered = s.answered; m.newRep = s.newRep;
    m.wifi = s.wifi; m.open = s.open; m.bt = s.bt; m.cams = s.cams;
    m.meshOn = s.surveyUsed;
    m.wifiOn = s.wirelessUsed;
    m.canReview = reviewAvailable();
    m.camMap = s.camMap;
    std::vector<String> w;
    watchLines(w, s.watch, 0);
    strlcpy(m.watch, w.back().c_str() + 7, sizeof m.watch);     // past "watch  "
    m.following = s.following;
    auto file = [&](const char* tag, const char* path) {
      if (path[0] && m.nFiles < 5) snprintf(m.files[m.nFiles++], sizeof m.files[0], "%s  %s", tag, fileOf(path).c_str());
    };
    file("track", s.trip); file("mesh ", s.wd); file("wigle", s.wigle); file("watch", s.watchLog);
    if (s.wigle[0] && m.canReview && m.nFiles < 5) strlcpy(m.files[m.nFiles++], "#press: see them; upload wigle at wigle.net", sizeof m.files[0]);
    if (!m.nFiles) strlcpy(m.needs, s.missing[0] ? s.missing : "Nothing was logged on this drive", sizeof m.needs);
    return;
  }
  if (page == tooldraw::DriveModel::IDLE) {
    m.camMap = flockhunt::mappedCount() > 0;
    if (s_last.secs)
      snprintf(m.last, sizeof m.last, "%s in %s: %lu mesh stops, %lu wifi, %lu bt, %lu cameras", dist(s_last.distM).c_str(),
               hms(s_last.secs).c_str(), (unsigned long)s_last.stops, (unsigned long)s_last.wifi, (unsigned long)s_last.bt,
               (unsigned long)s_last.cams);
    return;
  }
  strlcpy(m.time, hms((millis() - s_startedAt) / 1000).c_str(), sizeof m.time);
  strlcpy(m.moving, hms(s_fig.movingS.value()).c_str(), sizeof m.moving);
  strlcpy(m.dist, dist(s_fig.distM.value()).c_str(), sizeof m.dist);
  m.meshOn = wardrive::running();
  m.stops = s_fig.stops.value(); m.answered = s_fig.answered.value(); m.newRep = s_fig.newRep.value();
  m.wifiOn = wifidrive::running();
  m.wifi = s_fig.wifi.value(); m.open = s_fig.open.value(); m.bt = s_fig.bt.value();
  m.camMap = flockhunt::mappedCount() > 0;
  uint32_t wn[watchcore::G_COUNT] = {};
  for (uint8_t g = 1; g < watchcore::G_COUNT; g++) wn[g] = watch::driveCount(g);
  m.cams = flockhunt::camerasPassed();
  std::vector<String> w;
  watchLines(w, wn, 0);
  strlcpy(m.watch, w.back().c_str() + 7, sizeof m.watch);
  m.following = watch::driveFollowing();
  strlcpy(m.skipped, s_skipped, sizeof m.skipped);
  m.phase = millis() / 1000.0f;
}

class SummaryView : public View {
public:
  void draw(Canvas& g) override {
    drawHeader(g, "Drive summary", reviewAvailable() ? "press: what was found" : "");
    tooldraw::DriveModel m;
    fill(m, tooldraw::DriveModel::SUMMARY);
    tooldraw::drive(g, nav.theme(), m);
  }
  // Every network and device the drive heard, on the device (no need to take the card out, and
  // it works with no GPS fix too).
  void press() override {
#if RM_SYSTEM_UI
    if (rabbitScene(nav.theme().scene) && !reviewAvailable()) { nav.pop(); return; }
#endif
    if (!reviewAvailable()) { nav.toast("nothing from this drive is in memory: its log is on the sd card", 3000); return; }
    finds::open(wifidrive::sessionFinds(), "Found on the drive", s_found.from, s_found.to);
  }
  void key(char k) override { if (k == 'v' || k == 'V') press(); }
#if RM_SYSTEM_UI && BOARD_HAS_TOUCH
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap || !rabbitScene(nav.theme().scene) || !rmtools::tripHit(e.x, e.y)) return false;
    press();
    return true;
  }
#endif
  bool coasts() override { return false; }
};
static void showSummary() { nav.push(new SummaryView()); }

String tileText() {
  if (!s_on) return s_last.secs ? String("last ") + dist(s_last.distM) : String("start a drive");
  return dist(s_fig.distM.value()) + " " + hms((millis() - s_startedAt) / 1000);
}

bool tripLabel(char* distance, size_t n, char* elapsed, size_t len) {
  if (!s_on && !s_last.secs) return false;
  deckcore::distText(distance, n, s_on ? s_fig.distM.value() : s_last.distM, ui_settings.miles);
  strlcpy(elapsed, hms(s_on ? (millis() - s_startedAt) / 1000 : s_last.secs).c_str(), len);
  return true;
}

class DriveView : public View {
public:
  void tick() override { if (millis() - _at > (s_on ? 150u : 1000u)) { _at = millis(); dirty = true; } }   // the dot pulses
  void draw(Canvas& g) override {
    drawHeader(g, "Drive mode", s_on ? "press: stop" : flockhunt::mappedCount() ? "press: start" : "c: camera map");
    tooldraw::DriveModel m;
    fill(m, s_on ? tooldraw::DriveModel::DRIVING : tooldraw::DriveModel::IDLE);
    tooldraw::drive(g, nav.theme(), m);
  }
  void press() override {
    if (s_on) { stop(); showSummary(); }
    else {
      start();
      if (s_skipped[0]) nav.toast((String("on, without ") + s_skipped).c_str(), 4000);
      else nav.toast(flockhunt::mappedCount() ? "drive mode on" : "drive mode on: no camera map, so no camera warnings", 3000);
    }
    dirty = true;
  }
  // c: get the camera map (before a drive: the drive's WiFi + BT log needs the same radio).
  void key(char k) override {
    if ((k == 'c' || k == 'C') && !s_on) { flockhunt::updateMap(); dirty = true; }
  }
#if RM_SYSTEM_UI && BOARD_HAS_TOUCH
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap || !rabbitScene(nav.theme().scene) || !rmtools::tripHit(e.x, e.y)) return false;
    press();
    return true;
  }
#endif
  bool coasts() override { return false; }
private:
  uint32_t _at = 0;
};

void open() { nav.push(new DriveView()); }

}  // namespace drive
