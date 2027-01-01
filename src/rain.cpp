// RabbitMesh "Mesh rain" on the T-Deck and ThinkNode M9 (see rain.h).
#include "rain.h"
#include <esp_heap_caps.h>
#include "app.h"
#include "backlight.h"
#include "burrow_draw.h"
#include "node.h"
#include "ui.h"

#if RM_SYSTEM_UI
namespace rain {
using raincore::DROPS;

// Packets heard in the last hour, a minute at a time.
static uint16_t s_minute[60];
static uint32_t s_gen = 0, s_minuteAt = 0;
static uint8_t s_m = 0;
static bool s_counting = false;
void tick() {
  if (!g_node) return;
  const uint32_t now = millis();
  if (!s_counting) { s_counting = true; s_gen = g_node->pktGen; s_minuteAt = now; }
  while (now - s_minuteAt >= 60000) { s_minuteAt += 60000; s_m = (s_m + 1) % 60; s_minute[s_m] = 0; }
  uint32_t fresh = g_node->pktGen - s_gen;
  s_gen = g_node->pktGen;
  if (fresh > InwNode::PKT_LOG_MAX) fresh = InwNode::PKT_LOG_MAX;
  for (uint32_t i = 1; i <= fresh; i++) if (!g_node->pktLog[(g_node->pktHead + InwNode::PKT_LOG_MAX - i) % InwNode::PKT_LOG_MAX].tx && s_minute[s_m] < 0xFFFF) s_minute[s_m]++;
}
static unsigned hour() { unsigned n = 0; for (uint16_t m : s_minute) n += m; return n; }

class RainView;
static RainView* s_view = nullptr;

class RainView : public View {
public:
  RainView() {
    _r.seed(esp_random());
    _gen = g_node ? g_node->pktGen - min<uint32_t>(g_node->pktCount, 24) : 0;      // open on who was heard just now
    _opening = g_node ? g_node->pktGen : 0;
    _px = (uint16_t*)heap_caps_malloc(320 * 240 * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    _last = millis();
    s_view = this;
  }
  ~RainView() override { if (s_view == this) s_view = nullptr; if (_px) heap_caps_free(_px); }
  bool wantsAllKeys() override { return true; }
  bool coasts() override { return false; }
  void resume() override { _last = millis(); dirty = true; }

  void tick() override {
    const uint32_t now = millis();
    uint32_t el = now - _last;
    if (el < 33) return;
    _last = now;
    if (dimmer.asleep()) return;
    if (el > 100) el = 100;
    _v.ms += el;
    _v.perk = max(0, _v.perk - (int)el);
    listen(now);
    _r.tick(el, now, _v.picked >= 0);
    if (_v.picked >= 0 && !_r.visible(_v.picked) && !_v.card) _v.picked = -1;
    if (_v.says[0] && (int32_t)(now - _saysUntil) >= 0) _v.says[0] = 0;
    _v.sleepy = !_v.perk && (!g_node || !g_node->heardAt || now - g_node->heardAt > 5UL * 60UL * 1000UL);
    dirty = true;
  }
  void draw(Canvas& g) override {
    const Theme& t = nav.theme();
    if (_px && _scene != t.scene) { _scene = t.scene; rmface::backdrop(g, t, _px, 2); }
    const unsigned n = hour();
    snprintf(_v.right, sizeof _v.right, "%u packet%s / hour", n, n == 1 ? "" : "s");
    if (!(g_node && app::radioOk())) strlcpy(_v.right, "Radio is off", sizeof _v.right);
    burrow::ui::rain(g, t, _r, _v, _px);
  }
  void message(const char* who) {
    _r.hear(who, 0, 0, nullptr, millis(), true);
    _v.perk = 1600;
    say("That one's for you!");
  }

  // Arrows go from name to name, left to right; the center says who it is.
  void rotate(int d) override {
    _v.card = false;
    int i = _v.picked;
    for (int k = 0; k < DROPS; k++) {
      i = i < 0 ? (d > 0 ? 0 : DROPS - 1) : (i + (d > 0 ? 1 : DROPS - 1)) % DROPS;
      if (_r.visible(i)) { _v.picked = i; break; }
    }
    dirty = true;
  }
  bool roll(int dx, int dy) override { rotate(dx ? dx : dy); return true; }
  void press() override { if (_v.card) close(); else if (_v.picked >= 0) show(_v.picked); else rotate(1); }
  void key(char c) override { if (c == '\n' || c == '\r' || c == ' ') press(); }
  bool backspace() override { if (!_v.card) return false; close(); return true; }
  bool touch(const TouchEvent& e) override {
    if (e.type != TouchEvent::Tap) return true;
    if (_v.card) { close(); return true; }
    int best = -1, near = 26;
    for (int i = 0; i < DROPS; i++) {
      if (!_r.visible(i)) continue;
      const int y = (int)_r.drop[i].y, end = y + _r.drop[i].len * raincore::STEP;
      if (e.y < y - 14 || e.y > end + 14) continue;
      const int d = abs(e.x - (burrow::ui::COLUMN[i] + 2));
      if (d < near) { near = d; best = i; }
    }
    if (best >= 0) show(best);
    return true;
  }

private:
  raincore::Rain _r;
  burrow::ui::RainShow _v;
  uint16_t* _px = nullptr;
  int _scene = -1;
  uint32_t _last = 0, _gen = 0, _opening = 0, _saysUntil = 0, _saidAt = 0;

  void say(const char* s) { strlcpy(_v.says, s, sizeof _v.says); _saysUntil = millis() + 3200; _saidAt = millis(); }
  void close() { _v.card = false; _v.picked = -1; dirty = true; }
  void show(int i) {
    const raincore::Node& n = _r.node[_r.drop[i].node];
    _v.picked = i;
    _v.card = true;
    char nm[40];
    sanitize(n.name, nm, sizeof nm);
    strlcpy(_v.name, nm, sizeof _v.name);
    const uint32_t s = (millis() - n.at) / 1000;
    char ago[20];
    if (s < 20) strlcpy(ago, "heard now", sizeof ago);
    else if (s < 90) snprintf(ago, sizeof ago, "%lu s ago", (unsigned long)s);
    else snprintf(ago, sizeof ago, "%lu min ago", (unsigned long)(s / 60));
    if (n.rssi) snprintf(_v.line1, sizeof _v.line1, "%s   %d dBm", ago, n.rssi); else strlcpy(_v.line1, ago, sizeof _v.line1);
    if (!n.rssi) strlcpy(_v.line2, "sent you a message", sizeof _v.line2);
    else if (!n.hops) strlcpy(_v.line2, "straight to you", sizeof _v.line2);
    else {
      char via[32];
      sanitize(n.via, via, sizeof via);
      if (via[0]) snprintf(_v.line2, sizeof _v.line2, "%u hop%s via %s", n.hops, n.hops == 1 ? "" : "s", via);
      else snprintf(_v.line2, sizeof _v.line2, "%u hop%s away", n.hops, n.hops == 1 ? "" : "s");
    }
    dirty = true;
  }
  // The one contact whose key starts this way. Two of them: it can't be told which, so none.
  // With a single byte that is common on a big mesh; a name is only shown when it's sure.
  static bool nameOf(const uint8_t* pre, uint8_t n, bool relay, char* out, size_t cap) {
    out[0] = 0;
    if (!n) return false;
    int found = 0;
    ContactsIterator it = g_node->startContactsIterator();
    ContactInfo c;
    while (it.hasNext(g_node, c)) {
      if (memcmp(c.id.pub_key, pre, n)) continue;
      if (relay && c.type != ADV_TYPE_REPEATER && c.type != ADV_TYPE_ROOM) continue;
      if (++found > 1) { out[0] = 0; return false; }
      strlcpy(out, c.name, cap);
    }
    return found == 1 && out[0];
  }
  // Two packets a pass at most: each looks through the whole contact list.
  void listen(uint32_t now) {
    if (!g_node) return;
    if (g_node->pktGen - _gen > InwNode::PKT_LOG_MAX) _gen = g_node->pktGen - InwNode::PKT_LOG_MAX;
    for (int k = 0; k < 2 && _gen != g_node->pktGen; k++) {
      const uint32_t back = g_node->pktGen - _gen;
      const PacketLogEntry& e = g_node->pktLog[(g_node->pktHead + InwNode::PKT_LOG_MAX - back) % InwNode::PKT_LOG_MAX];
      const bool old = (int32_t)(_gen - _opening) < 0;           // heard before the page opened
      _gen++;
      if (e.tx) continue;
      char who[32], via[32];
      const bool relay = nameOf(e.via, e.viaLen, true, via, sizeof via);
      const bool sure = nameOf(e.src, e.srcLen, false, who, sizeof who);
      if (!old) _v.perk = max(_v.perk, 500);
      bool fresh = false;
      if (sure) fresh = _r.hear(who, e.rssi, e.hops, via, e.at);
      if (relay) fresh |= _r.hear(via, e.rssi, 0, nullptr, e.at);   // the repeater is who the radio heard
      if (fresh && !old && now - _saidAt > 20000) {
        static const char* const L[] = {"Fresh carrot on the wire.", "New ears on the mesh!", "Somebody new hopped in.", "Ooh. Who's that?"};
        say(L[esp_random() % 4]);
      }
    }
  }
};

void open() { nav.push(new RainView()); }
void onMessage(const char* sender) { if (s_view) s_view->message(sender); }

}  // namespace rain
#else
namespace rain { void open() {} void tick() {} void onMessage(const char*) {} }
#endif
