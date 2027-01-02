#include "app.h"
#include "node.h"
#include "history.h"
#include "dataio.h"
#include "gps.h"
#include "logstore.h"
#include "fieldtools.h"
#include "wardrive.h"   // RabbitMesh
#include "deck.h"
#include "watch.h"
#include "watch_core.h"
#include "flock.h"
#include "spots.h"
#include "visit.h"
#include "meshtools.h"
#include "burrow.h"
#include "rabbitmesh_pages.h"
#include "build_tag.h"
#include "warren.h"       // RabbitMesh
#include "fx.h"
#include "extport.h"
#if BOARD_HAS_TOUCH
#include "hwcheck.h"   // src/tdeck
#endif
#include "board_pins.h"
#if BOARD_HAS_REPORTS
#include "bugreport.h"
#include "netwifi.h"
#endif
#include <SPIFFS.h>
#include <SD.h>

extern uint32_t g_shotAt;          // main.cpp: take a screenshot at this millis()

static const char* payloadName(uint8_t t) {
  static const char* N[] = {"REQ", "RESP", "TXT", "ACK", "ADVERT", "GRP_TXT", "GRP_DATA", "ANON",
                            "PATH", "TRACE", "MULTI", "CTRL", "?12", "?13", "?14", "RAW"};
  return N[t & 15];
}

// ---- discover --------------------------------------------------------------------------------
class DiscoverView : public View {
public:
  DiscoverView() { scan(); }
  void scan() {
    if (!g_node || !g_node->discover()) { nav.toast("radio busy"); return; }
    _started = millis();
    _focus = 0;
    _seen = 0;
    _doneDrawn = false;
    dirty = true;
  }
  void tick() override {
    if (!g_node) return;
    if (g_node->discoveredCount != _seen) {
      // Each new answer lands on the scope with the theme's ping.
      for (uint8_t i = _seen; i < g_node->discoveredCount; i++) {
        int x, y;
        blipPos(g_node->discovered[i], x, y);
        fx::ping(x, y);
      }
      _seen = g_node->discoveredCount;
      dirty = true;
    }
    if (millis() - _started < LISTEN_MS) dirty = true;     // the sweep turns every frame
    else if (!_doneDrawn) { _doneDrawn = true; dirty = true; }
  }
  void rotate(int d) override {
    const int n = g_node ? g_node->discoveredCount : 0;
    if (n) { _focus = ((_focus + d) % n + n) % n; dirty = true; }
  }
  void key(char c) override { if (c == 'r') scan(); else if (c == '\n') press(); }
  // A finger: tap an answer to open it; tap the scope, or the header's right side,
  // to listen again.
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap) return false;
    const int n = g_node ? g_node->discoveredCount : 0;
    if (e.y < L::BODY_Y) {
      if (e.x < L::W / 2) return false;
      scan();
      return true;
    }
    if (e.x < LX - 8) { scan(); return true; }
    if (e.y < L::BODY_Y + 18) return false;
    const int i = firstRow(n) + (e.y - L::BODY_Y - 18) / 22;
    if (i < 0 || i >= n) return false;
    _focus = i;
    press();
    return true;
  }
  void press() override {
    if (!g_node || _focus >= g_node->discoveredCount) { scan(); return; }
    const DiscoverHit& h = g_node->discovered[_focus];
    if (g_node->contact(h.pub)) app::openContactDetail(h.pub);
    else nav.toast("not a contact yet - it will be once it adverts");
  }
  void draw(Canvas& g) override {
    const Theme& t = nav.theme();
    const uint32_t age = millis() - _started;
    const bool live = age < LISTEN_MS;
    char right[32];
    snprintf(right, sizeof(right), live ? (RM_SYSTEM_UI ? "Listening %lus" : "listening %lus")
                                        : RM_SYSTEM_UI ? (BOARD_HAS_TOUCH ? "Tap: again" : "R: again")
                                        : BOARD_HAS_TOUCH ? "done  tap: again" : "done  r = rescan",
             (unsigned long)((LISTEN_MS - min(age, LISTEN_MS)) / 1000 + 1));
    drawHeader(g, "Discover nearby", right);
    const int n = g_node ? g_node->discoveredCount : 0;

#if RM_SYSTEM_UI
    rmpage::discoverScope(g, t, RX, RY, RR, live ? age * 6.2832f / 1700.0f : -1);
    const int top = firstRow(n);
    auto answer = [&](int i, char* nm, size_t cap) {
      const DiscoverHit& h = g_node->discovered[i];
      ContactInfo* c = g_node->contact(h.pub);
      if (c) strlcpy(nm, c->name, cap);
      else snprintf(nm, cap, "%02x%02x%02x (new)", h.pub[0], h.pub[1], h.pub[2]);
      rmpage::Answer a{nm, h.theirSnr4 / 4.0f, h.ourSnr4 / 4.0f, 0, 0, (uint32_t)(millis() - h.at), i == _focus};
      blipPos(h, a.x, a.y);
      return a;
    };
    char nm[36];
    for (int pass = 0; pass < 2; pass++)                   // the picked answer last, on top
      for (int i = 0; i < n; i++) if ((i == _focus) == (pass == 1)) rmpage::discoverBlip(g, answer(i, nm, sizeof(nm)));
    if (!n) { rmpage::discoverNone(g, t, live); return; }
    rmpage::discoverHead(g, t, n);
    for (int i = top; i < n && i < top + 7; i++) rmpage::discoverRow(g, t, L::BODY_Y + 18 + (i - top) * 22, answer(i, nm, sizeof(nm)));
    rmpage::discoverFoot(g, t);
    return;
#endif
    // The scope on the left: a sweep while listening, a blip for each answer.
    fx::radar(g, RX, RY, RR, live ? age * 6.2832f / 1700.0f - 1.5708f : -1);
    for (int i = 0; i < n; i++) {
      int x, y;
      blipPos(g_node->discovered[i], x, y);
      const uint32_t since = millis() - g_node->discovered[i].at;
      fx::blip(g, x, y, since < 900 ? 1.0f - since / 900.0f : 0, i == _focus);
    }

    // The list on the right.
    const int lx = LX;
    if (!n) {
      g.setTextColor(t.dim, t.bg);
      g.drawString(live ? "asking repeaters in" : "no answers.", lx, L::BODY_Y + 30);
      g.drawString(live ? (NARROW ? "direct range..." : "direct range to answer...")
                        : (BOARD_HAS_TOUCH ? "tap to try again" : "press to try again"), lx, L::BODY_Y + 48);
      return;
    }
    g.setTextColor(t.greenDim, t.bg);
    g.drawString("node", lx, L::BODY_Y + 2);
    g.drawString("they", THEY_X, L::BODY_Y + 2);
    g.drawString("we", WE_X, L::BODY_Y + 2);
    const int first = firstRow(n);
    for (int i = first; i < n && i < first + 7; i++) {
      const DiscoverHit& h = g_node->discovered[i];
      const int y = L::BODY_Y + 20 + (i - first) * 22;
      const bool on = i == _focus;
      if (on) g.fillRect(lx - 4, y - 2, L::W - lx + 4, 22, t.focus);
      ContactInfo* c = g_node->contact(h.pub);
      char nm[36];
      if (c) sanitize(c->name, nm, sizeof(nm));
      else snprintf(nm, sizeof(nm), "%02x%02x%02x (new)", h.pub[0], h.pub[1], h.pub[2]);
      richFit(g, nm, THEY_X - lx - 6);
      const uint16_t bg = on ? t.focus : t.bg;
      g.setTextColor(on ? t.green : t.white, bg);
      drawRich(g, nm, lx, y);
      char a[12], b[12];
      snprintf(a, sizeof(a), "%.0f", h.theirSnr4 / 4.0);
      snprintf(b, sizeof(b), "%.0f", h.ourSnr4 / 4.0);
      g.setTextColor(h.theirSnr4 > 0 ? t.green : h.theirSnr4 > -28 ? t.amber : t.red, bg);
      g.drawString(a, THEY_X, y);
      g.setTextColor(h.ourSnr4 > 0 ? t.green : h.ourSnr4 > -28 ? t.amber : t.red, bg);
      g.drawString(b, WE_X, y);
      g.setTextColor(t.dim, bg);
      g.drawString("dB", THEY_X + g.textWidth(a) + 3, y);
      g.drawString("dB", WE_X + g.textWidth(b) + 3, y);
    }
  }
private:
  static constexpr uint32_t LISTEN_MS = 12000;
  // The scope (centre, radius) and the list's columns. On a narrow screen (the
  // T-Deck) the scope shrinks and the columns move in to fit.
  static constexpr bool NARROW = L::W < 400;
  static constexpr int RX = NARROW ? 60 : 92, RY = NARROW ? 140 : 132, RR = NARROW ? 54 : 82;
  static constexpr int LX = RX + RR + (NARROW ? 12 : 16);
  static constexpr int THEY_X = NARROW ? L::W - 84 : 348, WE_X = NARROW ? L::W - 42 : 418;
  // The first of the seven rows shown, keeping the focus in view.
  int firstRow(int n) const { return max(0, min(_focus - 3, n - 7)); }

  // Where an answer sits on the scope: its bearing from its key (stable, so a
  // node lands in the same place every scan), its distance from how well we
  // heard it - a strong signal sits near the middle.
  static void blipPos(const DiscoverHit& h, int& x, int& y) {
    const float a = ((h.pub[0] << 8) | h.pub[1]) / 65536.0f * 6.2832f;
    const float snr = h.ourSnr4 / 4.0f;
    const float d = RR * max(0.18f, min(0.92f, (12.0f - snr) / 32.0f));
    x = RX + (int)(cosf(a) * d);
    y = RY + (int)(sinf(a) * d);
  }

  uint32_t _started = 0;
  uint8_t _seen = 0;
  int _focus = 0;
  bool _doneDrawn = false;
};

// ---- text pages ------------------------------------------------------------------------------
static void signalPage() {
  nav.push(new TextPageView("Radio", [](std::vector<String>& out) {
    if (!g_node) { out.push_back("radio not running"); return; }
    NodePrefs& p = g_node->prefs();
    char b[72];
    snprintf(b, sizeof(b), "%.4f MHz  bw %.1f  sf%u  cr%u  %d dBm", p.freq, p.bw, p.sf, p.cr, p.tx_power_dbm); out.push_back(b);
    snprintf(b, sizeof(b), "last packet    rssi %.0f dBm   snr %.1f dB", g_node->lastRssi(), g_node->lastSnr()); out.push_back(b);
    snprintf(b, sizeof(b), "noise floor    %d dBm", g_node->noiseFloor()); out.push_back(b);
    snprintf(b, sizeof(b), "received       %lu  (%lu errors)", (unsigned long)g_node->rxCount(), (unsigned long)g_node->rxErrors()); out.push_back(b);
    snprintf(b, sizeof(b), "sent           %lu", (unsigned long)g_node->txCount()); out.push_back(b);
    snprintf(b, sizeof(b), "flood  rx %lu  tx %lu", (unsigned long)g_node->getNumRecvFlood(), (unsigned long)g_node->getNumSentFlood()); out.push_back(b);
    snprintf(b, sizeof(b), "direct rx %lu  tx %lu", (unsigned long)g_node->getNumRecvDirect(), (unsigned long)g_node->getNumSentDirect()); out.push_back(b);
    const uint32_t up = millis() / 1000;
    snprintf(b, sizeof(b), "airtime        %lu s  (%.2f%% of uptime)", (unsigned long)g_node->airtimeSecs(),
             up ? g_node->airtimeSecs() * 100.0 / up : 0.0); out.push_back(b);
    snprintf(b, sizeof(b), "client repeat  %s", p.isRepeatEn() ? "ON - forwarding" : "off"); out.push_back(b);
  }, 1000));
}

static void packetLogPage() {
  auto* v = new TextPageView("Packets (live)", [](std::vector<String>& out) {
    if (!g_node) return;
    const uint8_t n = g_node->pktCount;
    for (uint8_t i = 0; i < n; i++) {
      const PacketLogEntry& e = g_node->pktLog[(g_node->pktHead + InwNode::PKT_LOG_MAX - n + i) % InwNode::PKT_LOG_MAX];
      char b[80];
      const uint32_t ago = (millis() - e.at) / 1000;
      static const char* R[] = {"tflood", "flood", "direct", "tdirect"};
      if (e.tx) snprintf(b, sizeof(b), "%4lus  TX %-8s %-7s %uB", (unsigned long)ago, payloadName(e.payloadType), R[e.routeType & 3], e.len);
      else snprintf(b, sizeof(b), "%4lus  rx %-8s %-7s %uh %4ddBm %5.1fdB", (unsigned long)ago, payloadName(e.payloadType),
                    R[e.routeType & 3], e.hops, e.rssi, e.snr4 / 4.0);
      out.push_back(b);
    }
  }, 700);
  v->stickToBottom();
  nav.push(v);
}

static void recentPage() {
  nav.push(new TextPageView("Recently heard", [](std::vector<String>& out) {
    if (!g_node) return;
    AdvertPath ap[16];
    const int n = g_node->getRecentlyHeard(ap, 16);
    for (int i = 0; i < n; i++) {
      if (!ap[i].recv_timestamp) continue;
      char b[96];
      snprintf(b, sizeof(b), "%-22.22s %6s  %u hop%s", ap[i].name, timeAgo(ap[i].recv_timestamp),
               ap[i].path_len & 63, (ap[i].path_len & 63) == 1 ? "" : "s");
      out.push_back(b);
    }
    if (out.empty()) out.push_back("no adverts heard since boot");
  }, 2000));
}

static void gpsPage() {
  nav.push(new TextPageView("GPS", [](std::vector<String>& out) {
    char b[64];
    const GpsFix& f = gps.fix();
    snprintf(b, sizeof(b), "receiver   %s", !ui_settings.gpsOn ? "off" : gps.started() ? "on" : "not found"); out.push_back(b);
    // Whether a module is there at all, and what it can hear: "searching" used to be
    // all this said, the same for a module with no sky and for no module.
    if (ui_settings.gpsOn && gps.started()) {
      if (!gps.bytesRead) out.push_back("module     not heard - check its wiring");
      else if (!gps.goodSentences) out.push_back("module     sending, but garbled");
      else {
        const char* ant = gps.antenna();
        snprintf(b, sizeof(b), "module     talking%s%s", *ant ? ", antenna " : "", ant); out.push_back(b);
        const uint8_t n = gps.heard(), sig = gps.bestSignal();
        if (n) snprintf(b, sizeof(b), "hearing    %u satellite%s, best %u %s", n, n == 1 ? "" : "s", sig, sig >= 35 ? "strong" : sig >= 25 ? "ok" : "weak");
        else snprintf(b, sizeof(b), "hearing    0 satellites - needs open sky");
        out.push_back(b);
        snprintf(b, sizeof(b), "sat clock  %s", gps.timeKnown() ? "yes" : "not yet"); out.push_back(b);
      }
    }
    snprintf(b, sizeof(b), "fix        %s", gps.fresh() ? "yes" : "searching"); out.push_back(b);
#if RABBITMESH
    // What the module itself says about the fix: tells "no fix yet" from "a fix it isn't reading".
    {
      const char st = gps.rmcStatus();
      snprintf(b, sizeof(b), "# module   rmc %s, gga quality %u, %u sats in the fix",
               st == 'A' ? "fix" : st == 'V' ? "no fix" : "not sent", gps.ggaQuality(), gps.ggaUsed());
      out.push_back(b);
    }
#endif
    snprintf(b, sizeof(b), "satellites %u", f.satellites); out.push_back(b);
    if (gps.fresh()) {
      snprintf(b, sizeof(b), "position   %.6f, %.6f", f.lat, f.lon); out.push_back(b);
    }
    if (f.year) { snprintf(b, sizeof(b), "utc        %04u-%02u-%02u %02u:%02u:%02u", f.year, f.month, f.day, f.hour, f.minute, f.second); out.push_back(b); }
    if (g_node) {
      snprintf(b, sizeof(b), "advert pos %.5f, %.5f", g_node->prefs().node_lat, g_node->prefs().node_lon); out.push_back(b);
      snprintf(b, sizeof(b), "sharing    %s", g_node->prefs().advert_loc_policy ? "in adverts" : "not shared"); out.push_back(b);
    }
  }, 1000));
}

void deviceInfoPage() {
  nav.push(new TextPageView("Device", [](std::vector<String>& out) {
    char b[72];
#if RABBITMESH
    snprintf(b, sizeof(b), "firmware     RabbitMesh v%s  (MeshCore %s)", RM_VERSION_SHOWN, FIRMWARE_VERSION); out.push_back(b);
#else
    snprintf(b, sizeof(b), "firmware     Squatch Mesh %s  (MeshCore %s)", FW_VERSION, FIRMWARE_VERSION); out.push_back(b);
#endif
    if (g_node) {
      char h[20];
      mesh::Utils::toHex(h, g_node->self_id.pub_key, 8);
      snprintf(b, sizeof(b), "node         %s", g_node->name()); out.push_back(b);
      snprintf(b, sizeof(b), "public key   %s...", h); out.push_back(b);
      int chans = 0;
      for (int i = 0; i < MAX_GROUP_CHANNELS; i++) { ChannelDetails c; if (g_node->getChannel(i, c) && c.name[0]) chans++; }
      snprintf(b, sizeof(b), "contacts     %d / %d    channels %d / %d", g_node->getNumContacts(), MAX_CONTACTS, chans, MAX_GROUP_CHANNELS); out.push_back(b);
      snprintf(b, sizeof(b), "ble pin      %06lu  %s", (unsigned long)blePin(), bleConnected() ? "(phone linked)" : ""); out.push_back(b);
    }
    snprintf(b, sizeof(b), "messages     %u stored", history.size()); out.push_back(b);
    snprintf(b, sizeof(b), "heap         %u kB free   psram %u kB free", (unsigned)(ESP.getFreeHeap() / 1024), (unsigned)(ESP.getFreePsram() / 1024)); out.push_back(b);
    snprintf(b, sizeof(b), "flash store  %u / %u kB", (unsigned)(SPIFFS.usedBytes() / 1024), (unsigned)(SPIFFS.totalBytes() / 1024)); out.push_back(b);
    if (sdMounted()) { snprintf(b, sizeof(b), "sd card      %llu MB free", (unsigned long long)(sdFreeBytes() / 1048576ULL)); out.push_back(b); }
    else out.push_back(sdState() == SD_UNREADABLE ? "sd card      can't be read: Settings > Backups" : "sd card      none");
#if BOARD_BATT_UNSEEN_ON_USB
    if (app::pluggedIn()) snprintf(b, sizeof(b), "battery      %s  on usb power", app::batteryText());
    else
#endif
    snprintf(b, sizeof(b), "battery      %s  %u mV", app::batteryText(), app::batteryMv());
    out.push_back(b);
    snprintf(b, sizeof(b), "uptime       %lu min", (unsigned long)(millis() / 60000)); out.push_back(b);
    if (ui_settings.lastSdBackup) { snprintf(b, sizeof(b), "sd backup    %s ago", timeAgo(ui_settings.lastSdBackup)); out.push_back(b); }
  }, 2000));
}

void logsPage() {
  nav.push(new TextPageView("Log", [](std::vector<String>& out) {
    for (uint8_t i = 0; i < logs.count(); i++) out.push_back(logs.line(i));
  }, 2000));
}

// RabbitMesh: the deck's tiles open these two screens of ours.
namespace deckhooks {
void discover() { nav.push(new DiscoverView()); }
void sniffer() { packetLogPage(); }
void gps() { gpsPage(); }
}

// RabbitMesh: where the new things are. Most sit inside a tool, so here each opens in one press.
void app::openWhatsNew() {
  auto* m = new MenuView("What's new");
#if RM_SYSTEM_UI
  m->header("cameras, sensors, tags, drones");
  m->action("watch: what's around you", [] { flockhunt::openMenu(); });
  m->submenu("cameras heard", [] { watch::openKind(watchcore::G_SURVEIL); }, []() -> String { return String(watch::count(watchcore::G_SURVEIL)); });
  m->submenu("sound sensors heard", [] { watch::openKind(watchcore::G_SOUND); }, []() -> String { return String(watch::count(watchcore::G_SOUND)); });
  m->submenu("drones heard", [] { watch::openKind(watchcore::G_DRONE); }, []() -> String { return String(watch::count(watchcore::G_DRONE)); });
  m->submenu("what you've checked", [] { spots::openAnswers(); }, []() -> String { return String(spots::answers()); });
  m->info("open a camera for", []() -> String { return String("what is it? / heard here"); });
  m->header("mesh");
  m->submenu("Meshtastic", [] { visit::open(); }, []() -> String { return visit::line(); });
  m->submenu("antenna test", [] { meshtools::openAntenna(); }, []() -> String { return String("A against B"); });
  m->submenu("repeater watch", [] { meshtools::openWatch(); }, []() -> String { return meshtools::watchText(); });
  m->submenu("roll call", [] { meshtools::openRoll(); }, []() -> String { return String("everyone OK?"); });
  m->action("carrot hogs: who used the air", [] { meshtools::openHogs(); });
  m->header("fun");
  m->action("the burrow: games, rain, tunes", [] { burrow::open(); });
#endif
  nav.push(m);
}

void app::openTools() {
  auto* m = new MenuView("Tools");
  m->action("what's new in this version", [] { app::openWhatsNew(); });
  m->action("deck: rf monitor, airtime, radar", [] { deck::open(); });   // RabbitMesh
  m->action("RabbitMesh - level & badges", [] { warren::open(); });   // RabbitMesh
  m->header("mesh");
  m->action("advert: nearby (zero hop)", [] { nav.toast(g_node && g_node->advertZeroHop() ? "advert sent nearby" : "failed"); });
  m->action("advert: whole mesh (flood)", [] { nav.toast(g_node && g_node->advertFlood() ? "flood advert sent" : "failed"); });
  m->action("discover repeaters nearby", [] { nav.push(new DiscoverView()); });
  m->action("recently heard", [] { recentPage(); });
  m->action("trace / ping / console", [] { app::openContacts(); nav.toast("pick a contact"); });
  m->action("wardrive: lora coverage map", [] { wardrive::openMenu(); });   // RabbitMesh
  m->action("field: range test, sos, trail", [] { field::openMenu(); });
  m->header("radio");
  m->action("signal + radio stats", [] { signalPage(); });
  m->action("packet sniffer", [] { packetLogPage(); });
  m->header("device");
  m->action("gps", [] { gpsPage(); });
#if BOARD_HAS_EXT_HEADER
  m->action("top header: sensors, IO9", [] { ext::openPage(); });
#endif
  m->action("device info", [] { deviceInfoPage(); });
#if BOARD_HAS_TOUCH
  m->action("hardware check", [] { openHardwareCheck(); });
  m->action("touch test", [] { openTouchTest(); });
#endif
  m->action("log", [] { logsPage(); });
#if BOARD_HAS_REPORTS
  // Something looks wrong and nothing crashed: send the log as it is now.
  // First a box for what happened: a log alone doesn't say which screen or what was
  // wrong. Left empty, the log goes without; backed out of, nothing is sent.
  m->action("send log to the developer", [] {
    prompt("Send log", "what happened? (optional)", "", 200, [](const String& note) {
      String n = note;
      n.trim();
      if (!report::sendLog("sent from tools", n)) { nav.toast("can't right now - reports are full, or storage is", 3000); return; }
      nav.toast(wifi::connected() ? "sending in a few seconds - thanks!" : "it goes the next time wi-fi is on", 3000);
    });
  });
#endif
  m->action("test notification", [] { app::testNotify(); });
#if INW_DEV   // for documentation screenshots: the developer build only
  m->action("screenshot in 5 s (to sd)", [] { g_shotAt = millis() + 5000; nav.toast("go to the screen - capturing in 5 s"); });
#endif
  nav.push(m);
}
