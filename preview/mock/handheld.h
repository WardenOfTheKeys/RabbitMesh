// Stands in for the hardware and the rest of the firmware when a screen's real code is run on a
// computer (play_burrow.cpp, play_meshtools.cpp). Included once, after the real headers.
#pragma once
using Canvas = LGFX;
static uint32_t nowMs = 1000;
uint32_t millis() { return nowMs; }
static uint32_t rng = 12345;
uint32_t esp_random() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
#include "view.inc"
#include "emoji_data.h"
#include "rich.inc"
// The device draws these in its other font; here the letters come from the pixel font, the emoji are the real ones.
int drawUtf8(lgfx::LovyanGFX& g, const char* s, int x, int y, int w) {
  char b[260]; sanitize(s, b, sizeof b);
  const int end = x + (w ? w : 320);
  for (const char* c = b; *c; c++) {
    if (isMarker(*c) && c[1]) { if (x + EMOJI_W > end) break; blitEmoji(g, markerGlyph(c), x, y); x += EMOJI_W; c++; continue; }
    const char one[2] = {*c, 0}; const int a = rmtools::advance(rmtools::Head, *c);
    if (x + a > end) break;
    rmtools::type((Canvas&)g, x, y + 3, a + 2, rmtools::Head, one, g.fg, g.fg); x += a;
  }
  return x;
}

// ---- the hardware and the rest of the firmware, stood in for ------------------------------------
struct Row { std::string label; std::function<void()> press; std::function<String()> value; std::function<bool()> on; std::function<void(int)> step; };
class MenuView : public View {
public:
  explicit MenuView(const String& t) : title(t) {}
  String title; std::vector<Row> rows; std::function<void(MenuView&)> rebuild;
  void add(const String& l, std::function<void()> f, std::function<String()> v = nullptr, std::function<bool()> o = nullptr, std::function<void(int)> s = nullptr) { rows.push_back({l, f, v, o, s}); }
  void header(const String& l) { add(l, nullptr); }
  void action(const String& l, std::function<void()> f) { add(l, f); }
  void submenu(const String& l, std::function<void()> f, std::function<String()> v = nullptr) { add(l, f, v); }
  void value(const String& l, std::function<String()> v, std::function<void()> f = nullptr) { add(l, f, v); }
  void toggle(const String& l, std::function<bool()> o, std::function<void()> f) { add(l, f, nullptr, o); }
  void adjust(const String& l, std::function<String()> v, std::function<void(int)> s) { add(l, nullptr, v, nullptr, s); }
  void info(const String& l, std::function<String()> v) { add(l, nullptr, v); }
  void draw(Canvas&) override {}
  void resume() override { if (rebuild) { rows.clear(); rebuild(*this); } for (auto& r : rows) { if (r.value) r.value(); if (r.on) r.on(); } }
  bool everyday() override { return true; }
  Row& row(const char* l) { for (auto& r : rows) if (r.label.find(l) != std::string::npos) return r; printf("no row '%s' in '%s'\n", l, title.c_str()); abort(); }
};
struct Nav {
  Theme t; std::vector<View*> stack, grave; std::string toasted;
  const Theme& theme() { return t; }
  View* top() { return stack.empty() ? nullptr : stack.back(); }
  void push(View* v) { if (stack.size() >= 12) { delete v; return; } stack.push_back(v); }
  void pop() { if (stack.size() <= 1) return; grave.push_back(stack.back()); stack.pop_back(); top()->resume(); }   // as the real one: deleted at the next tick
  void toast(const char* s, uint32_t = 0) { toasted = s; }
  std::string bannered; void banner(const char* t, const char* s, uint32_t = 0, std::function<void()> = nullptr, uint8_t = 0) { bannered = std::string(t) + ": " + s; }
  bool everyday() { for (auto* v : stack) if (!v->everyday()) return false; return true; }
  void popTo(View* v) { while (stack.size() > 1 && top() != v) pop(); }
  void waitPresented() {}
  void invalidate() {}
  void dismissBanner() {} void dismissToast() {}
  void tick() { for (auto* v : grave) delete v; grave.clear(); if (top()) top()->tick(); }
} nav;
static std::function<void(const String&)> asked; static std::string askedFor; static bool askedEmoji = false;
static std::function<void()> yesFn;
void confirm(const String&, const String&, std::function<void()> y, std::function<void()> = nullptr) { yesFn = y; }
void prompt(const String& t, const String&, const String&, size_t, std::function<void(const String&)> d, bool = false, bool emoji = false) { askedFor = t; asked = d; askedEmoji = emoji; }
void drawScrollbar(Canvas& g, int total, int first, int visible, int y0, int h) { if (total > visible) g.fillRect(316, y0 + h * first / total, 3, h * visible / total, nav.t.dim); }
struct { bool dark = false; uint32_t idleFor = 60000; uint32_t idleMs() { return idleFor; } int woke = 0, noted = 0; bool asleep() { return dark; } void wake() { dark = false; woke++; } void note() { noted++; } } dimmer;
struct {
  const Jingle* now = nullptr; uint32_t until = 0; int played = 0, vol = 60; std::string name;
  void begin(const Jingle* j) { now = j; until = nowMs + 60; for (int i = 0; i < j->count; i++) until += j->steps[i].ms; played++; name = j->name; }
  bool playing() { if (now && nowMs >= until) now = nullptr; return now; }
  void play(const Jingle* j) { if (!playing() && vol) begin(j); }
  void playSmall(const Jingle* j) { play(j); }
  void playNow(const Jingle* j) { if (vol) begin(j); }
  void stop(const Jingle* j) { if (now == j) now = nullptr; }
  bool isPlaying(const Jingle* j) { return playing() && now == j; }
  void setVolume(int v) { vol = v; }
} jingle;
struct { void buzz(int = 0) {} } haptic;
struct { bool sound = true, vibrate = true; int volume = 60; } ui_settings;
enum { LOG_INFO, LOG_WARN };
struct LogStore { void add(int, const char*, ...) {} } logs;
enum { MALLOC_CAP_SPIRAM = 1, MALLOC_CAP_8BIT = 2 };
static bool noMemory = false;
void* heap_caps_malloc(size_t n, int) { return noMemory ? nullptr : malloc(n); }
void* heap_caps_calloc(size_t a, size_t b, int) { return calloc(a, b); }
void heap_caps_free(void* p) { free(p); }
static std::map<std::string, std::string> nvs; static bool nvsFull = false;
struct Preferences {
  std::string ns; bool ro = false;
  bool begin(const char* n, bool r) { assert(strlen(n) <= 15); ns = std::string(n) + "/"; ro = r; return true; }
  void end() {}
  std::string k(const char* s) { assert(strlen(s) <= 15); return ns + s; }
  bool isKey(const char* s) { return nvs.count(k(s)); }
  size_t putBytes(const char* s, const void* d, size_t n) { assert(!ro); if (nvsFull) return 0; nvs[k(s)] = std::string((const char*)d, n); return n; }
  size_t getBytesLength(const char* s) { return isKey(s) ? nvs[k(s)].size() : 0; }
  size_t getBytes(const char* s, void* d, size_t n) { if (!isKey(s)) return 0; auto& v = nvs[k(s)]; if (v.size() > n) return 0; memcpy(d, v.data(), v.size()); return v.size(); }
  template <class T> T get(const char* s, T d) { if (isKey(s)) memcpy(&d, nvs[k(s)].data(), sizeof d); return d; }
  uint32_t getULong(const char* s, uint32_t d) { return get(s, d); } bool getBool(const char* s, bool d) { return get(s, d); } uint8_t getUChar(const char* s, uint8_t d) { return get(s, d); }
  void putULong(const char* s, uint32_t v) { putBytes(s, &v, sizeof v); } void putBool(const char* s, bool v) { putBytes(s, &v, sizeof v); } void putUChar(const char* s, uint8_t v) { putBytes(s, &v, 1); }
  String getString(const char* s, const char* d) { return isKey(s) ? String(nvs[k(s)]) : String(d); } void putString(const char* s, const char* v) { putBytes(s, v, strlen(v)); }
  void remove(const char* s) { nvs.erase(k(s)); }
  void clear() { for (auto i = nvs.begin(); i != nvs.end();) i = i->first.rfind(ns, 0) == 0 ? nvs.erase(i) : std::next(i); }
};
struct nvs_entry_info_t { char key[16]; }; enum { NVS_TYPE_U8 };
struct NvsIt { std::vector<std::string> keys; size_t i; }; using nvs_iterator_t = NvsIt*;
nvs_iterator_t nvs_entry_find(const char*, const char* ns, int) { auto* it = new NvsIt{{}, 0}; const std::string p = std::string(ns) + "/"; for (auto& e : nvs) if (e.first.rfind(p, 0) == 0) it->keys.push_back(e.first.substr(p.size())); if (it->keys.empty()) { delete it; return nullptr; } return it; }
nvs_iterator_t nvs_entry_next(nvs_iterator_t it) { if (++it->i >= it->keys.size()) { delete it; return nullptr; } return it; }
void nvs_entry_info(nvs_iterator_t it, nvs_entry_info_t* o) { strlcpy(o->key, it->keys[it->i].c_str(), 16); }

// The mesh.
enum { ADV_TYPE_CHAT = 1, ADV_TYPE_REPEATER, ADV_TYPE_ROOM, HF_OUT = 1, ST_RECV = 0, ST_SENDING, ST_SENT, ST_DELIVERED, ST_FAILED, ST_WAITING };
struct ContactInfo { struct { uint8_t pub_key[32]; } id; char name[32]; uint8_t type; uint32_t lastmod = 0; int32_t gps_lat = 0, gps_lon = 0; };
struct ChannelDetails { struct { uint8_t secret[32]; } channel; char name[32]; };
struct PacketLogEntry { uint32_t at; uint8_t payloadType, routeType, hops, len; int8_t snr4; int16_t rssi; bool tx; uint8_t src[4], srcLen, via[3], viaLen; uint32_t sum; };
struct DiscoverHit { uint8_t pub[32]; uint8_t type; int8_t theirSnr4, ourSnr4; int16_t rssi; uint32_t at; };
struct NodePrefs { float freq = 910.525f, bw = 62.5f; int sf = 7, cr = 5; int8_t tx_power_dbm = 22; };
struct ContactsIterator;
struct InwNode {
  static constexpr int PKT_LOG_MAX = 48;
  PacketLogEntry pktLog[PKT_LOG_MAX]; uint8_t pktHead = 0, pktCount = 0; uint32_t pktGen = 0, heardAt = 0;
  NodePrefs pr; NodePrefs& prefs() { return pr; }
  DiscoverHit discovered[24]; uint8_t discoveredCount = 0; uint32_t discoverStarted = 0; int asks = 0; bool canAsk = true;
  bool working = false, awaits = false; bool radioWorkPending() { return working; } bool expecting(uint32_t) { return awaits; }
  bool discover() { if (!canAsk) return false; discoveredCount = 0; discoverStarted = nowMs; asks++; return true; }
  std::vector<ContactInfo> people; std::vector<std::string> sent;
  ContactInfo* contact(const uint8_t* p) { for (auto& c : people) if (!memcmp(c.id.pub_key, p, 32)) return &c; return nullptr; }
  bool getChannel(int i, ChannelDetails& d) { memset(&d, 0, sizeof d); return i == 0; }
  const char* name() { return "Me"; }
  bool sendDM(const uint8_t*, const char* t, uint32_t) { sent.push_back(t); return true; }
  void sendChannel(int, const char* t, uint32_t) { sent.push_back(t); }
  ContactsIterator startContactsIterator();
  void hear(uint8_t who, uint8_t srcLen, uint8_t via, int rssi, int hops) {
    PacketLogEntry e = {}; e.at = nowMs; e.rssi = (int16_t)rssi; e.hops = (uint8_t)hops;
    e.srcLen = srcLen; for (int i = 0; i < srcLen; i++) e.src[i] = i ? 0x11 : who;
    if (via) { e.viaLen = 1; e.via[0] = via; }
    pktLog[pktHead] = e; pktHead = (pktHead + 1) % PKT_LOG_MAX; if (pktCount < PKT_LOG_MAX) pktCount++; pktGen++; heardAt = nowMs | 1;
  }
};
struct ContactsIterator { size_t i = 0; bool hasNext(InwNode* n, ContactInfo& c) { if (i >= n->people.size()) return false; c = n->people[i++]; return true; } };
ContactsIterator InwNode::startContactsIterator() { return {}; }
static InwNode node; InwNode* g_node = &node;
struct ConvKey { uint8_t type = 0; uint8_t id[6] = {0}; bool operator==(const ConvKey& o) const { return type == o.type && !memcmp(id, o.id, 6); } bool valid() const { return type; }
  static ConvKey contact(const uint8_t* p) { ConvKey k; k.type = 1; memcpy(k.id, p, 6); return k; } static ConvKey channel(const uint8_t* p) { ConvKey k; k.type = 2; memcpy(k.id, p, 6); return k; } };
struct HistMsg { uint32_t id; uint8_t status; };
struct History { std::vector<std::string> added; std::vector<HistMsg> all; HistMsg* find(uint32_t id) { for (auto& m : all) if (m.id == id) return &m; return nullptr; }
  uint32_t add(const ConvKey&, int, int st, const char*, const char* t, uint32_t) { added.push_back(t); all.push_back({(uint32_t)all.size() + 1, (uint8_t)st}); return all.back().id; } } history;
static std::function<void(const uint8_t*)> picked;
namespace app { uint32_t now() { return 1700000000; } bool radio = true; bool radioOk() { return radio; } int alerts = 0; std::string alerted; bool alertDirect = false; std::function<void()> alertOpens;
  void alertMeshtastic(const char* w, const char* t, bool d, std::function<void()> o) { alerts++; alerted = std::string(w) + ": " + t; alertDirect = d; alertOpens = o; } void applySound() { jingle.setVolume(ui_settings.volume); } void pickContact(const char*, std::function<void(const uint8_t*)> d) { picked = d; }
  int opened = 0; void openContactDetail(const uint8_t*) { opened++; } void openThreadForContact(const uint8_t*) { opened++; }
  bool placed = true; bool myPosition(double& a, double& b) { a = 47.0; b = -122.0; return placed; }
  double distanceKm(double a, double b, double c, double d) { return hypot(a - c, (b - d) * .68) * 111; } const char* fmtDistance(double km) { static char s[16]; snprintf(s, sizeof s, "%.1f mi", km * .62); return s; } }
static std::function<void(int)> toChannel; static std::function<void(const uint8_t*)> toPerson;
namespace sendto { void choose(std::function<void(int)> c, std::function<void(const uint8_t*)> p) { toChannel = c; toPerson = p; } }
static int xpGiven = 0;
namespace warren { int addPlayXp(uint32_t n) { xpGiven += n; return (int)n; } }
namespace bricks { void open() {} unsigned long best() { return 4210; } }
// The SD card: one folder of text files.
static std::map<std::string, std::string> card; static bool cardIn = true;
bool sdMount() { return cardIn; }
void sdWriteFailed(const char*) {}
enum { FILE_READ_, FILE_WRITE };
struct File {
  std::string path; size_t at = 0; int dir = -1; bool ok = false;
  operator bool() const { return ok; }
  bool isDirectory() { return dir >= 0; } const char* name() { return path.c_str(); } void close() {}
  File openNextFile() { int i = 0; for (auto& f : card) if (i++ == dir) { dir++; File o; o.path = f.first; o.ok = true; return o; } return File(); }
  bool available() { return at < card[path].size(); }
  size_t readBytesUntil(char e, char* b, size_t n) { auto& s = card[path]; size_t k = 0; while (at < s.size() && k < n) { const char c = s[at++]; if (c == e) break; b[k++] = c; } return k; }
  void println(const char* s) { card[path] += std::string(s) + "\n"; }
};
struct { bool exists(const char*) { return true; } void mkdir(const char*) {}
  File open(const String& p, int w = 0) { File f; f.path = p; if (p == "/rabbit/ringtones") { f.dir = 0; f.ok = true; } else if (w) { card[p] = ""; f.ok = true; } else f.ok = card.count(p); return f; } } SD;
