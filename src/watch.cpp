// RabbitMesh Watch (see watch.h).
#include "watch.h"
#include <SD.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include "app.h"
#include "audio_jingle.h"
#include "dataio.h"
#include "fox.h"
#include "gps.h"
#include "logstore.h"
#include "regional.h"
#include "ui.h"
#include "watch_core.h"
#include "tool_draw.h"
#include "flock.h"
#include "wifidrive.h"
#include "spots.h"
#include "spots_core.h"
#include <BLEDevice.h>

extern LogStore logs;

namespace watch {

using namespace watchcore;

// ---- what's been seen ------------------------------------------------------------------------------
struct Seen {
  uint8_t mac[6];
  uint8_t kind, conf, flags;
  bool ble, pub, used, alerted, followAlerted, mine;
  const char* label;
  char name[24];                    // an SSID, a Bluetooth name, a Pwnagotchi's or a drone's serial
  int8_t rssi;
  uint8_t ch;
  uint32_t firstMs, lastMs, loggedMs;
  Trail trail;
  RemoteId rid;
  bool haveRid;
  TallyMark run, drive;             // counted since power-on (or a clear), and on this drive
  char note[48];                    // "37 frames ch 6", "twin of aa:bb:...", where a drone said it was
  bool ap;                          // a WiFi network (it beacons, a scan finds it), not just a transmitter
  bool same;                        // a drone already listed under another of its addresses: same serial
  uint8_t verdict;                  // what you said it is (spots.h)
  uint32_t ownMs;                   // when this very address was last heard (lastMs: the drone, from any)
  uint32_t ridAt;                   // when it last said where it is, ms; 0 never
};
// What it counts as: the match, unless you've seen it and said otherwise.
static uint8_t grp(const Seen& s) {
  if (s.same || s.verdict == spotcore::V_NOT) return G_NONE;
  if (s.verdict == spotcore::V_SOUND) return G_SOUND;
  if (s.verdict == spotcore::V_CAMERA) return groupOf(s.kind) == G_ROOM ? G_ROOM : G_SURVEIL;
  return groupOf(s.kind);
}
static const char* said(const Seen& s) {
  return s.verdict == spotcore::V_NOT ? "not a camera" : s.verdict == spotcore::V_SOUND ? "confirmed sound sensor"
       : s.verdict == spotcore::V_CAMERA ? "confirmed camera" : saidAs(s.kind, s.conf);
}
// Cameras and sound sensors are fixed things worth remembering by place, and worth your answer.
static bool fixedKind(uint8_t k) { return groupOf(k) == G_SURVEIL || groupOf(k) == G_SOUND || k == K_CAMERA || k == K_RING; }
static constexpr int CAP = 256;                 // ~50 KB of PSRAM
static Seen* s_seen = nullptr;     // in PSRAM: internal RAM is kept for WiFi, Bluetooth and HTTPS
static Tally s_count, s_drive;     // since power-on or the last clear; on the drive
static uint32_t s_total = 0;
static uint32_t s_driveRows = 0;   // log rows written on the drive

static Seen* table() {
  if (!s_seen) s_seen = (Seen*)heap_caps_calloc(CAP, sizeof(Seen), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return s_seen;
}

// ---- settings: which groups alert, sounds, your own tags -------------------------------------------
static bool s_loaded = false, s_sound = true;
// surveillance, trackers, hacking, drones on; room check and skimmers off (hobby gear has the same
// modules: the skimmer check is where they mean something)
static bool s_alertOn[G_COUNT] = {false, true, true, false, true, true, false, true};
static uint8_t s_mineMacs[16][6];
static uint8_t s_mineN = 0;
static bool s_onMap = true;                   // show finds on the map
static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-watch", true)) return;
  for (int g = 1; g < G_COUNT; g++) { char k[4] = {'a', (char)('0' + g), 0}; s_alertOn[g] = p.getBool(k, s_alertOn[g]); }
  s_sound = p.getBool("snd", true);
  s_onMap = p.getBool("map", true);
  s_mineN = (uint8_t)(p.getBytes("mine", s_mineMacs, sizeof s_mineMacs) / 6);
  p.end();
}
static void save() {
  Preferences p;
  if (!p.begin("rm-watch", false)) return;
  for (int g = 1; g < G_COUNT; g++) { char k[4] = {'a', (char)('0' + g), 0}; p.putBool(k, s_alertOn[g]); }
  p.putBool("snd", s_sound);
  p.putBool("map", s_onMap);
  p.putBytes("mine", s_mineMacs, s_mineN * 6);
  p.end();
}
static bool isMine(const uint8_t* mac) {
  for (int i = 0; i < s_mineN; i++) if (!memcmp(s_mineMacs[i], mac, 6)) return true;
  return false;
}
static void setMine(const uint8_t* mac, bool on) {
  load();
  for (int i = 0; i < s_mineN; i++)
    if (!memcmp(s_mineMacs[i], mac, 6)) {
      if (!on) { memmove(s_mineMacs[i], s_mineMacs[i + 1], (s_mineN - i - 1) * 6); s_mineN--; save(); }
      return;
    }
  if (!on) return;
  if (s_mineN == 16) { memmove(s_mineMacs[0], s_mineMacs[1], 15 * 6); s_mineN = 15; }
  memcpy(s_mineMacs[s_mineN++], mac, 6);
  save();
}

// ---- the log ---------------------------------------------------------------------------------------
static char s_logPath[64] = "";
static uint32_t s_logTriedAt = 0;
static String s_logBuf;
static uint32_t s_logFlushAt = 0;
static void openLog() {
  // one file per session; with no card yet, looked for again each minute (a card put in later works)
  if (s_logPath[0] || (s_logTriedAt && millis() - s_logTriedAt < 60000)) return;
  s_logTriedAt = millis() | 1;
  if (!sdMount()) return;
  if (!SD.exists("/rabbit")) SD.mkdir("/rabbit");
  if (!SD.exists("/rabbit/watch")) SD.mkdir("/rabbit/watch");
  if (app::timeValid()) {
    const time_t t = (time_t)app::now() + regional::offsetMin(app::now()) * 60;
    struct tm tm;
    gmtime_r(&t, &tm);
    snprintf(s_logPath, sizeof s_logPath, "/rabbit/watch/watch-%04d%02d%02d-%02d%02d%02d.csv", tm.tm_year + 1900,
             tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
  } else {
    snprintf(s_logPath, sizeof s_logPath, "/rabbit/watch/watch-up%lu.csv", (unsigned long)(millis() / 1000));
  }
  File f = SD.open(s_logPath, FILE_WRITE);
  if (!f) { s_logPath[0] = 0; return; }
  f.println("time_utc,lat,lon,group,kind,whose,confidence,mac,radio,name,rssi_dbm,channel,away,following,note");
  f.close();
}
static void logFlush() {
  s_logFlushAt = millis();
  if (!s_logBuf.length()) return;
  if (s_logPath[0] && sdMounted()) {
    File f = SD.open(s_logPath, FILE_APPEND);
    if (f) { f.print(s_logBuf); f.close(); }
    else sdWriteFailed("watch log");
  }
  s_logBuf = "";
}
static void csvSafe(char* out, size_t cap, const char* in) {   // no commas, quotes or control characters
  size_t o = 0;
  for (; in && *in && o + 1 < cap; in++) out[o++] = (*in == ',' || *in == '"' || (uint8_t)*in < 0x20) ? ' ' : *in;
  out[o] = 0;
}
static void logRow(const Seen& s, bool have, double la, double lo, bool follow) {
  openLog();
  if (!s_logPath[0]) return;
  char iso[24] = "";
  if (app::timeValid()) {
    const time_t t = (time_t)app::now();
    struct tm tm;
    gmtime_r(&t, &tm);
    strftime(iso, sizeof iso, "%Y-%m-%dT%H:%M:%SZ", &tm);
  }
  char where[32] = ",";
  if (have) snprintf(where, sizeof where, "%.6f,%.6f", la, lo);
  char nm[28], note[52];
  csvSafe(nm, sizeof nm, s.name);
  csvSafe(note, sizeof note, s.note);
  char row[290];
  snprintf(row, sizeof row, "%s,%s,%s,%s,%s,%s,%02x:%02x:%02x:%02x:%02x:%02x,%s,%s,%d,%u,%s,%s,%s\n", iso, where,
           s.same ? groupName(G_DRONE) : groupName(grp(s)), s.verdict ? said(s) : kindName(s.kind), s.label ? s.label : "", confName(s.conf), s.mac[0], s.mac[1],
           s.mac[2], s.mac[3], s.mac[4], s.mac[5], s.ble ? "ble" : "wifi", nm, s.rssi, s.ch, (s.flags & F_AWAY) ? "yes" : "no",
           follow ? "yes" : "no", note);
  s_logBuf += row;
  s_driveRows++;
}

// ---- alerts ----------------------------------------------------------------------------------------
static const ToneStep ALERT_STEPS[] = {{1200, 70}, {0, 30}, {1600, 70}, {0, 30}, {2200, 120}};
static const Jingle ALERT_J = {"wt-alert", ALERT_STEPS, 5, WAVE_SQUARE, false};
static const ToneStep FOLLOW_STEPS[] = {{660, 160}, {0, 60}, {660, 160}, {0, 60}, {990, 300}};
static const Jingle FOLLOW_J = {"wt-follow", FOLLOW_STEPS, 5, WAVE_TRIANGLE, false};

// First sight worth a word: surveillance and hacking tools at medium or better, any attack, a
// drone's Remote ID. Trackers say nothing until they look like they're following; the room check
// and maker-only drones are a list to look at, not an alarm.
static bool worthAlert(const Seen& s) {
  const uint8_t g = grp(s);
  if (!s_alertOn[g]) return false;
  if (s.verdict) return true;                                  // you've seen it: a camera or a sound sensor
  switch (g) {
    case G_SURVEIL: case G_SOUND: return s.conf >= C_MED;
    case G_HACKER: return s.conf >= C_MED || s.kind == K_DEAUTH || s.kind == K_EVILTWIN;
    case G_DRONE: return s.haveRid;
    default: return false;
  }
}
// A tracker by the name on it: Apple's network carries other makers' tags too.
static const char* trackerName(const Seen& s) { return s.kind == K_AIRTAG && s.label ? s.label : kindName(s.kind); }
static String ridPlace(const RemoteId& r);      // "320 m NE, 60 m up", or ""
static void alert(const Seen& s, bool follow) {
  if (s_sound) jingle.play(follow ? &FOLLOW_J : &ALERT_J);
  char title[48], text[96];
  if (follow) {
    const char* n = trackerName(s);
    snprintf(title, sizeof title, "%s %s may be following you", strchr("AEIOUaeiou", n[0]) ? "an" : "a", n);
    snprintf(text, sizeof text, "heard at %u places %.1f km apart over %lu min%s", s.trail.n, s.trail.spreadM() / 1000.0,
             (unsigned long)(s.trail.spanS() / 60), (s.flags & F_AWAY) ? ", away from its owner" : "");
  } else {
    snprintf(title, sizeof title, "%s nearby", said(s));
    if (s.haveRid) {
      const String at = ridPlace(s.rid);
      snprintf(text, sizeof text, "%s  %s", s.name, at.length() ? at.c_str() : "no position from it yet");
    } else snprintf(text, sizeof text, "%s%s%s  %d dBm  (%s)", s.label ? s.label : "", s.name[0] ? " " : "", s.name, s.rssi,
                    s.verdict ? "you saw it" : (String(confName(s.conf)) + " confidence").c_str());
  }
  nav.banner(title, text, follow ? 12000 : 6000, nullptr, follow ? Nav::BANNER_URGENT : Nav::BANNER_ALERT);
  logs.add(LOG_INFO, "watch: %.38s", title);
}

// ---- noting a sighting -----------------------------------------------------------------------------
static bool fixNow(double& la, double& lo) {
  if (!gps.fresh()) return false;
  la = gps.fix().lat; lo = gps.fix().lon;
  return !(la == 0 && lo == 0);
}
static Seen* note(const Match& m, const uint8_t* mac, bool ble, bool pub, const char* name, int8_t rssi, uint8_t ch) {
  Seen* t = table();
  if (!t || !m.hit()) return nullptr;
  // A Flock guess from a module maker's prefix or a bare serial is the Flock hunt's to judge (its
  // probe fingerprint, and "Liteon radio, as in laptops": flock_core.h): listed here it
  // would call every Liteon laptop and printer a camera.
  if (m.kind == K_FLOCK && m.conf == C_LOW) return nullptr;
  load();
  const uint32_t now = millis();
  Seen* s = nullptr;
  for (int i = 0; i < CAP; i++) if (t[i].used && t[i].ble == ble && !memcmp(t[i].mac, mac, 6)) { s = &t[i]; break; }
  bool isNew = false;
  if (!s) {
    // Full: what goes first is what matters least: a shop beacon or a room-check device before
    // anything else, and a tracker that has been with you in two or more places last of all
    // (its trail is how "following you" is told). Within that, the longest unheard.
    auto keep = [](const Seen& x) -> int {
      if (isTracker(x.kind) && !x.mine && (x.trail.n >= 2 || x.followAlerted)) return 2;
      return groupOf(x.kind) == G_ROOM && !x.verdict ? 0 : 1;
    };
    s = &t[0];
    for (int i = 0; i < CAP; i++) {
      if (!t[i].used) { s = &t[i]; break; }
      const int ki = keep(t[i]), ks = keep(*s);
      if (ki < ks || (ki == ks && t[i].lastMs < s->lastMs)) s = &t[i];
    }
    *s = Seen();
    memcpy(s->mac, mac, 6);
    s->ble = ble; s->pub = pub; s->used = true;
    s->firstMs = now;
    s->mine = isMine(mac);
    isNew = true;
    s_total++;
  }
  const bool better = m.conf > s->conf || (s->kind != m.kind && isNew);
  if (isNew || m.conf >= s->conf) { s->kind = m.kind; s->conf = m.conf; s->label = m.label; }
  if (fixedKind(s->kind)) {
    s->verdict = spots::verdict(mac, ble);
    if (spotcore::keepsAddress(mac, ble, pub)) spots::heard(mac, ble, s->kind);
  }
  s_count.note(s->run, grp(*s));
  s_drive.note(s->drive, grp(*s));
  s->flags |= m.flags;
  if (!(m.flags & F_AWAY) && isTracker(m.kind) && reportsOwner(m.kind)) s->flags &= ~F_AWAY;   // back with its owner
  if (name && name[0]) { strncpy(s->name, name, sizeof s->name - 1); s->name[sizeof s->name - 1] = 0; }
  s->rssi = rssi; s->ch = ch; s->lastMs = s->ownMs = now;
  double la = 0, lo = 0;
  const bool have = fixNow(la, lo);
  const uint32_t secs = now / 1000;
  if (have) s->trail.add(la, lo, secs); else s->trail.heard(secs);
  const bool follow = !s->mine && watchcore::following(s->kind, s->flags, s->trail);
  if (isNew || better || (follow && !s->followAlerted) || now - s->loggedMs > 60000) {
    logRow(*s, have, la, lo, follow);
    s->loggedMs = now;
  }
  if (!s->mine && !s->alerted && !s->haveRid && worthAlert(*s)) { s->alerted = true; alert(*s, false); }
  if (follow && !s->followAlerted && s_alertOn[G_TRACKER]) { s->followAlerted = true; alert(*s, true); }
  return s;
}

static Twins s_twins;
// beacon: it's the network's own announcement or a scan result. A probe response names the network
// too, but isn't held to it, so it isn't used to call two of them twins (as SquachWatch does).
static void network(const uint8_t* bssid, const char* ssid, bool encrypted, int8_t rssi, uint8_t ch, bool beacon) {
  uint8_t other[6];
  if (beacon && s_twins.beacon(bssid, ssid, encrypted, other, millis())) {
    Match t;
    t.kind = K_EVILTWIN; t.conf = C_MED; t.label = encrypted ? "secured twin" : "open twin";
    Seen* s = note(t, bssid, false, true, ssid, rssi, ch);
    if (s) s->ap = true;
    if (s) snprintf(s->note, sizeof s->note, "twin of %02x:%02x:%02x:%02x:%02x:%02x", other[0], other[1], other[2], other[3], other[4], other[5]);
    return;
  }
  const Match m = watchcore::wifi(bssid, ssid);
  if (!m.hit()) return;
  Seen* s = note(m, bssid, false, !(bssid[0] & 0x02), ssid, rssi, ch);
  if (s) s->ap = true;
}
void seenWifi(const uint8_t* bssid, const char* ssid, bool encrypted, int8_t rssi, uint8_t ch) {
  network(bssid, ssid, encrypted, rssi, ch, true);
}

struct RidEv { uint8_t mac[6] = {}; bool ble = false, pub = false, dji = false; int8_t rssi = 0; uint8_t ch = 0; RemoteId rid; };
static void droneHeard(const RidEv& e);
void seenBle(const uint8_t* mac, bool publicAddr, const char* name, const uint8_t* payload, size_t len, int8_t rssi) {
  const Match m = ble(mac, publicAddr, name, payload, len);
  if (!m.hit()) return;
  if (m.kind == K_DRONE) {
    RidEv e;
    memcpy(e.mac, mac, 6);
    e.ble = true; e.pub = publicAddr; e.rssi = rssi;
    if (ridFromBle(payload, len, e.rid)) { droneHeard(e); return; }
  }
  note(m, mac, true, publicAddr, name, rssi, 0);
}

// ---- drones -----------------------------------------------------------------------------------------
// A drone says one thing at a time (who it is, where it is, where its pilot is), and some say it on
// Bluetooth and WiFi at once from different addresses: what each frame held is added up, and one
// serial number is one drone, whatever it sends from.
static void droneHeard(const RidEv& e) {
  Match m;
  m.kind = K_DRONE; m.conf = C_HIGH; m.label = e.dji ? "DJI DroneID" : "Remote ID"; m.flags = F_EXACT;
  Seen* s = note(m, e.mac, e.ble, e.pub, nullptr, e.rssi, e.ch);
  if (!s) return;
  const uint32_t now = millis();
  ridAbsorb(s->rid, e.rid);
  s->haveRid = true;
  if (s->rid.haveBasic) {
    strncpy(s->name, s->rid.serial, sizeof s->name - 1); s->name[sizeof s->name - 1] = 0;
    Seen* first = nullptr;                     // the row it's shown in
    for (int i = 0; i < CAP; i++) {
      Seen& x = s_seen[i];
      if (&x != s && x.used && !x.same && x.haveRid && x.rid.haveBasic && !strcmp(x.rid.serial, s->rid.serial)) { first = &x; break; }
    }
    if (s->same && !first) s->same = false;    // that row is gone: this is it now
    else if (first) {
      if (!s->same) { s->same = true; s_count.note(s->run, G_NONE); s_drive.note(s->drive, G_NONE); }
      ridAbsorb(first->rid, e.rid);
      first->rssi = e.rssi; first->lastMs = now; first->ch = e.ch;
      s = first;
    }
  }
  if (e.rid.haveLoc) {
    const bool firstPlace = !s->ridAt;
    s->ridAt = now ? now : 1;
    snprintf(s->note, sizeof s->note, "it says it's at %.5f %.5f", (double)s->rid.lat, (double)s->rid.lon);
    double la = 0, lo = 0;
    const bool have = fixNow(la, lo);
    if (firstPlace) { logRow(*s, have, la, lo, false); s->loggedMs = now; }
  }
}
// "320 m NE, 60 m up": where a drone says it is, from here.
static String whereFromMe(float la, float lo);
static String ridPlace(const RemoteId& r) {
  if (!r.haveLoc) return String("");
  String t = whereFromMe(r.lat, r.lon);
  if (r.haveHeight) t += String(", ") + (int)lroundf(r.heightM) + " m up";
  return t;
}
// Its word about where it is, for the fox hunt: empty if this isn't a drone, or it hasn't said lately.
String droneSays(const uint8_t* mac, bool ble) {
  Seen* t = s_seen;
  for (int i = 0; t && i < CAP; i++) {
    if (!t[i].used || t[i].ble != ble || memcmp(t[i].mac, mac, 6)) continue;
    int k = i;
    if (t[i].same) for (int j = 0; j < CAP; j++) if (t[j].used && !t[j].same && t[j].haveRid && !strcmp(t[j].rid.serial, t[i].rid.serial)) k = j;
    if (!t[k].ridAt || millis() - t[k].ridAt > 30000) return String("");
    return ridPlace(t[k].rid);
  }
  return String("");
}
// Every Bluetooth advert as it comes in (the Bluetooth task): the scans keep one per device, and a
// drone needs several to say everything. Anything that isn't a drone's leaves here at once.
static void pushRid(const RidEv& e);
static void onAdvert(esp_gap_ble_cb_event_t ev, esp_ble_gap_cb_param_t* p) {
  if (ev != ESP_GAP_BLE_SCAN_RESULT_EVT || p->scan_rst.search_evt != ESP_GAP_SEARCH_INQ_RES_EVT) return;
  RidEv e;
  if (!ridFromBle(p->scan_rst.ble_adv, (size_t)p->scan_rst.adv_data_len + p->scan_rst.scan_rsp_len, e.rid)) return;
  memcpy(e.mac, p->scan_rst.bda, 6);
  e.ble = true; e.pub = p->scan_rst.ble_addr_type == BLE_ADDR_TYPE_PUBLIC; e.rssi = (int8_t)p->scan_rst.rssi;
  pushRid(e);
}
void hearAdverts() { BLEDevice::setCustomGapHandler(onAdvert); }

// ---- from the sniffer (the WiFi task) --------------------------------------------------------------
enum : uint8_t { EV_BEACON, EV_ANSWER, EV_PWN, EV_OUI };
struct Ev {
  uint8_t type, mac[6], ch;
  int8_t rssi;
  bool enc;
  char text[33];                    // an SSID, a Pwnagotchi's name
};
static constexpr int RING = 24;
static Ev s_ring[RING];
static volatile int s_head = 0, s_tail = 0;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static Deauth s_deauth;
static volatile bool s_deauthFired = false;
static uint8_t s_deauthWho[6];
static uint8_t s_deauthBurst = 0, s_deauthCh = 0;
static bool s_deauthOne = false;
// Beacons come ten a second from every AP: each address goes through once in 5 s.
struct Recent { uint8_t mac[6]; uint32_t at; };
static Recent s_recent[24];
static int s_recentNext = 0;

static bool recently(const uint8_t* mac, uint32_t now, uint32_t ms) {
  for (auto& r : s_recent) if (r.at && now - r.at < ms && !memcmp(r.mac, mac, 6)) return true;
  Recent& r = s_recent[s_recentNext];
  s_recentNext = (s_recentNext + 1) % 24;
  memcpy(r.mac, mac, 6);
  r.at = now | 1;
  return false;
}
static void push(const Ev& e) {
  portENTER_CRITICAL(&s_mux);
  const int next = (s_head + 1) % RING;
  if (next != s_tail) { s_ring[s_head] = e; s_head = next; }
  portEXIT_CRITICAL(&s_mux);
}
static bool pop(Ev& e) {
  bool got = false;
  portENTER_CRITICAL(&s_mux);
  if (s_tail != s_head) { e = s_ring[s_tail]; s_tail = (s_tail + 1) % RING; got = true; }
  portEXIT_CRITICAL(&s_mux);
  return got;
}

static constexpr int RID_RING = 10;
static RidEv s_rid[RID_RING];
static volatile int s_ridHead = 0, s_ridTail = 0;
static void pushRid(const RidEv& e) {
  portENTER_CRITICAL(&s_mux);
  const int next = (s_ridHead + 1) % RID_RING;
  if (next != s_ridTail) { s_rid[s_ridHead] = e; s_ridHead = next; }
  portEXIT_CRITICAL(&s_mux);
}
static bool popRid(RidEv& e) {
  bool got = false;
  portENTER_CRITICAL(&s_mux);
  if (s_ridTail != s_ridHead) { e = s_rid[s_ridTail]; s_ridTail = (s_ridTail + 1) % RID_RING; got = true; }
  portEXIT_CRITICAL(&s_mux);
  return got;
}

void frame(const uint8_t* f, int len, int8_t rssi, uint8_t ch) {
  if (!f || len < 24) return;
  const uint8_t type = (f[0] >> 2) & 3, sub = (f[0] >> 4) & 0xF;
  const uint32_t now = millis();
  // deauthentication and disassociation: counted here, a burst is an attack
  if (type == 0 && (sub == 12 || sub == 10)) {
    bool bcast = true;
    for (int i = 4; i < 10; i++) if (f[i] != 0xFF) { bcast = false; break; }
    uint8_t who[6], burst = 0;
    memset(who, 0xFF, 6);
    portENTER_CRITICAL(&s_mux);
    const bool fired = s_deauth.frame(f + 10, bcast, now, who, &burst);
    if (fired && !s_deauthFired) {
      memcpy(s_deauthWho, who, 6);
      s_deauthOne = memcmp(who, "\xff\xff\xff\xff\xff\xff", 6) != 0;
      s_deauthBurst = burst; s_deauthCh = ch; s_deauthFired = true;
    }
    portEXIT_CRITICAL(&s_mux);
    return;
  }
  // a drone's Remote ID, in a beacon or a NAN frame, or DJI's own
  if (type == 0 && (sub == 8 || sub == 5 || sub == 13)) {
    RidEv r;
    if (ridFromFrame(f, len, r.rid, &r.dji)) {
      if (recently(f + 10, now, 1000)) return;
      memcpy(r.mac, f + 10, 6);
      r.pub = !(f[10] & 0x02); r.rssi = rssi; r.ch = ch;
      pushRid(r);
      return;
    }
  }
  // beacons and probe responses: the network, a Pwnagotchi
  if (type == 0 && (sub == 8 || sub == 5) && len > 38) {
    const uint8_t* bssid = f + 16;
    const int ieLen = len - 36 - 4;                      // less the frame check sequence
    if (ieLen <= 2) return;
    const uint8_t* ies = f + 36;
    Ev e = {};
    e.ch = ch; e.rssi = rssi;
    char pwn[33];
    uint8_t who[6];
    memcpy(who, f + 10, 6);
    if (pwnagotchi(f, (size_t)len, pwn, sizeof pwn, who)) {
      if (recently(who, now, 30000)) return;
      e.type = EV_PWN; memcpy(e.mac, who, 6); strncpy(e.text, pwn, 32);
      push(e);
      return;
    }
    if (recently(bssid, now, 5000)) return;
    e.type = sub == 8 ? EV_BEACON : EV_ANSWER; memcpy(e.mac, bssid, 6);
    e.enc = (f[34] & 0x10) != 0;                          // capability: privacy
    if (ies[0] == 0 && ies[1] <= 32 && 2 + ies[1] <= ieLen) { memcpy(e.text, ies + 2, ies[1]); e.text[ies[1]] = 0; }
    push(e);
    return;
  }
  // anything else: the transmitter's prefix (a camera or a body cam talking to its network)
  const uint8_t* tx = f + 10;
  if (tx[0] & 0x01) return;                               // group addresses aren't transmitters
  const Match m = byOui(tx);
  if (!m.hit() || m.kind == K_FLOCK) return;              // Flock's own frames are the Flock hunt's
  if (recently(tx, now, 10000)) return;
  Ev e = {};
  e.type = EV_OUI; memcpy(e.mac, tx, 6); e.ch = ch; e.rssi = rssi;
  push(e);
}

// ---- the loop ----------------------------------------------------------------------------------------
void tick() {
  Ev e;
  for (int k = 0; k < 16 && pop(e); k++) {
    switch (e.type) {
      case EV_BEACON: case EV_ANSWER: network(e.mac, e.text, e.enc, e.rssi, e.ch, e.type == EV_BEACON); break;
      case EV_PWN: {
        Match m; m.kind = K_HACKER; m.conf = C_HIGH; m.label = "Pwnagotchi"; m.flags = F_EXACT;
        note(m, e.mac, false, !(e.mac[0] & 0x02), e.text, e.rssi, e.ch);
        break;
      }
      case EV_OUI: {
        const Match m = byOui(e.mac);
        note(m, e.mac, false, true, nullptr, e.rssi, e.ch);
        break;
      }
    }
  }
  RidEv r;
  for (int k = 0; k < RID_RING && popRid(r); k++) droneHeard(r);
  // A drone's alert waits up to 4 s for it to say who and where it is, so it can say so too.
  static uint32_t droneAt = 0;
  if (s_seen && millis() - droneAt > 500) {
    droneAt = millis();
    for (int i = 0; i < CAP; i++) {
      Seen& s = s_seen[i];
      if (!s.used || !s.haveRid || s.alerted || s.same || !worthAlert(s)) continue;
      if (!(s.rid.haveBasic && s.rid.haveLoc) && droneAt - s.firstMs < 4000) continue;
      s.alerted = true;
      alert(s, false);
    }
  }
  if (s_deauthFired) {
    uint8_t who[6], burst, ch;
    bool one;
    portENTER_CRITICAL(&s_mux);
    memcpy(who, s_deauthWho, 6); burst = s_deauthBurst; ch = s_deauthCh; one = s_deauthOne;
    s_deauthFired = false;
    portEXIT_CRITICAL(&s_mux);
    Match m; m.kind = K_DEAUTH; m.conf = C_MED; m.label = one ? "deauth flood" : "deauth-all flood";
    Seen* s = note(m, who, false, true, nullptr, 0, ch);
    if (s) {
      snprintf(s->note, sizeof s->note, "%u frames in 3 s, ch %u", burst, ch);
      s->alerted = false;                                  // each new flood is news
      if (worthAlert(*s)) { s->alerted = true; alert(*s, false); }
    }
  }
  if (s_logBuf.length() && (millis() - s_logFlushAt > 5000 || s_logBuf.length() > 4096)) logFlush();
}

uint32_t count(uint8_t group) { return group < G_COUNT ? s_count.n[group] : 0; }
uint32_t total() { return s_total; }
void driveBegin() { s_drive.begin(); s_driveRows = 0; }
uint32_t driveCount(uint8_t group) { return group < G_COUNT ? s_drive.n[group] : 0; }
bool driveLogged() { return s_driveRows && s_logPath[0]; }
const char* labelFor(const uint8_t* mac, bool ble) {
  Seen* t = s_seen;
  if (!t || !mac) return nullptr;
  for (int i = 0; i < CAP; i++)
    if (t[i].used && t[i].ble == ble && !memcmp(t[i].mac, mac, 6)) return said(t[i]);
  return nullptr;
}
void answered(const uint8_t* mac, bool ble) {
  Seen* t = s_seen;
  for (int i = 0; t && i < CAP; i++) {
    Seen& s = t[i];
    if (!s.used || s.ble != ble || memcmp(s.mac, mac, 6) || !fixedKind(s.kind)) continue;
    s.verdict = spots::verdict(mac, ble);
    if (s_count.has(s.run)) s_count.note(s.run, grp(s));       // it moves to what you said it is
    if (s_drive.has(s.drive)) s_drive.note(s.drive, grp(s));
  }
}
const char* logPath() { return s_logPath; }
static bool followingNow(const Seen& s) { return !s.mine && watchcore::followingNow(s.kind, s.flags, s.trail, millis() / 1000); }
static uint16_t followers(bool onDrive) {
  Seen* t = s_seen;
  if (!t) return 0;
  uint16_t n = 0;
  for (int i = 0; i < CAP; i++) if (t[i].used && followingNow(t[i]) && (!onDrive || s_drive.has(t[i].drive))) n++;
  return n;
}
uint16_t following() { return followers(false); }
uint16_t driveFollowing() { return followers(true); }
// Forget every device heard so far and zero the counts, so the list starts fresh. Keeps your
// settings, your own tags and the SD log; only the live in-memory list is wiped.
void clear() {
  for (int i = 0; s_seen && i < CAP; i++) s_seen[i] = Seen();
  s_count.begin();
  s_drive.begin();                             // a drive under way counts on from nothing too
  s_total = 0;
  s_twins = Twins();                           // no twin of a network that isn't in the list any more
  portENTER_CRITICAL(&s_mux);
  s_tail = s_head;                             // nor what was waiting to be listed
  s_ridTail = s_ridHead;
  s_deauthFired = false;
  s_deauth = Deauth();
  for (auto& r : s_recent) r.at = 0;           // let alerts fire fresh for devices heard again
  s_recentNext = 0;
  portEXIT_CRITICAL(&s_mux);
}

// ---- screens ---------------------------------------------------------------------------------------
static String ago(uint32_t ms) {
  const uint32_t s = (millis() - ms) / 1000;
  if (s < 60) return String(s) + " s ago";
  if (s < 3600) return String(s / 60) + " min ago";
  return String(s / 3600) + " h ago";
}
static String macText(const uint8_t* m) {
  char b[20];
  snprintf(b, sizeof b, "%02x:%02x:%02x:%02x:%02x:%02x", m[0], m[1], m[2], m[3], m[4], m[5]);
  return String(b);
}
static const char* compass8(double deg) {
  static const char* C[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return C[(int)((deg + 22.5) / 45) % 8];
}
static double bearing(double la1, double lo1, double la2, double lo2) {
  const double k = 3.14159265358979 / 180.0;
  const double y = sin((lo2 - lo1) * k) * cos(la2 * k);
  const double x = cos(la1 * k) * sin(la2 * k) - sin(la1 * k) * cos(la2 * k) * cos((lo2 - lo1) * k);
  double b = atan2(y, x) / k;
  return b < 0 ? b + 360 : b;
}
static String whereFromMe(float la, float lo) {
  double mla, mlo;
  if (!fixNow(mla, mlo)) return String(la, 5) + ", " + String(lo, 5);
  const double m = metresBetween(mla, mlo, la, lo);
  return String(m < 1000 ? String((int)m) + " m " : String(m / 1000.0, 1) + " km ") + compass8(bearing(mla, mlo, la, lo));
}
static String rowLabel(const Seen& s) {
  String r = said(s);
  if (s.label) r += String(": ") + s.label;
  if (s.name[0]) r += String(" ") + s.name;
  return r;
}

// The fox hunt, on this one: a network by scanning for it, anything else by listening for it.
static void walkDown(int idx) {
  const Seen* s = &s_seen[idx];
  const char* name = s->name[0] ? s->name : (s->label ? s->label : kindName(s->kind));
  // a drone heard from more than one address: the one heard last
  if (s->haveRid && s->rid.haveBasic)
    for (int i = 0; i < CAP; i++) {
      const Seen& x = s_seen[i];
      if (x.used && x.same && x.haveRid && !strcmp(x.rid.serial, s_seen[idx].rid.serial) && x.ownMs >= s->ownMs) s = &x;
    }
  fox::Quarry q;
  memcpy(q.mac, s->mac, 6);
  q.ble = s->ble; q.ch = s->ch; q.changes = s->ble && !s->pub; q.network = s->ap && !s->haveRid;
  q.kind = s->kind; q.label = s->label;
  strlcpy(q.name, name, sizeof q.name);
  if (s->haveRid && s->rid.haveBasic) strlcpy(q.serial, s->rid.serial, sizeof q.serial);
  fox::follow(q);
}

static void openDetail(int idx) {
  Seen* t = s_seen;
  if (!t || idx < 0 || idx >= CAP || !t[idx].used) return;
  auto* m = new MenuView(said(t[idx]));
  m->rebuild = [idx](MenuView& v) {
    Seen& s = s_seen[idx];
    v.setTitle(said(s));
    v.info("what", [idx]() -> String { return String(kindWhat(s_seen[idx].kind)); });
    if (s.label) v.info("whose", [idx]() -> String { return String(s_seen[idx].label ? s_seen[idx].label : ""); });
    v.info("confidence", [idx]() -> String {
      const Seen& s = s_seen[idx];
      if (s.verdict) return String("you saw it yourself");
      return String(confName(s.conf)) + ((s.flags & F_EXACT) ? ": an exact signature" : s.conf == C_LOW ? ": a maker's prefix or a name" : "");
    });
    if (s.name[0]) v.info(s.ble && !s.haveRid ? "name" : s.haveRid ? ridIdName(s.rid.idType) : "network", [idx]() -> String { return String(s_seen[idx].name); });
    v.info("address", [idx]() -> String {
      const Seen& s = s_seen[idx];
      return macText(s.mac) + (s.ble ? (s.pub ? "  bt" : "  bt (random)") : "  wifi");
    });
    v.info("signal", [idx]() -> String {
      const Seen& s = s_seen[idx];
      return String(s.rssi) + " dBm" + (s.ch ? String("  ch ") + s.ch : String("")) + "  " + ago(s.lastMs);
    });
    v.info("first heard", [idx]() -> String { return ago(s_seen[idx].firstMs); });
    if (s.note[0] && !s.haveRid) v.info("note", [idx]() -> String { return String(s_seen[idx].note); });
    if (isTracker(s.kind)) {
      v.header("following you?");
      v.info("owner", [idx]() -> String {
        const Seen& s = s_seen[idx];
        if (s.flags & F_UNPAIRED) return String("not set up with a phone");
        if (!reportsOwner(s.kind) && s.kind != K_TRACKER) return String("this kind doesn't say");
        return String((s.flags & F_AWAY) ? "AWAY from its owner's phone" : "its owner's phone is near");
      });
      v.info("with you", [idx]() -> String {
        const Seen& s = s_seen[idx];
        return String(s.trail.spanS() / 60) + " min, " + s.trail.n + (s.trail.n == 1 ? " place" : " places") +
               (s.trail.n > 1 ? String(", ") + String(s.trail.spreadM() / 1000.0, 1) + " km apart" : String(""));
      });
      v.info("verdict", [idx]() -> String {
        const Seen& s = s_seen[idx];
        if (s.mine) return String("marked as yours");
        if (followingNow(s)) return String("MAY BE FOLLOWING YOU");
        if (reportsOwner(s.kind) && !(s.flags & F_AWAY)) return String("with its owner: not counted");
        if (watchcore::following(s.kind, s.flags, s.trail)) return String("it was with you: not heard lately");
        return String("not so far");
      });
      v.toggle("this one is mine", [idx] { return s_seen[idx].mine; }, [idx] {
        Seen& s = s_seen[idx];
        s.mine = !s.mine;
        setMine(s.mac, s.mine);
        nav.toast(s.mine ? "marked as yours: no alerts for it" : "not yours: watched again", 2500);
      });
    }
    if (s.haveRid) {
      v.header("what the drone says");
      v.info("aircraft", [idx]() -> String {
        const RemoteId& r = s_seen[idx].rid;
        return String(uaTypeName(r.uaType)) + (ridStatusName(r.status)[0] ? String(", ") + ridStatusName(r.status) : String(""));
      });
      v.info("drone at", [idx]() -> String {
        const Seen& s = s_seen[idx];
        return s.ridAt ? whereFromMe(s.rid.lat, s.rid.lon) + ", " + ago(s.ridAt) : String("it hasn't said yet");
      });
      v.info("height", [idx]() -> String {
        const RemoteId& r = s_seen[idx].rid;
        if (r.haveHeight) return String((int)lroundf(r.heightM)) + (r.heightGround ? " m above the ground" : " m above takeoff");
        return r.haveAlt ? String((int)lroundf(r.altM)) + " m above sea level" : String("not said");
      });
      v.info("going", [idx]() -> String {
        const RemoteId& r = s_seen[idx].rid;
        if (!r.haveSpeed) return String("not said");
        if (r.speedMs < 0.5f) return String("hovering");
        const String sp = ui_settings.miles ? String((int)lroundf(r.speedMs * 2.23694f)) + " mph" : String((int)lroundf(r.speedMs * 3.6f)) + " km/h";
        return r.haveDir ? sp + " " + compass8(r.dir) : sp;
      });
      v.info(s.rid.haveOperator ? ridPilotName(s.rid.opType) : "pilot", [idx]() -> String {
        const RemoteId& r = s_seen[idx].rid;
        return r.haveOperator ? whereFromMe(r.opLat, r.opLon) : String("it hasn't said");
      });
      v.info("is it true?", []() -> String { return String("its own word: can be faked"); });
    }
    if (fixedKind(s.kind)) {
      if (spotcore::keepsAddress(s.mac, s.ble, s.pub)) spots::addRows(v, s.mac, s.ble, s.kind, s.conf != C_HIGH || groupOf(s.kind) == G_ROOM);
      else v.info("heard here before", []() -> String { return String("can't tell: it changes"); });
    }
    if (s.kind != K_DEAUTH) v.action("walk it down (fox hunt)", [idx] { walkDown(idx); });
    else v.info("fox hunt", []() -> String { return String("no: it fakes its address"); });
  };
  m->rebuild(*m);
  nav.push(m);
}

// The indexes of what's been seen, newest first, in one group (G_NONE: all).
static int listOf(uint8_t group, int* out, int max) {
  Seen* t = s_seen;
  if (!t) return 0;
  int n = 0;
  for (int i = 0; i < CAP && n < max; i++) if (t[i].used && !t[i].same && (group == G_NONE || grp(t[i]) == group)) out[n++] = i;
  for (int a = 1; a < n; a++)
    for (int b = a; b > 0 && t[out[b]].lastMs > t[out[b - 1]].lastMs; b--) { const int x = out[b]; out[b] = out[b - 1]; out[b - 1] = x; }
  return n;
}
static void openGroup(uint8_t group) {
  auto* m = new MenuView(group ? groupName(group) : "everything heard");
  m->rebuild = [group](MenuView& v) {
    int idx[CAP];
    const int n = listOf(group, idx, CAP);
    if (!n) { v.info("nothing yet", []() -> String { return String(flockhunt::listening() || wifidrive::running() ? "listening" : "listen, wardrive or drive"); }); return; }
    for (int k = 0; k < n; k++) {
      const int i = idx[k];
      v.submenu(rowLabel(s_seen[i]), [i] { openDetail(i); }, [i]() -> String {
        const Seen& s = s_seen[i];
        if (followingNow(s)) return String("FOLLOWING?");
        return String(s.rssi) + " dBm";
      });
    }
  };
  m->rebuild(*m);
  nav.push(m);
}

// The live view: counts per group, and the latest, newest first. Roll to pick, press for detail.
class LiveView : public View {
public:
  void tick() override { if (millis() - _at > 500) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override {
    drawHeader(g, "Watch", "press: details");
    tooldraw::WatchModel m;
    for (uint8_t gr = 1; gr < G_COUNT; gr++) m.n[gr] = count(gr);
    m.following = following();
    const bool wd = wifidrive::running() && !wifidrive::paused();
    m.live = flockhunt::listening() || wd;
    strlcpy(m.source, flockhunt::listening() ? "listening" : wd ? "from the wardrive" : "not listening", sizeof m.source);
    _n = listOf(G_NONE, _idx, 9);
    if (_sel >= _n) _sel = _n ? _n - 1 : 0;
    const uint32_t now = millis();
    for (int k = 0; k < _n; k++) {
      const Seen& s = s_seen[_idx[k]];
      tooldraw::WatchRow& r = m.rows[k];
      strlcpy(r.kind, said(s), sizeof r.kind);
      snprintf(r.sub, sizeof r.sub, "%s%s%s", s.label ? s.label : "", s.label && s.name[0] ? " " : "", s.name);
      if (s.mine) strlcpy(r.sub, "yours", sizeof r.sub);
      r.group = grp(s);
      r.rssi = s.rssi;
      r.agoS = (now - s.lastMs) / 1000;
      r.follow = followingNow(s);
      r.mine = s.mine;
    }
    m.nRows = _n;
    m.sel = _sel;
    tooldraw::drawName = drawUtf8;
    tooldraw::watchLive(g, nav.theme(), m);
  }
  void rotate(int d) override { _sel = constrain(_sel + d, 0, _n ? _n - 1 : 0); dirty = true; }
  void press() override { if (_n) openDetail(_idx[_sel]); }
  bool coasts() override { return false; }
private:
  uint32_t _at = 0;
  int _idx[9];
  int _n = 0, _sel = 0;
};

void openLive() { nav.push(new LiveView()); }

// ---- the skimmer check -----------------------------------------------------------------------------
// Standing at a pump or an ATM: listens (Bluetooth half the time) for the radio modules skimmers
// carry, and ranks what it hears by how close it is. A module right here is the warning; one
// across the forecourt is somebody's gadget, or another pump's.
class SkimmerView : public View {
public:
  SkimmerView() {
    _start = millis();
    if (!flockhunt::listening() && !wifidrive::running()) _weStarted = flockhunt::listen(true);   // the wardrive's scans feed Watch too
    flockhunt::fastBluetooth(true);
    wifidrive::fastBluetooth(true);
  }
  ~SkimmerView() override {
    flockhunt::fastBluetooth(false);
    wifidrive::fastBluetooth(false);
    if (_weStarted) flockhunt::listen(false);
  }
  void tick() override { if (millis() - _at > 500) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override {
    drawHeader(g, "Skimmer check", "press: details");
    const uint32_t now = millis();
    const bool hearing = flockhunt::bluetoothListening() || wifidrive::bluetoothListening();
    if (!hearing) _start = now;                                  // the seconds count only while it's really listening
    // what it found in the last half minute, the six closest, closest first
    _n = 0;
    Seen* tb = s_seen;
    for (int i = 0; tb && hearing && i < CAP; i++) {
      if (!tb[i].used || tb[i].kind != K_SKIMMER || tb[i].lastMs < _start || now - tb[i].lastMs >= 30000) continue;
      int at = _n;
      while (at > 0 && tb[i].rssi > tb[_idx[at - 1]].rssi) at--;
      if (at >= 6) continue;
      if (_n < 6) _n++;
      for (int k = _n - 1; k > at; k--) _idx[k] = _idx[k - 1];
      _idx[at] = i;
    }
    if (_sel >= _n) _sel = _n ? _n - 1 : 0;
    tooldraw::SkimModel m;
    m.listening = hearing;
    if (!hearing) strlcpy(m.why, wifidrive::running() ? (wifidrive::paused() ? "the wardrive is paused" : "the wardrive isn't scanning bluetooth")
                                                      : "bluetooth won't start", sizeof m.why);
    m.secs = (now - _start) / 1000;
    strlcpy(m.dev, BOARD_NAME, sizeof m.dev);
    for (int k = 0; k < _n; k++) {
      const Seen& s = tb[_idx[k]];
      m.rows[k].rssi = s.rssi;
      m.rows[k].weak = s.conf < C_MED;
      m.rows[k].close = skimmerVerdict(s.rssi, s.conf);
      strlcpy(m.rows[k].name, s.name[0] ? s.name : (s.label ? s.label : "serial module"), sizeof m.rows[k].name);
    }
    m.n = _n;
    m.sel = _sel;
    tooldraw::drawName = drawUtf8;
    tooldraw::skimmer(g, nav.theme(), m);
  }
  void rotate(int d) override { _sel = constrain(_sel + d, 0, _n ? _n - 1 : 0); dirty = true; }
  void press() override { if (_n) openDetail(_idx[_sel]); }
  bool coasts() override { return false; }
private:
  uint32_t _start = 0, _at = 0;
  bool _weStarted = false;
  int _idx[6];
  int _n = 0, _sel = 0;
};

void openSkimmerCheck() { nav.push(new SkimmerView()); }

bool onMap() { load(); return s_onMap; }
void eachPlace(void (*fn)(void* ctx, float lat, float lon, uint8_t group, bool follow, int item, int place), void* ctx) {
  Seen* t = s_seen;
  if (!t) return;
  for (int i = 0; i < CAP; i++) {
    const Seen& s = t[i];
    if (!s.used || s.mine) continue;
    const uint8_t gr = grp(s);
    if (gr == G_NONE) continue;
    if (s.ridAt && millis() - s.ridAt < 60000) { fn(ctx, s.rid.lat, s.rid.lon, gr, false, i, 0); continue; }   // a drone: where it says it is
    const bool fol = followingNow(s);
    for (int k = 0; k < s.trail.n; k++) fn(ctx, s.trail.lat[k], s.trail.lon[k], gr, fol, i, k);
  }
}

String findSummary(int item) {
  Seen* t = s_seen;
  if (!t || item < 0 || item >= CAP || !t[item].used) return String("no longer in the list");
  const Seen& s = t[item];
  if (s.ridAt) return rowLabel(s) + "  " + ridPlace(s.rid) + "  " + ago(s.ridAt);
  return rowLabel(s) + "  " + ago(s.lastMs) + (followingNow(s) ? "  FOLLOWING" : "");
}
void openFind(int item) { openDetail(item); }
void openKind(uint8_t group) { openGroup(group); }

void addMenuRows(MenuView& v) {
  load();
  v.header("what's around");
  v.action("watch live", [] { openLive(); });
  v.action("skimmer check (at a pump or atm)", [] { openSkimmerCheck(); });
  if (total()) v.action("clear the list (start fresh)", [] {
    confirm("Clear the watch list?", "forget every device heard so far and zero the counts. your tags, settings and the sd log are kept",
            [] { clear(); nav.toast("watch list cleared"); });
  });
  static const uint8_t G[] = {G_SURVEIL, G_SOUND, G_TRACKER, G_ROOM, G_HACKER, G_DRONE, G_SKIMMER};
  for (uint8_t g : G) {
    v.submenu(groupName(g), [g] { openGroup(g); }, [g]() -> String {
      String r = String(count(g));
      if (g == G_TRACKER && following()) r += String(", ") + following() + " following?";
      return r;
    });
  }
  v.submenu("what you've checked", [] { spots::openAnswers(); }, []() -> String { return String(spots::answers()); });
  v.header("alerts");
  static const char* const LABEL[] = {"", "surveillance gear", "a tracker following you", "room check finds", "hacking tools & attacks",
                                      "drones (remote id)", "serial modules (anywhere)", "gunshot microphones"};
  for (uint8_t g : G) {
    v.toggle(LABEL[g], [g] { return s_alertOn[g]; }, [g] { s_alertOn[g] = !s_alertOn[g]; save(); });
  }
  v.toggle("alert sounds", [] { return s_sound; }, [] { s_sound = !s_sound; save(); });
  v.toggle("finds on the map", [] { return s_onMap; }, [] { s_onMap = !s_onMap; save(); });
  v.info("yours", []() -> String { return String(s_mineN) + " marked: no alerts"; });
}

}  // namespace watch
