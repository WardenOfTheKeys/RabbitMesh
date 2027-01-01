// Stand-ins for the radio, GPS, clock, card and screen, so the real watch.cpp, spots.cpp and fox.cpp
// run on a computer (test/finds_test.cpp). Nothing here decides anything: it hands over what a test
// puts in and keeps what comes out.
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <functional>
#include <map>
#include <string>
#include <vector>
using std::max; using std::min;
template <class T> T constrain(T x, T a, T b) { return x < a ? a : x > b ? b : x; }
inline uint32_t g_ms = 1000;
inline uint32_t millis() { return g_ms; }
inline size_t strlcpy(char* d, const char* s, size_t n) { const size_t l = strlen(s); if (n) { const size_t k = l < n - 1 ? l : n - 1; memcpy(d, s, k); d[k] = 0; } return l; }
struct String : std::string {
  String() {}
  String(const char* s) : std::string(s ? s : "") {}
  String(const std::string& s) : std::string(s) {}
  String(char c) : std::string(1, c) {}
  String(int v) : std::string(std::to_string(v)) {}
  String(unsigned v) : std::string(std::to_string(v)) {}
  String(long v) : std::string(std::to_string(v)) {}
  String(unsigned long v) : std::string(std::to_string(v)) {}
  String(double v, int d = 2) { char b[40]; snprintf(b, sizeof b, "%.*f", d, v); assign(b); }
};
inline String operator+(const String& a, const String& b) { return String(std::string(a) + std::string(b)); }
inline String operator+(const String& a, const char* b) { return String(std::string(a) + b); }
inline String operator+(const char* a, const String& b) { return String(a + std::string(b)); }
inline String operator+(const String& a, int b) { return a + String(b); }
inline String operator+(const String& a, unsigned b) { return a + String(b); }
inline String operator+(const String& a, unsigned long b) { return a + String(b); }

#define portMUX_INITIALIZER_UNLOCKED 0
typedef int portMUX_TYPE;
#define portENTER_CRITICAL(m) (void)(m)
#define portEXIT_CRITICAL(m) (void)(m)
#define portENTER_CRITICAL_ISR(m) (void)(m)
#define portEXIT_CRITICAL_ISR(m) (void)(m)
#define MALLOC_CAP_SPIRAM 0
#define MALLOC_CAP_8BIT 0
inline void* heap_caps_malloc(size_t n, int) { return malloc(n); }
inline void* heap_caps_calloc(size_t n, size_t s, int) { return calloc(n, s); }

// ---- the card
inline bool g_card = true;
inline std::map<std::string, std::string> g_files;
enum { FILE_READ, FILE_WRITE, FILE_APPEND };
struct File {
  std::string* f = nullptr; size_t at = 0;
  explicit operator bool() const { return f; }
  int available() { return f ? (int)(f->size() - at) : 0; }
  int read() { return at < f->size() ? (uint8_t)(*f)[at++] : -1; }
  size_t write(const uint8_t* p, size_t n) { f->append((const char*)p, n); return n; }
  size_t print(const String& s) { f->append(s); return s.size(); }
  size_t println(const char* s) { f->append(s); f->append("\r\n"); return strlen(s) + 2; }
  void close() {}
};
struct {
  bool exists(const char* p) { return g_files.count(p); }
  void mkdir(const char* p) { g_files[p]; }
  bool remove(const char* p) { return g_files.erase(p); }
  bool rename(const char* a, const char* b) { if (!g_files.count(a) || g_files.count(b)) return false; g_files[b] = g_files[a]; g_files.erase(a); return true; }
  File open(const char* p, int how) { File f; if (!g_card || (how == FILE_READ && !g_files.count(p))) return f; f.f = &g_files[p]; if (how == FILE_WRITE) f.f->clear(); return f; }
} SD;
inline bool sdMount() { return g_card; }
inline bool sdMounted() { return g_card; }
inline void sdWriteFailed(const char*) {}
struct Preferences {
  bool begin(const char*, bool) { return false; }
  bool getBool(const char*, bool d) { return d; } void putBool(const char*, bool) {}
  size_t getBytes(const char*, void*, size_t) { return 0; } void putBytes(const char*, const void*, size_t) {}
  void end() {}
};

// ---- the clock, the GPS, sounds, logs
inline bool g_clock = true; inline uint32_t g_now = 1798800000;      // 2027-01-01
namespace app { inline bool timeValid() { return g_clock; } inline uint32_t now() { return g_now; } }
namespace regional { inline int offsetMin(uint32_t) { return -300; } }
struct Fix { double lat = 0, lon = 0; };
inline struct { bool ok = false; Fix f; bool fresh() { return ok; } const Fix& fix() { return f; } int heard() { return 0; } int bestSignal() { return 0; } } gps;
enum { LOG_INFO, LOG_WARN };
struct LogStore { void add(int, const char*, ...) {} } inline logs;
enum { WAVE_SQUARE, WAVE_TRIANGLE };
struct ToneStep { uint16_t freq, ms; };
struct Jingle { const char* name; const ToneStep* s; int n; int w; bool l; };
inline struct { int played = 0; void play(const Jingle*) { played++; } } jingle;
inline struct { bool miles = false; } ui_settings;

// ---- the screen: menus are kept as rows a test can read and press
struct Canvas { template <class T> void setFont(T) {} };
struct Theme {};
namespace fonts { inline int Font2; }
namespace L { constexpr int BODY_Y = 30, W = 320; }
struct TouchEvent { enum { Tap, Down } type; int x, y; };
struct View {
  virtual ~View() {}
  virtual void tick() {} virtual void draw(Canvas&) {} virtual void press() {} virtual void rotate(int) {} virtual void resume() {}
  virtual bool roll(int, int) { return false; } virtual void key(char) {} virtual bool coasts() { return true; } virtual bool touch(const TouchEvent&) { return false; }
  bool dirty = false;
};
struct MenuView : View {
  struct Row { std::string label; std::function<String()> value; std::function<void()> fn; };
  std::string title; std::vector<Row> rows; std::function<void(MenuView&)> rebuild;
  explicit MenuView(const String& t) : title(t) {}
  void header(const String& l) { rows.push_back({"## " + l, {}, {}}); }
  void info(const String& l, std::function<String()> v) { rows.push_back({l, v, {}}); }
  void action(const String& l, std::function<void()> f) { rows.push_back({l, {}, f}); }
  void submenu(const String& l, std::function<void()> f, std::function<String()> v = nullptr) { rows.push_back({l, v, f}); }
  void toggle(const String& l, std::function<bool()> g, std::function<void()> f) { rows.push_back({l, [g] { return String(g() ? "on" : "off"); }, f}); }
  void setTitle(const String& t) { title = t; }
  void resume() override { if (rebuild) { rows.clear(); rebuild(*this); } }
  std::string at(const char* l) { for (auto& r : rows) if (r.label == l) return r.value ? r.value() : std::string("(row)"); return "(none)"; }
  bool go(const char* l) { for (auto& r : rows) if (r.label == l && r.fn) { auto f = r.fn; f(); return true; } return false; }
};
struct Nav {
  enum { BANNER_ALERT, BANNER_URGENT };
  std::vector<View*> st; std::string toasted; std::vector<std::string> banners; Theme t;
  Theme& theme() { return t; }
  void push(View* v) { st.push_back(v); }
  void pop() { delete st.back(); st.pop_back(); if (!st.empty()) st.back()->resume(); }
  void toast(const char* m, int = 0) { toasted = m; }
  void banner(const char* a, const char* b, int, void*, int) { banners.push_back(std::string(a) + " | " + b); }
  MenuView* menu() { return dynamic_cast<MenuView*>(st.back()); }
};
inline Nav nav;
inline void confirm(const String&, const String&, std::function<void()> yes) { yes(); }
inline void drawHeader(Canvas&, const char*, const char*) {}
inline void drawUtf8() {}

// ---- Bluetooth
typedef uint8_t esp_bd_addr_t[6];
enum esp_gap_ble_cb_event_t { ESP_GAP_BLE_SCAN_RESULT_EVT, ESP_GAP_BLE_OTHER };
enum { ESP_GAP_SEARCH_INQ_RES_EVT, ESP_GAP_SEARCH_INQ_CMPL_EVT };
enum { BLE_ADDR_TYPE_PUBLIC, BLE_ADDR_TYPE_RANDOM };
union esp_ble_gap_cb_param_t { struct { int search_evt; uint8_t bda[6]; int ble_addr_type; int rssi; uint8_t ble_adv[62]; uint8_t adv_data_len, scan_rsp_len; } scan_rst; };
struct Addr { uint8_t m[6]; const uint8_t* getNative() const { return m; } };
struct BLEAdvertisedDevice {
  Addr a; bool pub = true; int rssi = -60; std::string adv, name;
  Addr& getAddress() { return a; } int getRSSI() { return rssi; } int getAddressType() { return pub ? BLE_ADDR_TYPE_PUBLIC : BLE_ADDR_TYPE_RANDOM; }
  bool haveName() { return !name.empty(); } std::string getName() { return name; } bool haveManufacturerData() { return false; } std::string getManufacturerData() { return ""; }
  uint8_t* getPayload() { return (uint8_t*)adv.data(); } size_t getPayloadLength() { return adv.size(); }
};
struct BLEScanResults { std::vector<BLEAdvertisedDevice> v; int getCount() { return (int)v.size(); } BLEAdvertisedDevice getDevice(int i) { return v[i]; } };
struct BLEScan {
  BLEScanResults r;
  void setActiveScan(bool) {} void setInterval(int) {} void setWindow(int) {} void stop() {} void clearResults() {}
  bool start(uint32_t, void (*done)(BLEScanResults), bool) { done(r); return true; }
  BLEScanResults getResults() { return r; }
};
inline BLEScan g_scan;
struct BLEDevice {
  typedef void (*H)(esp_gap_ble_cb_event_t, esp_ble_gap_cb_param_t*);
  static inline H h = nullptr;
  static void setCustomGapHandler(H x) { h = x; } static BLEScan* getScan() { return &g_scan; }
};
namespace rabbit_ble { inline bool up() { return true; } }
namespace btmaker { inline void describe(char* o, size_t n, const char* nm, int, bool) { strlcpy(o, nm[0] ? nm : "bt", n); } }

// ---- WiFi
enum { WIFI_OFF, WIFI_STA }; enum { WIFI_SCAN_RUNNING = -1 }; enum { ARDUINO_EVENT_WIFI_SCAN_DONE }; enum { WIFI_SECOND_CHAN_NONE }; constexpr int ESP_OK = 0;
enum wifi_promiscuous_pkt_type_t { WIFI_PKT_MGMT, WIFI_PKT_CTRL, WIFI_PKT_DATA };
struct wifi_promiscuous_pkt_t { struct { int rssi, sig_len, channel; } rx_ctrl; uint8_t payload[1024]; };
struct wifi_promiscuous_filter_t { int filter_mask; };
enum { WIFI_PROMIS_FILTER_MASK_MGMT = 1, WIFI_PROMIS_FILTER_MASK_DATA = 2 };
typedef int arduino_event_id_t, arduino_event_info_t, wifi_event_id_t;
typedef void (*Ear)(void*, wifi_promiscuous_pkt_type_t);
inline Ear g_ear = nullptr; inline bool g_promisc = false; inline int g_channel = 0;
inline int esp_wifi_set_promiscuous(bool on) { g_promisc = on; return ESP_OK; }
inline void esp_wifi_set_promiscuous_filter(const wifi_promiscuous_filter_t*) {}
inline void esp_wifi_set_promiscuous_rx_cb(Ear e) { g_ear = e; }
inline void esp_wifi_set_channel(int c, int) { g_channel = c; }
inline struct {
  int md = WIFI_OFF, scans = 0;
  void mode(int m) { md = m; } int getMode() { return md; } void disconnect(bool) {} void scanDelete() {} int scanComplete() { return 0; }
  int onEvent(void (*)(int, int), int) { return 1; } void removeEvent(int) {}
  int scanNetworks(bool, bool, bool, int, int, void*, const uint8_t*) { scans++; return WIFI_SCAN_RUNNING; }
  void* getScanInfoByIndex(int) { return nullptr; } uint8_t* BSSID(int) { return nullptr; } int channel(int) { return 1; } int RSSI(int) { return 0; } String SSID(int) { return ""; }
} WiFi;
namespace wifi { inline bool on = false; inline bool enabled() { return on; } inline bool connected() { return on; } }
namespace wifidrive { inline bool running() { return false; } inline bool paused() { return false; } inline void setPaused(bool) {} inline bool bluetoothListening() { return false; } }
namespace flockhunt { inline bool on = false, kept = false; inline bool listening() { return on; } inline bool listen(bool x, bool keep = false) { kept = keep; return on = x; } }

// ---- the mesh side of the fox hunt: not under test
struct PacketLogEntry { bool tx; int rssi; };
struct DiscoverHit { uint8_t pub[32]; int rssi; };
struct ContactInfo { char name[24]; };
struct InwNode { static constexpr int PKT_LOG_MAX = 4; PacketLogEntry pktLog[4]; uint32_t pktGen = 0, pktHead = 0; DiscoverHit discovered[1]; uint8_t discoveredCount = 0;
  bool signalCheck() { return false; } bool discover() { return false; } ContactInfo* contact(const uint8_t*) { return nullptr; } };
inline InwNode* g_node = nullptr;
namespace wardrive { inline bool running() { return false; } }
namespace field { inline bool rangeOn() { return false; } }
