// Team: the T-Deck's side of a MeshCore Open TAK team (team.h). The rules (when to
// beacon, alert repeats, merging pins, MeshCore TEAM's text formats) are Wadamesh-tak's
// own host-tested core, kept as it is in the Mesh-ATAK library; this file gives it the radio, the
// GPS, the battery and a place for its files, and draws what it knows.

#include "team.h"
#include <SPIFFS.h>
#include <esp_random.h>
#include <math.h>
#include "app.h"
#include "node.h"
#include "gps.h"
#include "haptic.h"
#include "audio_jingle.h"
#include "logstore.h"
#include <TeamMap.h>         // Mesh-ATAK

namespace teamui {
namespace {

// The well-known Public channel's key: never a team channel (everyone has it).
const uint8_t PUBLIC_KEY[16] = {0x8b, 0x33, 0x87, 0xe9, 0xc5, 0xcd, 0xea, 0x6a,
                                0xc9, 0xe5, 0xed, 0xba, 0xa1, 0x15, 0xcd, 0x72};

// Private channels only: a hashtag channel's key comes from its name, so anyone can listen.
bool privateChannel(const ChannelDetails& ch) {
  return ch.name[0] && ch.name[0] != '#' && memcmp(ch.channel.secret, PUBLIC_KEY, sizeof(PUBLIC_KEY)) != 0;
}

int channelIdx(const char* name) {
  if (!g_node || !name || !name[0]) return -1;
  for (int i = 0; i < MAX_GROUP_CHANNELS; i++) {
    ChannelDetails ch;
    if (g_node->getChannel(i, ch) && privateChannel(ch) && !strcmp(ch.name, name)) return i;
  }
  return -1;
}

uint32_t s_version = 0;
bool s_alarm = false;

class Io : public team::Io {
 public:
  uint32_t nowMs() override { return millis(); }
  uint32_t epoch() override { return app::timeValid() ? app::now() : 0; }
  uint32_t random32() override { return esp_random(); }
  void selfKey4(uint8_t out[4]) override {
    if (g_node) memcpy(out, g_node->self_id.pub_key, 4);
    else memset(out, 0, 4);
  }
  const char* nodeName() override { return g_node ? g_node->name() : "rabbit"; }
  bool fix(team::Fix& f) override {
    f = team::Fix();
    if (gps.hasFix()) {
      const GpsFix& g = gps.fix();
      f.lat = g.lat;
      f.lon = g.lon;
      f.gps = true;
      f.has_alt = true;
      f.alt_m = (int)lroundf(g.altitudeM);
      // A rough accuracy from the HDOP (about 5 m a unit for a consumer module).
      f.accuracy_m = g.hdop > 0 ? (uint8_t)constrain((int)lroundf(g.hdop * 5), 1, 250) : 10;
      return true;
    }
    double la, lo;   // no fix: the position set by hand (Settings), if any
    if (!app::myPosition(la, lo)) return false;
    f.lat = la;
    f.lon = lo;
    return true;
  }
  int batteryPct() override { return app::batteryPct(); }
  int batteryMv() override { return app::batteryMv(); }
  bool channelOk(const char* name) override { return channelIdx(name) >= 0; }
  bool send(const char* name, const uint8_t* d, size_t n) override {
    const int idx = channelIdx(name);
    ChannelDetails ch;
    if (idx < 0 || !g_node->getChannel(idx, ch)) return false;
    return g_node->sendTeamData(ch, TeamWire::kDataType, d, n);
  }
  bool sendText(const char* name, const char* text) override {
    const int idx = channelIdx(name);
    ChannelDetails ch;
    if (idx < 0 || !g_node->getChannel(idx, ch)) return false;
    return g_node->sendGroupMessage(g_node->getRTCClock()->getCurrentTimeUnique(), ch.channel, g_node->name(), text,
                                    strlen(text));
  }
  void advert() override { if (g_node) g_node->advertFlood(); }
  bool contactKey4(const char* name, uint8_t out[4]) override {
    if (!g_node || !name || !name[0]) return false;
    ContactsIterator it = g_node->startContactsIterator();
    ContactInfo c;
    while (it.hasNext(g_node, c))
      if (!strcmp(c.name, name)) { memcpy(out, c.id.pub_key, 4); return true; }
    return false;
  }
  bool selfKey6(uint8_t out[6]) override {
    if (!g_node) return false;
    memcpy(out, g_node->self_id.pub_key, 6);
    return true;
  }
  // Small files on the internal store: settings, pins, roles, routes.
  bool readFile(const char* name, uint8_t* buf, size_t cap, size_t* len) override {
    char path[24];
    snprintf(path, sizeof path, "/%s", name);
    if (!SPIFFS.exists(path)) return false;
    File f = SPIFFS.open(path, FILE_READ);
    if (!f) return false;
    const size_t n = f.size();
    if (n > cap) { f.close(); return false; }
    *len = f.read(buf, n);
    f.close();
    return *len == n;
  }
  bool writeFile(const char* name, const uint8_t* d, size_t n) override {
    char path[24];
    snprintf(path, sizeof path, "/%s", name);
    File f = SPIFFS.open(path, FILE_WRITE);
    if (!f) return false;
    const size_t w = f.write(d, n);
    f.close();
    return w == n;
  }
  void changed() override { s_version++; nav.invalidate(); }
  void alarm(const team::AlertRec&) override { s_alarm = true; }
};

Io s_io;
teammap::TeamMap* s_map = nullptr;   // Mesh-ATAK's front door: the core plus the team's drawings
team::Core* s_core = nullptr;

const char* channelName(int idx) {
  static ChannelDetails ch;
  if (!g_node || idx < 0 || !g_node->getChannel(idx, ch)) return nullptr;
  return ch.name;
}

String who(const uint8_t key4[4], const char* callsign) {
  if (callsign && callsign[0]) {
    char s[TeamWire::kMaxCallsign * 2 + 1];
    sanitize(callsign, s, sizeof s);
    return String(s);
  }
  char k[12];
  snprintf(k, sizeof k, "%02X%02X%02X%02X", key4[0], key4[1], key4[2], key4[3]);
  return String(k);
}

// "1.2 km NE" from here, or "" with no position of our own.
String rangeFrom(double lat, double lon) {
  double la, lo;
  if (!app::myPosition(la, lo)) return String("");
  const double km = app::distanceKm(la, lo, lat, lon);
  static const char* P[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  const double b = TeamWire::bearingDeg(la, lo, lat, lon);
  return String(app::fmtDistance(km)) + " " + P[(int)((b + 22.5) / 45.0) % 8];
}

String ago(uint32_t heardMs) {
  const uint32_t s = (millis() - heardMs) / 1000;
  if (s < 60) return String(s) + "s ago";
  if (s < 3600) return String(s / 60) + "m ago";
  return String(s / 3600) + "h ago";
}

}  // namespace

team::Core* core() { return s_core; }
teammap::TeamMap* map() { return s_map; }
uint32_t version() { return s_version; }
bool on() { return s_core && s_core->active(); }
bool wantsGps() { return on() && s_core->cfg.share; }

void begin() {
  if (s_core) return;
  s_map = new teammap::TeamMap(s_io);
  s_core = &s_map->core;
  s_map->begin();
  if (s_core->cfg.enabled) logs.add(LOG_INFO, "team: on, channel %s", s_core->cfg.channel);
}

void tick() {
  if (!s_map || !g_node) return;
  s_map->loop();
  if (s_alarm) {
    s_alarm = false;
    team::AlertRec* r = s_core->firstUnacked();
    if (r) {
      char text[120];
      snprintf(text, sizeof text, "%s: %s%s%s", who(r->a.key4, r->a.callsign).c_str(), TeamWire::alertName(r->a.type),
               r->a.note[0] ? " - " : "", r->a.note);
      haptic.pattern(app::themeSpec().vibeDm.seq, app::themeSpec().vibeDm.n);
      if (ui_settings.sound) jingle.play(app::themeSpec().dm);
      nav.banner("TEAM ALERT", text, 15000, [] { open(); }, Nav::BANNER_URGENT);
      logs.add(LOG_WARN, "team alert: %s", text);
    }
  }
}

void onData(int channelIdx, const uint8_t* data, size_t len) {
  if (!s_core) return;
  const char* name = channelName(channelIdx);
  if (name) s_map->onChannelData(name, TeamWire::kDataType, data, len);
}

bool onText(int channelIdx, const char* sender, const char* body, uint32_t sentEpoch) {
  if (!s_core) return false;
  const char* name = channelName(channelIdx);
  if (!name) return false;
  if (s_core->onText(name, sender, body)) return true;
  s_core->noteChannelText(name, sender, sentEpoch, body);
  return false;
}

String tileText() {
  if (!s_core || !s_core->cfg.enabled) return String("off");
  if (!s_core->active()) return String("no channel");
  if (s_core->sosActive()) return String("SOS ON");
  int live = 0, alerts = 0;
  for (int i = 0; i < team::kMaxMembers; i++) {
    team::Member* m = s_core->member(i);
    if (m && s_core->freshness(*m) == team::Fresh::Live) live++;
  }
  for (int i = 0; i < team::kMaxAlerts; i++) {
    team::AlertRec* a = s_core->alert(i);
    if (a && a->a.active && !a->acked) alerts++;
  }
  if (alerts) return String(alerts) + " ALERT" + (alerts > 1 ? "S" : "");
  return String(live) + " live";
}

// ---- screens ------------------------------------------------------------------------------
namespace {

void membersPage() {
  nav.push(new TextPageView("Teammates", [](std::vector<String>& out) {
    if (!s_core) return;
    int n = 0;
    for (int i = 0; i < team::kMaxMembers; i++) {
      team::Member* m = s_core->member(i);
      if (!m) continue;
      n++;
      const TeamWire::Position& p = m->pos;
      const team::Fresh fr = s_core->freshness(*m);
      String line = who(p.key4, p.callsign);
      if (p.sos) line += "  SOS";
      char role[24];
      s_core->roleName(p.role, role, sizeof role);
      line += String("  ") + role;
      if (TeamWire::statusName(p.status)[0]) line += String("  ") + TeamWire::statusName(p.status);
      out.push_back(line);
      String l2 = "   ";
      l2 += p.has_pos ? rangeFrom(p.lat, p.lon) : String("no position");
      l2 += String("  ") + ago(m->heard_ms);
      if (fr == team::Fresh::Stale) l2 += " (stale)";
      if (fr == team::Fresh::Lost) l2 += " (lost)";
      if (p.battery_pct >= 0) l2 += String("  batt ") + p.battery_pct + "%";
      out.push_back(l2);
    }
    if (!n) out.push_back("no teammates heard yet");
  }));
}

void pinsPage() {
  nav.push(new TextPageView("Team pins", [](std::vector<String>& out) {
    if (!s_core) return;
    int n = 0;
    for (int i = 0; i < team::kMaxMarkers; i++) {
      TeamWire::Marker* m = s_core->marker(i);
      if (!m) continue;
      n++;
      char label[TeamWire::kMaxLabel * 2 + 1];
      sanitize(m->label[0] ? m->label : TeamWire::kindName(m->kind), label, sizeof label);
      out.push_back(String(label) + "  (" + TeamWire::kindName(m->kind) + ")");
      String l2 = String("   ") + rangeFrom(m->lat, m->lon);
      if (m->note[0]) {
        char note[TeamWire::kMaxNote * 2 + 1];
        sanitize(m->note, note, sizeof note);
        l2 += String("  ") + note;
      }
      out.push_back(l2);
    }
    if (!n) out.push_back("no pins yet");
  }));
}

void alertsPage() {
  auto* v = new TextPageView("Team alerts", [](std::vector<String>& out) {
    if (!s_core) return;
    int n = 0;
    for (int i = 0; i < team::kMaxAlerts; i++) {
      team::AlertRec* r = s_core->alert(i);
      if (!r) continue;
      n++;
      String line = who(r->a.key4, r->a.callsign) + ": " + TeamWire::alertName(r->a.type);
      line += r->a.active ? (r->acked ? "  (seen)" : "  ACTIVE") : "  (over)";
      out.push_back(line);
      String l2 = String("   ") + (r->a.has_pos ? rangeFrom(r->a.lat, r->a.lon) : String("no position"));
      l2 += String("  ") + ago(r->heard_ms);
      if (r->a.note[0]) {
        char note[TeamWire::kMaxAlertNote * 2 + 1];
        sanitize(r->a.note, note, sizeof note);
        l2 += String("  ") + note;
      }
      out.push_back(l2);
    }
    if (!n) out.push_back("no alerts");
    out.push_back("");
    out.push_back("press: mark them all seen");
  });
  v->onPress = [] {
    if (!s_core) return;
    for (team::AlertRec* r = s_core->firstUnacked(); r; r = s_core->firstUnacked()) s_core->acknowledge(*r);
    nav.toast("alerts marked seen");
  };
  nav.push(v);
}

void dropPin() {
  double la, lo;
  if (!app::myPosition(la, lo)) { nav.toast("no position yet: needs a gps fix", 3000); return; }
  nav.push(new PromptView("Drop a pin here", "a name for it (enter: save)", "", TeamWire::kMaxLabel, [la, lo](const String& s) {
    if (!s_core) return;
    if (s_core->putMarker(nullptr, 0, la, lo, s.c_str(), "")) nav.toast("pin sent to the team");
    else nav.toast("couldn't send the pin", 3000);
  }));
}

void channelStep() {
  if (!g_node || !s_core) return;
  int cur = channelIdx(s_core->cfg.channel);
  for (int k = 1; k <= MAX_GROUP_CHANNELS; k++) {
    const int j = (cur + k + MAX_GROUP_CHANNELS) % MAX_GROUP_CHANNELS;
    ChannelDetails ch;
    if (g_node->getChannel(j, ch) && privateChannel(ch)) {
      strlcpy(s_core->cfg.channel, ch.name, sizeof s_core->cfg.channel);
      s_core->identityChanged();
      return;
    }
  }
  nav.toast("join a private channel first (from the phone app or Chats)", 3500);
}

}  // namespace

void open() {
  if (!s_core) { nav.toast("radio not running"); return; }
  auto* m = new MenuView("Team");
  m->rebuild = [](MenuView& v) {
    v.clear();
    team::Core& c = *s_core;
    v.toggle("team on", [] { return s_core->cfg.enabled; }, [] {
      s_core->cfg.enabled = !s_core->cfg.enabled;
      if (s_core->cfg.enabled && !s_core->cfg.channel[0]) channelStep();
      s_core->identityChanged();
      logs.add(LOG_INFO, "team: %s", s_core->cfg.enabled ? "on" : "off");
    });
    v.value("team channel", []() -> String {
      if (!s_core->cfg.channel[0]) return String("pick one");
      char nm[40];
      sanitize(s_core->cfg.channel, nm, sizeof nm);
      return String(nm) + (channelIdx(s_core->cfg.channel) < 0 ? " (not joined)" : "");
    }, [] { channelStep(); nav.invalidate(); });
    v.value("callsign", []() -> String { return String(s_core->callsign()); }, [] {
      nav.push(new PromptView("Callsign", "what teammates see (empty: the node name)", s_core->cfg.callsign,
                              TeamWire::kMaxCallsign, [](const String& s) {
                                strlcpy(s_core->cfg.callsign, s.c_str(), sizeof s_core->cfg.callsign);
                                s_core->identityChanged();
                              }));
    });
    v.adjust("role", []() -> String { char r[24]; s_core->roleName(s_core->cfg.role, r, sizeof r); return String(r); }, [](int d) {
      int r = s_core->cfg.role;
      for (int k = 0; k < TeamWire::kMaxRoleId + 1; k++) {
        r = (r + (d > 0 ? 1 : TeamWire::kMaxRoleId)) % (TeamWire::kMaxRoleId + 1);
        if (s_core->roleAvailable(r)) break;
      }
      s_core->cfg.role = (uint8_t)r;
      s_core->identityChanged();
    });
    v.adjust("colour", []() -> String { return String(TeamWire::colorName(s_core->cfg.color)); }, [](int d) {
      s_core->cfg.color = (uint8_t)((s_core->cfg.color + d + TeamWire::kColors) % TeamWire::kColors);
      s_core->identityChanged();
    });
    v.adjust("status", []() -> String { const char* s = TeamWire::statusName(s_core->cfg.status); return String(s[0] ? s : "none"); },
             [](int d) {
               s_core->cfg.status = (uint8_t)((s_core->cfg.status + d + TeamWire::kStatuses) % TeamWire::kStatuses);
               s_core->identityChanged();
             });
    v.toggle("share my position", [] { return s_core->cfg.share; }, [] {
      s_core->cfg.share = !s_core->cfg.share;
      s_core->identityChanged();
    });
    v.header("the team");
    v.submenu("teammates", [] { membersPage(); }, []() -> String {
      int n = 0;
      for (int i = 0; i < team::kMaxMembers; i++) if (s_core->member(i)) n++;
      return String(n);
    });
    v.submenu("pins", [] { pinsPage(); }, []() -> String {
      int n = 0;
      for (int i = 0; i < team::kMaxMarkers; i++) if (s_core->marker(i)) n++;
      return String(n);
    });
    v.submenu("alerts", [] { alertsPage(); }, []() -> String {
      int n = 0;
      for (int i = 0; i < team::kMaxAlerts; i++) {
        team::AlertRec* a = s_core->alert(i);
        if (a && a->a.active && !a->acked) n++;
      }
      return n ? String(n) + " new" : String("none");
    });
    v.info("routes & drawings", []() -> String {
      int r = 0;
      for (int i = 0; i < team::kMaxRoutes; i++) if (s_core->route(i)) r++;
      return String(r) + " / " + (s_map ? s_map->shapes.count() : 0) + "  (on the map)";
    });
    v.action("show on the map", [] { app::openMap(); });
    v.header("send");
    v.action("drop a pin here", [] {
      if (!on()) { nav.toast("turn the team on first", 2500); return; }
      dropPin();
    });
    v.action("send my position now", [] {
      if (!on()) { nav.toast("turn the team on first", 2500); return; }
      nav.toast(s_core->sendPosition() ? "position sent" : "couldn't send (no position?)", 2500);
    });
    if (c.sosActive()) {
      v.action("CANCEL TEAM SOS", [] { s_core->cancelAlert(); nav.toast("SOS cancelled"); });
    } else {
      v.action("send TEAM SOS", [] {
        if (!on()) { nav.toast("turn the team on first", 2500); return; }
        nav.push(new ConfirmView("Send SOS to the team?", "with your position, repeated until you cancel", [] {
          s_core->raiseAlert(0, "");
          logs.add(LOG_WARN, "team: SOS sent");
        }));
      });
    }
    v.info("works with", []() -> String { return String("ATAK + MeshCore Open TAK, Wadamesh-tak"); });
  };
  m->rebuild(*m);
  nav.push(m);
}

}  // namespace teamui
