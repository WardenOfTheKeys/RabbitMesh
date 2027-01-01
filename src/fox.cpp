// RabbitMesh fox hunt (see fox.h).
#include "fox.h"
#include "tool_draw.h"
#include "btmaker_core.h"
#include <vector>
#include "app.h"
#include "node.h"
#include "fieldtools.h"
#include "wardrive.h"
#include "audio_jingle.h"
#include "ui.h"
#include "fox_core.h"
#include "direction_draw.h"
#include "gps.h"
#include <WiFi.h>
#include <algorithm>
#include "netwifi.h"
#include "wifidrive.h"
#include "flock.h"
#include <BLEDevice.h>
#include <BLEScan.h>
#include "ble_up.h"
#include "watch.h"
#include "watch_core.h"
#include "logstore.h"
#include <esp_wifi.h>

namespace fox {

using namespace foxcore;

constexpr uint32_t PROBE_MS = 8000;      // a ping every 8 s: zero-hop, but it's still airtime
constexpr uint32_t HARVEST_MS = 5000;    // answers come in within this
constexpr uint32_t STALE_ANY_MS = 20000, STALE_REP_MS = 25000, STALE_WIFI_MS = 5000, STALE_BT_MS = 6000;
constexpr uint32_t STALE_EAR_MS = 10000;   // a camera or a body camera may say nothing for seconds
constexpr uint32_t FEED_EVERY_MS = 400;    // listening: the average of what came in, this often
constexpr uint32_t BT_LIST_S = 3, BT_FOLLOW_S = 1;   // a 3 s listen for the list, then 1 s listens
constexpr uint32_t WIFI_EVERY_MS = 700;  // one channel, one network: a reading about every second
constexpr uint8_t WIFI_MISSES_WIDEN = 3; // not on its channel this many times: look on every channel

struct Target { uint8_t key[4]; char name[24]; };
struct Ap { uint8_t bssid[6]; uint8_t ch; int8_t rssi; char name[28]; bool rnd; };   // a WiFi network or a BT device
enum Mode : uint8_t { ANY = 0, REP, WIFI, BT, MODES };

// The scan-done event: the core reports a scan that ran past 6 s as failed even once its results
// are in, so the event ends a scan and the results are counted directly (as wifidrive.cpp does).
static volatile bool s_wifiDone = false;
static volatile bool s_btDone = false;
static void btDone(BLEScanResults) { s_btDone = true; }

// ---- listening for one transmitter (the WiFi task) ---------------------------------------------------
// What isn't a WiFi network can't be scanned for: every frame it sends is a reading instead.
static portMUX_TYPE s_earMux = portMUX_INITIALIZER_UNLOCKED;
static uint8_t s_earMac[6];
static char s_earSerial[21];
static volatile uint8_t s_earKind = 0;
static Bunch s_earBunch;
static uint8_t s_earCh = 0;
static void earFrame(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT && type != WIFI_PKT_DATA) return;
  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;
  const uint8_t* f = pkt->payload;
  const int len = (int)pkt->rx_ctrl.sig_len;
  if (len < 24) return;
  const int8_t rssi = (int8_t)pkt->rx_ctrl.rssi;
  watch::frame(f, len, rssi, (uint8_t)pkt->rx_ctrl.channel);      // Watch goes on hearing meanwhile
  if (!watchcore::heardFrom(f, len, s_earMac, s_earSerial, s_earKind == watchcore::K_HACKER)) return;
  portENTER_CRITICAL_ISR(&s_earMux);
  s_earBunch.add(rssi);
  s_earCh = (uint8_t)pkt->rx_ctrl.channel;
  portEXIT_CRITICAL_ISR(&s_earMux);
}

static ToneStep s_click[] = {{1200, 12}};
static const Jingle CLICK_J = {"fox-click", s_click, 1, WAVE_SQUARE, false};

class FoxView : public View {
public:
  FoxView() { if (g_node) _gen = g_node->pktGen; }
  ~FoxView() override { leaveMode(); }

  // Opened from the WiFi + BT wardrive's "follow one": straight to that network or device.
  void follow(bool ble, const uint8_t mac[6], uint8_t ch, bool rnd, const char* name) {
    leaveMode();
    _mode = ble ? BT : WIFI;
    enterMode();
    Ap a = {};
    memcpy(a.bssid, mac, 6);
    a.ch = ch; a.rnd = rnd;
    snprintf(a.name, sizeof a.name, "%s %02x%02x", name && name[0] ? name : ble ? "no name" : "hidden network", mac[4], mac[5]);
    _aps.clear();
    _aps.push_back(a);
    _apPick = 0;
    _wAt = 0;
  }

  // Opened from Watch or the Flock hunt.
  void follow(const Quarry& q) {
    leaveMode();
    _q = q;
    _ear = !q.ble && !q.network;
    _mode = q.ble ? BT : WIFI;
    enterMode();
    Ap a = {};
    memcpy(a.bssid, q.mac, 6);
    a.ch = q.ch; a.rnd = q.changes;
    snprintf(a.name, sizeof a.name, "%.22s %02x%02x", q.name[0] ? q.name : "no name", q.mac[4], q.mac[5]);
    _aps.clear();
    _aps.push_back(a);
    _apPick = 0;
    _wAt = 0;
    _re.clear();
  }

  void tick() override {
    const uint32_t now = millis();
    if (_mode == REP) repeaterTick(now); else if (_mode == WIFI) { if (_ear) earTick(now); else wifiTick(now); } else if (_mode == BT) btTick(now); else anyTick();
    if (_m.n != _fedN) {                         // a new reading: where it was taken, for the direction
      _fedN = _m.n;
      // a reading a second at most: the direction needs them spread over a walk, not over a moment
      if (now - _gAt >= 1000 && gps.fresh() && !(gps.fix().lat == 0 && gps.fix().lon == 0)) { _g.add(gps.fix().lat, gps.fix().lon, _m.last, now); _gAt = now; }
    }
    // the Geiger click
    const bool fresh = _m.fresh(now, staleMs());
    if (_sound && fresh) {
      const float s = level(_m.avg);
      if (now - _clickAt >= clickGapMs(s)) {
        _clickAt = now;
        s_click[0].freq = clickHz(s);
        jingle.play(&CLICK_J);
      }
    }
    if (now - _drawn > 200) { _drawn = now; dirty = true; }
  }

  void draw(Canvas& g) override {
    const Theme& t = nav.theme();
    drawHeader(g, "Fox hunt", "m: mode");
    const uint32_t now = millis();
    tooldraw::FoxModel m;
    m.mode = _mode;
    // what we're hunting
    if (_mode == WIFI || _mode == BT) {
      if (_aps.empty()) strlcpy(m.target, _wListing ? (_mode == BT ? "listening for bluetooth..." : "listing wifi networks...")
                                                    : (_mode == BT ? "press: list bluetooth devices" : "press: list wifi networks"), sizeof m.target);
      else {
        const Ap& a = _aps[_apPick];
        if (_mode == BT) strlcpy(m.target, a.name, sizeof m.target);
        else if (a.ch) snprintf(m.target, sizeof m.target, "%s  ch %u", a.name, (unsigned)a.ch);
        else strlcpy(m.target, a.name, sizeof m.target);
        if (_aps.size() > 1) snprintf(m.pos, sizeof m.pos, "%u/%u  </>", (unsigned)_apPick + 1, (unsigned)_aps.size());
      }
    } else if (_mode == REP) {
      if (_targets.empty()) strlcpy(m.target, _scanning ? "looking for repeaters in range..." : "press: look for repeaters", sizeof m.target);
      else {
        strlcpy(m.target, _targets[_pick].name, sizeof m.target);
        snprintf(m.pos, sizeof m.pos, "%u/%u  </>", (unsigned)_pick + 1, (unsigned)_targets.size());
      }
    } else snprintf(m.target, sizeof m.target, "every packet heard  (%lu so far)", (unsigned long)_m.n);
    // the reading
    m.have = _m.have;
    m.fresh = _m.fresh(now, staleMs());
    m.avg = (int)lroundf(_m.avg);
    m.last = (int)lroundf(_m.last);
    m.peak = (int)lroundf(_m.peak);
    m.level = _m.have ? level(_m.avg) : 0;
    m.peakLevel = _m.have && _m.peak > -200 ? level(_m.peak) : 0;
    m.trend = _m.trend > 0 ? 1 : _m.trend < 0 ? -1 : 0;
    m.agoS = (now - _m.at) / 1000;
    strlcpy(m.wait, _mode == REP ? "waiting for an answer" : (_mode == WIFI || _mode == BT) ? (_aps.empty() ? "" : _ear ? "listening for it" : "waiting for a reading")
                                                                                          : "listening, pinging when quiet", sizeof m.wait);
    if (_mode == REP && _probeAt) strlcpy(m.note, "ping out, listening...", sizeof m.note);
    else if (_told[0] && now - _toldAt < 15000) strlcpy(m.note, _told, sizeof m.note);
    else if (_note[0]) { strlcpy(m.note, _note, sizeof m.note); m.noteWarn = _mode != ANY; }
    else if (_says[0]) strlcpy(m.note, _says, sizeof m.note);
    m.sound = _sound;
    tooldraw::drawName = drawUtf8;
    const int slot = tooldraw::fox(g, t, m);
    g.setFont(&fonts::Font2);
    drawDirection(g, t, slot, now);
  }

  void press() override {
    if (_mode == ANY) ping(millis(), true);
    else if (_mode == REP) startScan();
    else if (_mode == WIFI && _ear) { _chase.look(millis()); strlcpy(_note, "listening on every channel", sizeof _note); }
    else if (_mode == WIFI) listNetworks();
    else if (_mode == BT) listBt();
    dirty = true;
  }
  void rotate(int d) override { pickTarget(d); }
  bool roll(int dx, int dy) override { if (dx) pickTarget(dx); return dx != 0; }
  void key(char c) override {
    if (c == 'm' || c == 'M') setMode((Mode)((_mode + 1) % MODES));
    if (c == 's' || c == 'S') _sound = !_sound;
    if (c == 'p' || c == 'P') _m.resetPeak();
    if (c == '<' || c == ',') pickTarget(-1);
    if (c == '>' || c == '.') pickTarget(1);
    dirty = true;
  }
  bool coasts() override { return false; }
  // A finger: tap a mode's tab to switch to it (the same tabs tool_draw.h draws); a tap anywhere
  // else is a press (list networks, look for repeaters). Before, only the m key changed mode.
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap) return false;
    if (e.y >= L::BODY_Y && e.y < L::BODY_Y + 22) {
      const int tw = (L::W - 20) / 4;
      const int i = constrain((e.x - 4) / (tw + 4), 0, (int)MODES - 1);
      if (i != _mode) setMode((Mode)i);
    } else press();
    dirty = true;
    return true;
  }

private:
  void setMode(Mode md) {
    leaveMode();
    _mode = md;
    _q = Quarry(); _ear = false; _re.clear();    // off what Watch sent it to: the plain lists
    clearReadings(); _note[0] = _told[0] = _says[0] = 0; _probeAt = 0;
    _aps.clear(); _apPick = 0;
    if (_mode == ANY && g_node) _gen = g_node->pktGen;
    enterMode();
  }
  Meter _m;
  Gradient _g;                                   // which way is stronger (fox_core.h)
  SmoothBearing _sm;                             // its bearing, steadied
  uint32_t _fedN = 0, _gAt = 0;
  Quarry _q;                                     // what Watch sent it to, if it did
  bool _ear = false, _earOn = false;             // listening for its frames, not scanning
  Chase _chase;                                  // which channel (fox_core.h)
  uint32_t _feedAt = 0, _saysAt = 0;
  Rebind _re;                                    // a tag that changes its address (fox_core.h)
  char _told[48] = "", _says[48] = "";           // "it has a new address"; where a drone says it is
  uint32_t _toldAt = 0;
  Mode _mode = ANY;
  bool _sound = true, _scanning = false;
  // wifi mode
  std::vector<Ap> _aps;
  size_t _apPick = 0;
  bool _wScanning = false, _wListing = false, _wRaised = false;
  uint32_t _wAt = 0, _wStart = 0;
  uint8_t _wMiss = 0;
  wifi_event_id_t _wEvt = 0;

  // "stronger: NE  ahead-right" and a small north-up arrow, or what it needs to say that.
  // "GO AHEAD-RIGHT" with an arrow up your way, or why it can't tell yet (direction_draw.h).
  int drawDirection(Canvas& g, const Theme& t, int y, uint32_t now) {
    return dirdraw::draw(g, t, 8, y, L::W, _g, _sm, gps.fresh(), _m.have, now, gps.heard(), gps.bestSignal());
  }
  void clearReadings() { _m.clear(); _g.clear(); _sm.clear(); _fedN = 0; }
  uint32_t staleMs() const { return _mode == REP ? STALE_REP_MS : _mode == WIFI ? (_ear ? STALE_EAR_MS : STALE_WIFI_MS) : _mode == BT ? STALE_BT_MS : STALE_ANY_MS; }
  float level(float rssi) const { return (_mode == WIFI || _mode == BT) ? strength(rssi, WIFI_LO, WIFI_HI) : strength(rssi); }
  uint32_t _gen = 0, _clickAt = 0, _drawn = 0, _probeAt = 0, _lastProbe = 0;
  std::vector<Target> _targets;
  size_t _pick = 0;
  char _note[48] = "";

  // Any signal: every packet received since the last tick. Listening alone sat on "waiting" for
  // as long as the mesh was quiet (most of the time, out of town), so when nothing has been heard
  // for QUIET_MS it pings by itself: one zero-hop "who's there" that only repeaters in direct
  // range hear and answer once, never repeated on (InwNode::signalCheck, the signal bars' check).
  // Their answers are heard packets like any other. A press pings now.
  static constexpr uint32_t QUIET_MS = 15000, PING_GAP_MS = 15000;
  uint32_t _pingAt = 0;
  void ping(uint32_t now, bool asked) {
    if (!g_node) return;
    if (!asked && _pingAt && now - _pingAt < PING_GAP_MS) return;
    if (asked && _pingAt && now - _pingAt < 2000) return;          // a held button isn't a burst
    _pingAt = now | 1;
    if (g_node->signalCheck()) strlcpy(_note, asked ? "pinged: repeaters in range answer" : "quiet: pinged what's in range", sizeof _note);
    else strlcpy(_note, "couldn't send a ping", sizeof _note);
  }
  void anyTick() {
    if (!g_node) return;
    const uint32_t now = millis();
    if (!_m.have || now - _m.at > QUIET_MS) ping(now, false);
    uint32_t fresh = g_node->pktGen - _gen;
    if (fresh > InwNode::PKT_LOG_MAX) fresh = InwNode::PKT_LOG_MAX;
    for (uint32_t i = 0; i < fresh; i++) {
      const PacketLogEntry& e = g_node->pktLog[(g_node->pktHead + InwNode::PKT_LOG_MAX - fresh + i) % InwNode::PKT_LOG_MAX];
      if (!e.tx && e.rssi) { _m.feed(e.rssi, millis()); _note[0] = 0; }
    }
    _gen = g_node->pktGen;
  }

  bool radioFree() {
    if (wardrive::running()) { strlcpy(_note, "the wardrive is using the pings", sizeof _note); return false; }
    if (field::rangeOn()) { strlcpy(_note, "the range test is using the pings", sizeof _note); return false; }
    return true;
  }

  void startScan() {
    if (!g_node || !radioFree() || _probeAt) return;
    if (!g_node->discover()) { strlcpy(_note, "couldn't send a ping", sizeof _note); return; }
    _note[0] = 0;
    _scanning = true;
    _probeAt = millis() | 1;
    _lastProbe = millis();
  }

  void repeaterTick(uint32_t now) {
    if (!g_node) return;
    if (_probeAt && now - _probeAt >= HARVEST_MS) {
      _probeAt = 0;
      bool answered = false;
      for (uint8_t i = 0; i < g_node->discoveredCount; i++) {
        const DiscoverHit& h = g_node->discovered[i];
        if (_scanning) addTarget(h);
        else if (!_targets.empty() && !memcmp(h.pub, _targets[_pick].key, 4)) { _m.feed(h.rssi, now); answered = true; }
      }
      if (!_scanning && !_targets.empty())
        strlcpy(_note, answered ? "" : "no answer this time - out of range?", sizeof _note);
      if (_scanning) {
        _scanning = false;
        if (_targets.empty()) strlcpy(_note, "nothing answered - try somewhere else", sizeof _note);
      }
    }
    // keep pinging the target
    if (!_targets.empty() && !_probeAt && now - _lastProbe >= PROBE_MS && radioFree()) {
      if (g_node->discover()) { _probeAt = now | 1; _note[0] = 0; }
      _lastProbe = now;
    }
  }

  // ---- wifi: one access point, by its address, on its channel -------------------------------
  // The radio is the firmware's own (netwifi.h): with its WiFi off it's brought up just for this
  // and turned off again after; the wardrive and the flock hunt have it first.
  void wifiEnter() {
    pauseWardrive();
    _wScanning = _wListing = false;
    _wMiss = 0;
    _wAt = 0;
    s_wifiDone = false;
    if (!_wEvt) _wEvt = WiFi.onEvent([](arduino_event_id_t, arduino_event_info_t) { s_wifiDone = true; },
                                     ARDUINO_EVENT_WIFI_SCAN_DONE);
    _wRaised = false;
    if (!wifi::enabled() && !flockhunt::listening() && WiFi.getMode() == WIFI_OFF) {
      WiFi.mode(WIFI_STA);
      WiFi.disconnect(false);
      _wRaised = true;
    }
  }
  void wifiLeave() {
    if (_wScanning) { WiFi.scanDelete(); _wScanning = _wListing = false; }
    if (_wEvt) { WiFi.removeEvent(_wEvt); _wEvt = 0; }
    if (_wRaised && !wifi::enabled() && !wifidrive::running() && !flockhunt::listening()) WiFi.mode(WIFI_OFF);
    _wRaised = false;
    resumeWardrive();
  }
  // The WiFi + BT wardrive pauses while this has the radios, and Watch's listener stops (it is
  // what found the device "walk it down" opens this for); both carry on after.
  bool _pausedWd = false, _stoppedListen = false;
  void pauseWardrive() {
    if (wifidrive::running() && !wifidrive::paused()) { wifidrive::setPaused(true); _pausedWd = true; }
    if (flockhunt::listening()) { flockhunt::listen(false, true); _stoppedListen = true; }
  }
  void resumeWardrive() {
    if (_pausedWd) { wifidrive::setPaused(false); _pausedWd = false; }
    if (_stoppedListen) { flockhunt::listen(true, true); _stoppedListen = false; }
  }
  void enterMode() {
    if (_mode == WIFI) { if (_ear) { pauseWardrive(); _chase.start(_q.ch, millis()); } else wifiEnter(); }
    else if (_mode == BT) btEnter();
  }
  void leaveMode() {
    if (_mode == WIFI) { if (_ear) { earStop(); resumeWardrive(); } else wifiLeave(); }
    else if (_mode == BT) btLeave();
  }

  // ---- wifi: something that isn't a network, by the frames it sends ---------------------------
  // The radio can't be on a network and go round the channels, so the firmware's WiFi has to be off.
  void earStart() {
    memcpy(s_earMac, _q.mac, 6);
    memcpy(s_earSerial, _q.serial, sizeof s_earSerial);
    s_earKind = _q.kind;
    portENTER_CRITICAL(&s_earMux);
    s_earBunch = Bunch();
    portEXIT_CRITICAL(&s_earMux);
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false);
    wifi_promiscuous_filter_t filt = {};
    filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;
    esp_wifi_set_promiscuous_filter(&filt);
    esp_wifi_set_promiscuous_rx_cb(&earFrame);
    if (esp_wifi_set_promiscuous(true) != ESP_OK) {
      esp_wifi_set_promiscuous_rx_cb(nullptr);
      WiFi.mode(WIFI_OFF);
      strlcpy(_note, "the wifi radio won't listen, retrying", sizeof _note);
      return;
    }
    _earOn = true;
    _note[0] = 0;
    esp_wifi_set_channel(_chase.now, WIFI_SECOND_CHAN_NONE);
  }
  void earStop() {
    if (!_earOn) return;
    _earOn = false;
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    if (!wifi::enabled()) WiFi.mode(WIFI_OFF);
  }
  void earTick(uint32_t now) {
    if (wifi::enabled()) {
      if (_earOn) { _earOn = false; esp_wifi_set_promiscuous(false); esp_wifi_set_promiscuous_rx_cb(nullptr); }
      strlcpy(_note, "turn wifi off in settings to follow this", sizeof _note);
      return;
    }
    if (!_earOn) { if (now - _wAt < 1500 && _wAt) return; _wAt = now | 1; earStart(); return; }
    if (now - _feedAt >= FEED_EVERY_MS) {
      _feedAt = now;
      float v = 0;
      portENTER_CRITICAL(&s_earMux);
      const bool got = s_earBunch.take(v);
      const uint8_t ch = s_earCh;
      portEXIT_CRITICAL(&s_earMux);
      if (got) { _m.feed(v, now); _chase.heard(ch, now); _aps[_apPick].ch = ch; _note[0] = 0; }
      else if (_chase.looking(now)) strlcpy(_note, _m.have ? "gone quiet: listening on every channel" : "listening on every channel for it", sizeof _note);
    }
    if (_chase.tick(now)) esp_wifi_set_channel(_chase.now, WIFI_SECOND_CHAN_NONE);
    droneTick(now);
  }
  // A drone tells where it is: its own word, beside the meter.
  void droneTick(uint32_t now) {
    if (_q.kind != watchcore::K_DRONE || now - _saysAt < 1000 || _aps.empty()) return;
    _saysAt = now;
    const String s = watch::droneSays(_aps[_apPick].bssid, _mode == BT);
    if (s.length()) snprintf(_says, sizeof _says, "it says: %.38s", s.c_str()); else _says[0] = 0;
  }

  // ---- bluetooth: one device, by its address ----------------------------------------------------
  // Listens for it (passively: nothing is sent) a second at a time. A device on a random address
  // (most phones) changes it every few minutes, and then can't be followed by it.
  void btEnter() {
    pauseWardrive();
    _wScanning = _wListing = false;
    _wMiss = 0; _wAt = 0;
    s_btDone = false;
    if (!rabbit_ble::up()) { strlcpy(_note, "bluetooth wouldn't start", sizeof _note); return; }
    watch::hearAdverts();
    BLEScan* sc = BLEDevice::getScan();
    sc->setActiveScan(false);
    sc->setInterval(100);
    sc->setWindow(90);                           // listening nearly all the time
  }
  void btLeave() {
    if (_wScanning) { BLEDevice::getScan()->stop(); BLEDevice::getScan()->clearResults(); _wScanning = _wListing = false; }
    resumeWardrive();
  }
  bool btScan(uint32_t secs, uint32_t now) {
    s_btDone = false;
    // A nap with the screen off parks Bluetooth (blePrepareLightSleep) when the phone link is off;
    // bring it back before each listen, or every retry after the screen wakes would fail.
    if (!rabbit_ble::up()) { strlcpy(_note, "bluetooth wouldn't start, retrying", sizeof _note); return false; }
    if (!BLEDevice::getScan()->start(secs, btDone, false)) { strlcpy(_note, "couldn't start a bluetooth listen, retrying", sizeof _note); return false; }
    _wScanning = true;
    _wStart = now;
    return true;
  }
  void listBt() {
    if (_wScanning) return;
    if (btScan(BT_LIST_S, millis())) { _wListing = true; _note[0] = 0; }
  }
  void btTick(uint32_t now) {
    if (_wScanning) {
      if (!s_btDone && now - _wStart < (_wListing ? BT_LIST_S : BT_FOLLOW_S) * 1000 + 3000) return;
      _wScanning = false;
      s_btDone = false;
      BLEScan* sc = BLEDevice::getScan();
      BLEScanResults res = sc->getResults();
      const int n = res.getCount();
      if (_wListing) {
        _wListing = false;
        _aps.clear();
        for (int i = 0; i < n; i++) {
          BLEAdvertisedDevice d = res.getDevice(i);
          const uint8_t* mac = (const uint8_t*)d.getAddress().getNative();
          if (_q.kind && !sameKind(d)) continue;     // hunting a tag: the tags of its kind, not every phone
          bool dup = false;
          for (auto& a : _aps) if (!memcmp(a.bssid, mac, 6)) dup = true;
          if (dup) continue;
          Ap a = {};
          memcpy(a.bssid, mac, 6);
          a.rssi = (int8_t)d.getRSSI();
          a.rnd = d.getAddressType() == BLE_ADDR_TYPE_RANDOM;
          const std::string nm = d.haveName() ? d.getName() : std::string();
          int mfgr = -1;                         // the company id: who made it, as it says itself
          if (d.haveManufacturerData()) {
            const std::string md = d.getManufacturerData();
            if (md.size() >= 2) mfgr = (uint8_t)md[0] | ((uint8_t)md[1] << 8);
          }
          char shown[24];
          btmaker::describe(shown, sizeof shown, nm.c_str(), mfgr, true);
          snprintf(a.name, sizeof a.name, "%.18s %02x%02x", shown, mac[4], mac[5]);
          for (char* p = a.name; *p; p++) if ((uint8_t)*p < 32 || (uint8_t)*p > 126) *p = '?';
          _aps.push_back(a);
        }
        // fixed addresses first (they can be followed), each lot strongest first
        std::sort(_aps.begin(), _aps.end(), [](const Ap& x, const Ap& y) { return x.rnd != y.rnd ? !x.rnd : x.rssi > y.rssi; });
        if (_aps.size() > 30) _aps.resize(30);
        _apPick = 0;
        clearReadings();
        _re.clear(); _told[0] = 0;
        strlcpy(_note, !_aps.empty() ? "" : _q.kind ? "none of its kind heard: press to try again" : "no bluetooth devices heard - press to listen again", sizeof _note);
        _wMiss = 0; _wAt = 0;
      } else if (!_aps.empty()) {
        Ap& t = _aps[_apPick];
        bool got = false;
        uint8_t like[Rebind::KNOWN][6];
        int nLike = 0;
        for (int i = 0; i < n; i++) {
          BLEAdvertisedDevice d = res.getDevice(i);
          if (!memcmp(d.getAddress().getNative(), t.bssid, 6)) { _m.feed(d.getRSSI(), now); got = true; }
          else if (_q.changes && nLike < Rebind::KNOWN && sameKind(d)) memcpy(like[nLike++], d.getAddress().getNative(), 6);
        }
        const Rebind::Say say = _q.changes ? _re.listen(got, like, nLike) : Rebind::HEARD;
        if (say == Rebind::MOVED) {
          // gone quiet, and the one new one of its kind: it has changed its address
          memcpy(t.bssid, _re.cand, 6);
          snprintf(t.name, sizeof t.name, "%.22s %02x%02x", _q.name[0] ? _q.name : "no name", t.bssid[4], t.bssid[5]);
          _re.clear();
          _wMiss = 0; _note[0] = 0;
          strlcpy(_told, "new address: likely the same one", sizeof _told);
          _toldAt = now;
        } else if (say == Rebind::MANY) strlcpy(_note, "lost it among others: press to list them", sizeof _note);
        else if (got) { _wMiss = 0; _note[0] = 0; }
        else if (_wMiss < 250 && ++_wMiss >= 3)
          strlcpy(_note, t.rnd ? "not heard - a random address may have changed" : "not heard lately - out of range?", sizeof _note);
      }
      sc->clearResults();
      return;
    }
    if (_aps.empty()) return;
    btScan(BT_FOLLOW_S, now);
    droneTick(now);
  }
  // Is this the kind of thing being hunted: the same kind, the same maker?
  bool sameKind(BLEAdvertisedDevice& d) {
    const std::string nm = d.haveName() ? d.getName() : std::string();
    const watchcore::Match m = watchcore::ble((const uint8_t*)d.getAddress().getNative(), d.getAddressType() == BLE_ADDR_TYPE_PUBLIC, nm.c_str(), d.getPayload(), d.getPayloadLength());
    return m.hit() && m.kind == _q.kind && (!_q.label || !m.label || !strcmp(_q.label, m.label));
  }
  bool wifiScan(uint8_t ch, const uint8_t* bssid, uint32_t now) {
    if (WiFi.getMode() == WIFI_OFF) { WiFi.mode(WIFI_STA); WiFi.disconnect(false); _wRaised = !wifi::enabled(); }
    s_wifiDone = false;
    if (WiFi.scanNetworks(true, true, false, bssid ? 110 : 120, ch, nullptr, bssid) != WIFI_SCAN_RUNNING) {
      strlcpy(_note, wifi::enabled() && !wifi::connected() ? "radio busy joining a network, retrying" : "couldn't start a scan, retrying",
              sizeof _note);
      return false;
    }
    _wScanning = true;
    _wStart = now;
    return true;
  }
  void listNetworks() {
    if (_wScanning) return;                     // one at a time: the list comes after this one
    if (wifiScan(0, nullptr, millis())) { _wListing = true; _note[0] = 0; }
  }
  void wifiTick(uint32_t now) {
    if (_wScanning) {
      if (!s_wifiDone && now - _wStart < (_wListing ? 20000u : 4000u)) return;
      _wScanning = false;
      s_wifiDone = false;
      WiFi.scanComplete();                     // lets the core clear its "scanning" flag
      int16_t n = 0;
      while (n < 100 && WiFi.getScanInfoByIndex(n)) n++;
      if (_wListing) {
        _wListing = false;
        uint8_t keep[6] = {0};
        const bool had = !_aps.empty();
        if (had) memcpy(keep, _aps[_apPick].bssid, 6);
        _aps.clear();
        for (int16_t i = 0; i < n; i++) {
          const uint8_t* b = WiFi.BSSID(i);
          if (!b) continue;
          bool dup = false;
          for (auto& a : _aps) if (!memcmp(a.bssid, b, 6)) dup = true;
          if (dup) continue;
          Ap a;
          memcpy(a.bssid, b, 6);
          a.ch = (uint8_t)WiFi.channel(i);
          a.rssi = (int8_t)WiFi.RSSI(i);
          const String ss = WiFi.SSID(i);
          snprintf(a.name, sizeof a.name, "%.18s %02x%02x", ss.length() ? ss.c_str() : "(hidden)", b[4], b[5]);
          for (char* p = a.name; *p; p++) if ((uint8_t)*p < 32 || (uint8_t)*p > 126) *p = '?';
          _aps.push_back(a);
        }
        std::sort(_aps.begin(), _aps.end(), [](const Ap& x, const Ap& y) { return x.rssi > y.rssi; });
        if (_aps.size() > 30) _aps.resize(30);
        _apPick = 0;
        for (size_t i = 0; had && i < _aps.size(); i++) if (!memcmp(_aps[i].bssid, keep, 6)) _apPick = i;
        if (!had || memcmp(_aps.empty() ? keep : _aps[_apPick].bssid, keep, 6)) clearReadings();
        strlcpy(_note, _aps.empty() ? "no wifi networks heard - press to look again" : "", sizeof _note);
        _wMiss = 0;
        _wAt = 0;
      } else if (!_aps.empty()) {
        Ap& t = _aps[_apPick];
        bool got = false;
        for (int16_t i = 0; i < n; i++) {
          const uint8_t* b = WiFi.BSSID(i);
          if (!b || memcmp(b, t.bssid, 6)) continue;
          _m.feed(WiFi.RSSI(i), now);
          t.ch = (uint8_t)WiFi.channel(i);       // it may have moved channel
          got = true;
          break;
        }
        if (got) { _wMiss = 0; _note[0] = 0; }
        else if (_wMiss < 250) { _wMiss++; strlcpy(_note, "not heard this time - out of range?", sizeof _note); }
      }
      WiFi.scanDelete();
      return;
    }
    if (_aps.empty() || now - _wAt < WIFI_EVERY_MS) return;
    _wAt = now;
    const Ap& t = _aps[_apPick];
    wifiScan(_wMiss >= WIFI_MISSES_WIDEN ? 0 : t.ch, t.bssid, now);   // lost on its channel: every channel
  }

  void addTarget(const DiscoverHit& h) {
    for (auto& t : _targets) if (!memcmp(t.key, h.pub, 4)) return;
    Target t;
    memcpy(t.key, h.pub, 4);
    ContactInfo* c = g_node->contact(h.pub);
    if (c) strlcpy(t.name, c->name, sizeof t.name);
    else snprintf(t.name, sizeof t.name, "%02x%02x%02x%02x", h.pub[0], h.pub[1], h.pub[2], h.pub[3]);
    for (char* p = t.name; *p; p++) if ((uint8_t)*p < 32 || (uint8_t)*p > 126) *p = '?';
    _targets.push_back(t);
  }

  void pickTarget(int d) {
    if (_mode == WIFI || _mode == BT) {
      if (_aps.empty()) return;
      _apPick = (_apPick + _aps.size() + (d > 0 ? 1 : -1)) % _aps.size();
      clearReadings();
      _wMiss = 0;
      _wAt = 0;                            // read the new one straight away
      _note[0] = 0;
      dirty = true;
      return;
    }
    if (_mode != REP || _targets.empty()) return;
    _pick = (_pick + _targets.size() + (d > 0 ? 1 : -1)) % _targets.size();
    clearReadings();
    _lastProbe = 0;                       // ping the new one straight away
    dirty = true;
  }
};

void open() { nav.push(new FoxView()); }

void follow(bool ble, const uint8_t mac[6], uint8_t ch, bool randomAddr, const char* name) {
  auto* v = new FoxView();
  v->follow(ble, mac, ch, randomAddr, name);
  nav.push(v);
}
void follow(const Quarry& q) {
  auto* v = new FoxView();
  v->follow(q);
  nav.push(v);
}

}  // namespace fox
