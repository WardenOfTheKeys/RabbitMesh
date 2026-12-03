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
#include "flock.h"
#include "wifidrive.h"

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
  char note[28];                    // "37 frames ch 6", "twin of aa:bb:..."
};
static constexpr int CAP = 256;                 // ~50 KB of PSRAM
static Seen* s_seen = nullptr;     // in PSRAM: internal RAM is kept for WiFi, Bluetooth and HTTPS
static uint32_t s_counts[G_COUNT] = {};
static uint32_t s_total = 0, s_alerts = 0;

static Seen* table() {
  if (!s_seen) s_seen = (Seen*)heap_caps_calloc(CAP, sizeof(Seen), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  return s_seen;
}

// ---- settings: which groups alert, sounds, your own tags -------------------------------------------
static bool s_loaded = false, s_sound = true;
// surveillance, trackers, hacking, drones on; room check and skimmers off (hobby gear has the same
// modules: the skimmer check is where they mean something)
static bool s_alertOn[G_COUNT] = {false, true, true, false, true, true, false};
static uint8_t s_mineMacs[16][6];
static uint8_t s_mineN = 0;
static void load() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-watch", true)) return;
  for (int g = 1; g < G_COUNT; g++) { char k[4] = {'a', (char)('0' + g), 0}; s_alertOn[g] = p.getBool(k, s_alertOn[g]); }
  s_sound = p.getBool("snd", true);
  s_mineN = (uint8_t)(p.getBytes("mine", s_mineMacs, sizeof s_mineMacs) / 6);
  p.end();
}
static void save() {
  Preferences p;
  if (!p.begin("rm-watch", false)) return;
  for (int g = 1; g < G_COUNT; g++) { char k[4] = {'a', (char)('0' + g), 0}; p.putBool(k, s_alertOn[g]); }
  p.putBool("snd", s_sound);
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
  char nm[28], note[32];
  csvSafe(nm, sizeof nm, s.name);
  csvSafe(note, sizeof note, s.note);
  char row[260];
  snprintf(row, sizeof row, "%s,%s,%s,%s,%s,%s,%02x:%02x:%02x:%02x:%02x:%02x,%s,%s,%d,%u,%s,%s,%s\n", iso, where,
           groupName(groupOf(s.kind)), kindName(s.kind), s.label ? s.label : "", confName(s.conf), s.mac[0], s.mac[1],
           s.mac[2], s.mac[3], s.mac[4], s.mac[5], s.ble ? "ble" : "wifi", nm, s.rssi, s.ch, (s.flags & F_AWAY) ? "yes" : "no",
           follow ? "yes" : "no", note);
  s_logBuf += row;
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
  const uint8_t g = groupOf(s.kind);
  if (!s_alertOn[g]) return false;
  switch (g) {
    case G_SURVEIL: return s.conf >= C_MED;
    case G_HACKER: return s.conf >= C_MED || s.kind == K_DEAUTH || s.kind == K_EVILTWIN;
    case G_DRONE: return s.haveRid;
    default: return false;
  }
}
static void alert(const Seen& s, bool follow) {
  s_alerts++;
  if (s_sound) jingle.play(follow ? &FOLLOW_J : &ALERT_J);
  char title[48], text[96];
  if (follow) {
    snprintf(title, sizeof title, "a %s may be following you", kindName(s.kind));
    snprintf(text, sizeof text, "heard at %u places %.1f km apart over %lu min%s", s.trail.n, s.trail.spreadM() / 1000.0,
             (unsigned long)(s.trail.spanS() / 60), (s.flags & F_AWAY) ? ", away from its owner" : "");
  } else {
    snprintf(title, sizeof title, "%s nearby", kindName(s.kind));
    snprintf(text, sizeof text, "%s%s%s  %d dBm  (%s confidence)", s.label ? s.label : "", s.name[0] ? " " : "", s.name, s.rssi,
             confName(s.conf));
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
  // probe fingerprint, and "Liteon radio - laptops use these too": flock_core.h): listed here it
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
      return groupOf(x.kind) == G_ROOM ? 0 : 1;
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
    s_counts[groupOf(m.kind)]++;
  }
  const bool better = m.conf > s->conf || (s->kind != m.kind && isNew);
  if (isNew || m.conf >= s->conf) { s->kind = m.kind; s->conf = m.conf; s->label = m.label; }
  s->flags |= m.flags;
  if (!(m.flags & F_AWAY) && isTracker(m.kind) && reportsOwner(m.kind)) s->flags &= ~F_AWAY;   // back with its owner
  if (name && name[0]) { strncpy(s->name, name, sizeof s->name - 1); s->name[sizeof s->name - 1] = 0; }
  s->rssi = rssi; s->ch = ch; s->lastMs = now;
  double la = 0, lo = 0;
  const bool have = fixNow(la, lo);
  const uint32_t secs = now / 1000;
  if (have) s->trail.add(la, lo, secs); else s->trail.heard(secs);
  const bool follow = !s->mine && watchcore::following(s->kind, s->flags, s->trail);
  if (isNew || better || (follow && !s->followAlerted) || now - s->loggedMs > 60000) {
    logRow(*s, have, la, lo, follow);
    s->loggedMs = now;
  }
  if (!s->mine && !s->alerted && worthAlert(*s)) { s->alerted = true; alert(*s, false); }
  if (follow && !s->followAlerted && s_alertOn[G_TRACKER]) { s->followAlerted = true; alert(*s, true); }
  return s;
}

void seenWifi(const uint8_t* bssid, const char* ssid, bool encrypted, int8_t rssi, uint8_t ch) {
  static Twins twins;
  uint8_t other[6];
  if (twins.beacon(bssid, ssid, encrypted, other)) {
    Match t;
    t.kind = K_EVILTWIN; t.conf = C_HIGH; t.label = encrypted ? "secured twin" : "open twin";
    Seen* s = note(t, bssid, false, true, ssid, rssi, ch);
    if (s) snprintf(s->note, sizeof s->note, "twin of %02x:%02x:%02x:%02x:%02x:%02x", other[0], other[1], other[2], other[3], other[4], other[5]);
    return;
  }
  const Match m = wifi(bssid, ssid);
  if (m.hit()) note(m, bssid, false, !(bssid[0] & 0x02), ssid, rssi, ch);
}

void seenBle(const uint8_t* mac, bool publicAddr, const char* name, const uint8_t* payload, size_t len, int8_t rssi) {
  const Match m = ble(mac, publicAddr, name, payload, len);
  if (!m.hit()) return;
  Seen* s = note(m, mac, true, publicAddr, name, rssi, 0);
  if (s && m.kind == K_DRONE && ridFromBle(payload, len, s->rid)) {
    const bool first = !s->haveRid;
    s->haveRid = true;
    if (s->rid.haveBasic) { strncpy(s->name, s->rid.serial, sizeof s->name - 1); s->name[sizeof s->name - 1] = 0; }
    if (first && !s->alerted && worthAlert(*s)) { s->alerted = true; alert(*s, false); }
  }
}

// ---- from the sniffer (the WiFi task) --------------------------------------------------------------
enum : uint8_t { EV_BEACON, EV_PWN, EV_RID, EV_OUI };
struct Ev {
  uint8_t type, mac[6], ch;
  int8_t rssi;
  bool enc;
  char text[33];                    // an SSID, a Pwnagotchi's name, a drone's serial
  float la, lo, alt, oLa, oLo;
  uint8_t rid;                      // bit 0: location, bit 1: operator, bit 2: basic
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
  // beacons and probe responses: the network, a Pwnagotchi, a drone's WiFi Remote ID
  if (type == 0 && (sub == 8 || sub == 5) && len > 38) {
    const uint8_t* bssid = f + 16;
    const int ieLen = len - 36 - 4;                      // less the frame check sequence
    if (ieLen <= 2) return;
    const uint8_t* ies = f + 36;
    Ev e = {};
    e.ch = ch; e.rssi = rssi;
    char pwn[33];
    if (pwnagotchi(f, (size_t)len, pwn, sizeof pwn)) {
      if (recently(f + 10, now, 30000)) return;
      e.type = EV_PWN; memcpy(e.mac, f + 10, 6); strncpy(e.text, pwn, 32);
      push(e);
      return;
    }
    RemoteId rid;
    if (ridFromBeacon(ies, (size_t)ieLen, rid)) {
      if (recently(bssid, now, 2000)) return;
      e.type = EV_RID; memcpy(e.mac, bssid, 6);
      if (rid.haveBasic) strncpy(e.text, rid.serial, 32);
      e.la = rid.lat; e.lo = rid.lon; e.alt = rid.altM; e.oLa = rid.opLat; e.oLo = rid.opLon;
      e.rid = (rid.haveLoc ? 1 : 0) | (rid.haveOperator ? 2 : 0) | (rid.haveBasic ? 4 : 0);
      push(e);
      return;
    }
    if (recently(bssid, now, 5000)) return;
    e.type = EV_BEACON; memcpy(e.mac, bssid, 6);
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
      case EV_BEACON: seenWifi(e.mac, e.text, e.enc, e.rssi, e.ch); break;
      case EV_PWN: {
        Match m; m.kind = K_HACKER; m.conf = C_HIGH; m.label = "Pwnagotchi"; m.flags = F_EXACT;
        note(m, e.mac, false, !(e.mac[0] & 0x02), e.text, e.rssi, e.ch);
        break;
      }
      case EV_RID: {
        Match m; m.kind = K_DRONE; m.conf = C_HIGH; m.label = "Remote ID"; m.flags = F_EXACT;
        Seen* s = note(m, e.mac, false, true, e.text, e.rssi, e.ch);
        if (s) {
          const bool first = !s->haveRid;
          s->haveRid = true;
          if (e.rid & 4) { strncpy(s->rid.serial, e.text, 20); s->rid.serial[20] = 0; s->rid.haveBasic = true; }
          if (e.rid & 1) { s->rid.lat = e.la; s->rid.lon = e.lo; s->rid.altM = e.alt; s->rid.haveLoc = true; }
          if (e.rid & 2) { s->rid.opLat = e.oLa; s->rid.opLon = e.oLo; s->rid.haveOperator = true; }
          if (first && !s->alerted && worthAlert(*s)) { s->alerted = true; alert(*s, false); }
        }
        break;
      }
      case EV_OUI: {
        const Match m = byOui(e.mac);
        note(m, e.mac, false, true, nullptr, e.rssi, e.ch);
        break;
      }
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

uint32_t count(uint8_t group) { return group < G_COUNT ? s_counts[group] : 0; }
uint32_t total() { return s_total; }
uint32_t alertsGiven() { return s_alerts; }
const char* labelFor(const uint8_t* mac, bool ble) {
  Seen* t = s_seen;
  if (!t || !mac) return nullptr;
  for (int i = 0; i < CAP; i++)
    if (t[i].used && t[i].ble == ble && !memcmp(t[i].mac, mac, 6)) return kindName(t[i].kind);
  return nullptr;
}
const char* logPath() { return s_logPath; }
uint16_t following() {
  Seen* t = s_seen;
  if (!t) return 0;
  uint16_t n = 0;
  for (int i = 0; i < CAP; i++) if (t[i].used && !t[i].mine && watchcore::following(t[i].kind, t[i].flags, t[i].trail)) n++;
  return n;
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
  String r = kindName(s.kind);
  if (s.label) r += String(": ") + s.label;
  if (s.name[0]) r += String(" ") + s.name;
  return r;
}
static bool followingNow(const Seen& s) { return !s.mine && watchcore::following(s.kind, s.flags, s.trail); }

static void openDetail(int idx) {
  Seen* t = s_seen;
  if (!t || idx < 0 || idx >= CAP || !t[idx].used) return;
  auto* m = new MenuView(kindName(t[idx].kind));
  m->rebuild = [idx](MenuView& v) {
    Seen& s = s_seen[idx];
    v.info("what", [idx]() -> String { return String(kindWhat(s_seen[idx].kind)); });
    if (s.label) v.info("whose", [idx]() -> String { return String(s_seen[idx].label ? s_seen[idx].label : ""); });
    v.info("confidence", [idx]() -> String {
      const Seen& s = s_seen[idx];
      return String(confName(s.conf)) + ((s.flags & F_EXACT) ? ": an exact signature" : s.conf == C_LOW ? ": a maker's prefix or a name" : "");
    });
    if (s.name[0]) v.info(s.ble ? "name" : s.kind == K_DRONE ? "serial" : "network", [idx]() -> String { return String(s_seen[idx].name); });
    v.info("address", [idx]() -> String {
      const Seen& s = s_seen[idx];
      return macText(s.mac) + (s.ble ? (s.pub ? "  bt" : "  bt (random)") : "  wifi");
    });
    v.info("signal", [idx]() -> String {
      const Seen& s = s_seen[idx];
      return String(s.rssi) + " dBm" + (s.ch ? String("  ch ") + s.ch : String("")) + "  " + ago(s.lastMs);
    });
    v.info("first heard", [idx]() -> String { return ago(s_seen[idx].firstMs); });
    if (s.note[0]) v.info("note", [idx]() -> String { return String(s_seen[idx].note); });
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
      v.header("remote id");
      v.info("aircraft", [idx]() -> String { return String(uaTypeName(s_seen[idx].rid.uaType)); });
      if (s.rid.haveLoc) {
        v.info("drone at", [idx]() -> String { return whereFromMe(s_seen[idx].rid.lat, s_seen[idx].rid.lon); });
        v.info("altitude", [idx]() -> String { return String((int)s_seen[idx].rid.altM) + " m"; });
      }
      if (s.rid.haveOperator) v.info("pilot at", [idx]() -> String { return whereFromMe(s_seen[idx].rid.opLat, s_seen[idx].rid.opLon); });
    }
    if (s.kind != K_DEAUTH) {
      v.action("walk it down (fox hunt)", [idx] {
        const Seen& s = s_seen[idx];
        fox::follow(s.ble, s.mac, s.ch, s.ble && !s.pub, s.name[0] ? s.name : (s.label ? s.label : kindName(s.kind)));
      });
    }
  };
  m->rebuild(*m);
  nav.push(m);
}

// The indexes of what's been seen, newest first, in one group (G_NONE: all).
static int listOf(uint8_t group, int* out, int max) {
  Seen* t = s_seen;
  if (!t) return 0;
  int n = 0;
  for (int i = 0; i < CAP && n < max; i++) if (t[i].used && (group == G_NONE || groupOf(t[i].kind) == group)) out[n++] = i;
  for (int a = 1; a < n; a++)
    for (int b = a; b > 0 && t[out[b]].lastMs > t[out[b - 1]].lastMs; b--) { const int x = out[b]; out[b] = out[b - 1]; out[b - 1] = x; }
  return n;
}
static void openGroup(uint8_t group) {
  auto* m = new MenuView(group ? groupName(group) : "everything heard");
  m->rebuild = [group](MenuView& v) {
    int idx[CAP];
    const int n = listOf(group, idx, CAP);
    if (!n) { v.info("nothing yet", []() -> String { return String("listen, wardrive or drive"); }); return; }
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
    const Theme& t = nav.theme();
    drawHeader(g, "Watch", "press: details");
    int y = L::BODY_Y + 2;
    char line[80];
    g.setFont(&fonts::Font2);
    snprintf(line, sizeof line, "surv %lu  trk %lu  room %lu  hack %lu  drone %lu", (unsigned long)count(G_SURVEIL),
             (unsigned long)count(G_TRACKER), (unsigned long)count(G_ROOM), (unsigned long)count(G_HACKER), (unsigned long)count(G_DRONE));
    g.setTextColor(t.txt);
    g.drawString(line, 6, y); y += 18;
    const uint16_t fol = following();
    if (fol) {
      g.setTextColor(t.red);
      snprintf(line, sizeof line, "%u tracker%s may be following you", fol, fol == 1 ? "" : "s");
      g.drawString(line, 6, y); y += 18;
    }
    _n = listOf(G_NONE, _idx, 9);
    if (_sel >= _n) _sel = _n ? _n - 1 : 0;
    if (!_n) {
      g.setTextColor(t.dim);
      g.drawString("nothing yet: listen (watch menu), wardrive", 6, y + 4);
      g.drawString("or drive, and what's around shows here", 6, y + 22);
      return;
    }
    for (int k = 0; k < _n && y < L::H - 18; k++) {
      const Seen& s = s_seen[_idx[k]];
      const uint8_t gr = groupOf(s.kind);
      const bool fol1 = followingNow(s);
      const uint16_t c = fol1 ? t.red : gr == G_SURVEIL ? t.amber : gr == G_HACKER ? t.red : gr == G_TRACKER ? t.blue : gr == G_DRONE ? t.white : t.dim;
      if (k == _sel) g.fillRect(2, y - 1, L::W - 4, 17, t.focus);
      g.setTextColor(c);
      String r = rowLabel(s);
      if (r.length() > 30) r = r.substring(0, 30);
      g.drawString(r.c_str(), 6, y);
      snprintf(line, sizeof line, fol1 ? "FOLLOW" : "%d", s.rssi);
      g.setTextColor(fol1 ? t.red : t.dim);
      g.drawString(line, L::W - 6 - g.textWidth(line), y);
      y += 18;
    }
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
    if (flockhunt::listening()) _listening = true;
    else if (wifidrive::running()) _listening = true;          // its scans feed Watch too
    else { _listening = flockhunt::listen(true); _weStarted = _listening; }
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
    const Theme& t = nav.theme();
    drawHeader(g, "Skimmer check", "press: details");
    const uint32_t now = millis(), secs = (now - _start) / 1000;
    int y = L::BODY_Y + 2;
    char line[80];
    g.setFont(&fonts::Font2);
    // what it found in the last half minute, closest first
    _n = 0;
    Seen* tb = s_seen;
    for (int i = 0; tb && i < CAP && _n < 6; i++)
      if (tb[i].used && tb[i].kind == K_SKIMMER && tb[i].lastMs >= _start && now - tb[i].lastMs < 30000) _idx[_n++] = i;
    for (int a = 1; a < _n; a++)
      for (int b = a; b > 0 && tb[_idx[b]].rssi > tb[_idx[b - 1]].rssi; b--) { const int x = _idx[b]; _idx[b] = _idx[b - 1]; _idx[b - 1] = x; }
    const uint8_t closest = _n ? skimmerCloseness(tb[_idx[0]].rssi) : (uint8_t)CL_FAR;
    // the verdict
    if (!_listening) {
      g.setTextColor(t.amber);
      g.drawString("can't listen: bluetooth won't start", 6, y); y += 18;
    } else if (_n && closest == CL_HERE) {
      g.setTextColor(t.red);
      g.drawString("A SERIAL MODULE RIGHT HERE", 6, y); y += 18;
      g.drawString("don't use this one: pay inside", 6, y); y += 18;
    } else if (_n && closest == CL_NEAR) {
      g.setTextColor(t.amber);
      g.drawString("a serial module nearby, not at", 6, y); y += 18;
      g.drawString("this spot: check the pumps around", 6, y); y += 18;
    } else if (secs < 20) {
      g.setTextColor(t.txt);
      snprintf(line, sizeof line, "listening... %lu s (give it 20)", (unsigned long)secs);
      g.drawString(line, 6, y); y += 18;
      g.setTextColor(t.dim);
      g.drawString("hold the t-deck at the card reader", 6, y); y += 18;
    } else {
      g.setTextColor(t.green);
      snprintf(line, sizeof line, "nothing suspicious in %lu s", (unsigned long)secs);
      g.drawString(line, 6, y); y += 18;
      g.setTextColor(t.dim);
      g.drawString("classic-bt & cell skimmers can't be heard", 6, y); y += 18;
    }
    y += 4;
    for (int k = 0; k < _n && y < L::H - 34; k++) {
      const Seen& s = tb[_idx[k]];
      const uint8_t c = skimmerCloseness(s.rssi);
      if (k == _sel) g.fillRect(2, y - 1, L::W - 4, 17, t.focus);
      g.setTextColor(c == CL_HERE ? t.red : c == CL_NEAR ? t.amber : t.dim);
      snprintf(line, sizeof line, "%-10s %4d  %.20s", closenessName(c), s.rssi, s.name[0] ? s.name : (s.label ? s.label : "module"));
      g.drawString(line, 6, y);
      y += 18;
    }
    g.setFont(&fonts::Font0);
    g.setTextColor(t.dim);
    g.drawString("hears the BLE serial modules and ESP hotspots", 6, L::H - 22);
    g.drawString("a find is a reason to look, not proof", 6, L::H - 12);
  }
  void rotate(int d) override { _sel = constrain(_sel + d, 0, _n ? _n - 1 : 0); dirty = true; }
  void press() override { if (_n) openDetail(_idx[_sel]); }
  bool coasts() override { return false; }
private:
  uint32_t _start = 0, _at = 0;
  bool _listening = false, _weStarted = false;
  int _idx[6];
  int _n = 0, _sel = 0;
};

void openSkimmerCheck() { nav.push(new SkimmerView()); }

void addMenuRows(MenuView& v) {
  load();
  v.header("what's around");
  v.action("watch live", [] { openLive(); });
  v.action("skimmer check (at a pump or atm)", [] { openSkimmerCheck(); });
  static const uint8_t G[] = {G_SURVEIL, G_TRACKER, G_ROOM, G_HACKER, G_DRONE, G_SKIMMER};
  for (uint8_t g : G) {
    v.submenu(groupName(g), [g] { openGroup(g); }, [g]() -> String {
      String r = String(count(g));
      if (g == G_TRACKER && following()) r += String(", ") + following() + " following?";
      return r;
    });
  }
  v.header("alerts");
  static const char* const LABEL[] = {"", "surveillance gear", "a tracker following you", "room check finds", "hacking tools & attacks",
                                      "drones (remote id)", "skimmer modules (anywhere)"};
  for (uint8_t g : G) {
    v.toggle(LABEL[g], [g] { return s_alertOn[g]; }, [g] { s_alertOn[g] = !s_alertOn[g]; save(); });
  }
  v.toggle("alert sounds", [] { return s_sound; }, [] { s_sound = !s_sound; save(); });
  v.info("yours", []() -> String { return String(s_mineN) + " marked: no alerts"; });
}

}  // namespace watch
