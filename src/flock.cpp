// RabbitMesh Flock hunt (see flock.h).
#include "flock.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <HTTPClient.h>
#include "board_pins.h"   // RABBIT_DEVICE, for the User-Agent
#include <BLEDevice.h>
#include "ble_up.h"
#include "node.h"
#include "needs.h"
#include <BLEScan.h>
#include <SD.h>
#include <Preferences.h>
#include <esp_heap_caps.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <memory>
#include "app.h"
#include "dataio.h"
#include "gps.h"
#include "logstore.h"
#include "regional.h"
#include "netwifi.h"
#include "tls_client.h"
#include "updfetch.h"
#include "wifidrive.h"
#include "audio_jingle.h"
#include "ui.h"
#include "alpr_core.h"
#include "flock_core.h"
#include "fox_core.h"
#include "fox.h"
#include "spots.h"
#include "spots_core.h"
#include "direction_draw.h"
#include "watch.h"
#include "watch_core.h"
#include "deck.h"
#include "drive.h"
#include "backlight.h"   // dimmer.asleep()
#include "tool_draw.h"
#include "deck_core.h"

extern LogStore logs;

#ifndef RABBITMESH_VERSION
#define RABBITMESH_VERSION "dev"
#endif

namespace flockhunt {

using namespace alprcore;
using namespace flockcore;

static const char* MAP_PATH = "/rabbit/alpr/cameras.bin";
static const char* MAP_TMP = "/rabbit/alpr/cameras.tmp";
static const char* URL_US = "https://data.dontgetflocked.com/cameras.geojson.gz";
static const char* URL_CA = "https://data.dontgetflocked.com/cameras-ca.geojson.gz";
static const char* USER_AGENT = "RabbitMesh/" RABBITMESH_VERSION " (" RABBIT_DEVICE ")";
constexpr uint32_t DOWNLOAD_EVERY_S = 20 * 3600;     // the file changes daily: at most once a day
constexpr uint32_t RETRY_AFTER_FAIL_S = 3600;
constexpr size_t DEVICE_MAX = 30000;                 // cameras kept from a T-Deck download (~1 MB of PSRAM while building)
constexpr size_t LOADED_MAX = 20000;                 // cameras held around you (the 3x3 degrees)
constexpr uint32_t MIN_FEATURES = 200;               // fewer than this in a whole file: something's wrong, keep the old map

// ---- settings ------------------------------------------------------------------------------------
static uint16_t s_radiusKm = 150;
static bool s_driveAlerts = false;                   // Drive mode wants the warnings, whatever the setting says
static bool s_onDrive = false;                       // the cameras passed are being counted, warnings or not
static Passed s_passed;                              // the mapped cameras this drive went by
static bool s_canada = false, s_alerts = true, s_sound = true, s_loaded = false;
static uint32_t s_lastTry = 0, s_lastOk = 0;          // unix time (or 0)

static void loadPrefs() {
  if (s_loaded) return;
  s_loaded = true;
  Preferences p;
  if (!p.begin("rm-fl", true)) return;
  s_radiusKm = p.getUShort("rad", s_radiusKm);
  s_canada = p.getBool("ca", s_canada);
  s_alerts = p.getBool("alert", s_alerts);
  s_sound = p.getBool("snd", s_sound);
  s_lastTry = p.getUInt("try", 0);
  s_lastOk = p.getUInt("ok", 0);
  p.end();
}
static void savePrefs() {
  Preferences p;
  if (!p.begin("rm-fl", false)) return;
  p.putUShort("rad", s_radiusKm);
  p.putBool("ca", s_canada);
  p.putBool("alert", s_alerts);
  p.putBool("snd", s_sound);
  p.putUInt("try", s_lastTry);
  p.putUInt("ok", s_lastOk);
  p.end();
}

static bool fix(double& la, double& lo) {
  if (!gps.fresh()) return false;
  la = gps.fix().lat; lo = gps.fix().lon;
  return !(la == 0 && lo == 0);
}
static uint32_t nowUnix() { return app::timeValid() ? (uint32_t)app::now() : 0; }
// Where to keep the cameras round, for a download: the GPS's fix, or with none (at home on WiFi,
// indoors) the node's saved position: the last fix, or one set by hand or from the phone app.
static bool wherePos(double& la, double& lo) {
  if (fix(la, lo)) return true;
  if (!g_node) return false;
  la = g_node->prefs().node_lat; lo = g_node->prefs().node_lon;
  return !(la == 0 && lo == 0);
}

// ---- the map in memory: the cameras in the 3x3 degrees round where it was loaded ------------------
static Record* s_cams = nullptr;
static size_t s_camN = 0;
static FileInfo s_info;
static bool s_infoRead = false;
static int32_t s_loadedKey = INT32_MIN;
static uint32_t s_loadAt = 0;

static void readInfo() {
  s_infoRead = true;
  s_info = FileInfo();
  if (!sdMount()) return;
  File f = SD.open(MAP_PATH, FILE_READ);
  if (!f) return;
  uint8_t h[HEADER_BYTES];
  if (f.read(h, sizeof h) == sizeof h) readHeader(h, sizeof h, s_info);
  f.close();
}
uint32_t mappedCount() { if (!s_infoRead) readInfo(); return s_info.count; }
void eachMapped(void (*fn)(void* ctx, float lat, float lon, int dir, int idx), void* ctx) {
  for (size_t i = 0; i < s_camN; i++) fn(ctx, s_cams[i].lat, s_cams[i].lon, s_cams[i].dir, (int)i);
}
String mappedSummary(int idx) {
  if (idx < 0 || (size_t)idx >= s_camN) return String("mapped camera");
  const Record& r = s_cams[idx];
  String s = r.brand == B_UNKNOWN ? String("plate reader") : String(brandName(r.brand)) + " camera";
  s += r.dir >= 0 ? String(", faces ") + foxcore::compass8(r.dir) : String(", facing not mapped");
  return s;
}
String mappedOperator(int idx) {
  if (idx < 0 || (size_t)idx >= s_camN || !s_cams[idx].op[0]) return String();
  char b[sizeof s_cams[0].op + 1];
  memcpy(b, s_cams[idx].op, sizeof s_cams[0].op); b[sizeof s_cams[0].op] = 0;
  return String(b);
}

static void loadAround(double la, double lo) {
  s_loadedKey = cellKey(la, lo);
  s_loadAt = millis();
  s_camN = 0;
  if (!s_infoRead) readInfo();
  if (!s_info.count || !sdMounted()) return;
  if (!s_cams) s_cams = (Record*)heap_caps_malloc(LOADED_MAX * sizeof(Record), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!s_cams) return;
  File f = SD.open(MAP_PATH, FILE_READ);
  if (!f) return;
  int32_t keys[9];
  const int nk = neighbourKeys(la, lo, keys);
  // the cell index is small (12 bytes a cell): walk it
  if (!f.seek(HEADER_BYTES)) { f.close(); return; }
  const size_t recBase = HEADER_BYTES + (size_t)s_info.cells * sizeof(CellEntry);
  std::vector<CellEntry> want;
  CellEntry ce;
  for (uint32_t c = 0; c < s_info.cells; c++) {
    if (f.read((uint8_t*)&ce, sizeof ce) != sizeof ce) break;
    for (int k = 0; k < nk; k++) if (ce.key == keys[k]) { want.push_back(ce); break; }
  }
  for (const auto& w : want) {
    if (s_camN >= LOADED_MAX) break;
    const uint32_t n = w.n < LOADED_MAX - s_camN ? w.n : (uint32_t)(LOADED_MAX - s_camN);
    if (!f.seek(recBase + (size_t)w.first * sizeof(Record))) break;
    s_camN += f.read((uint8_t*)(s_cams + s_camN), n * sizeof(Record)) / sizeof(Record);
  }
  f.close();
}

// ---- the download (its own task: ~4 MB of gzip, ~39 MB of JSON to scan) -------------------------
// The task only downloads and filters into PSRAM (DL_WRITE); the SD card shares its SPI bus with
// the screen and the radio and only the main loop may use it, and the log isn't thread-safe, so
// tick() writes the file and logs.
// DL_WAITWIFI: the T-Deck's WiFi was off (or not yet joined): turned on just for the download,
// waiting for it to join a saved network; turned off again after, if this turned it on.
enum DlState : uint8_t { DL_IDLE, DL_WAITWIFI, DL_RUNNING, DL_WRITE, DL_DONE, DL_FAILED };
static bool s_dlRaisedWifi = false, s_dlQuiet = false;
static uint32_t s_dlWaitAt = 0;
constexpr uint32_t WIFI_JOIN_MS = 45000;
static bool listeningNow();
static Record* s_dlKeep = nullptr;            // the task's result, handed to tick() at DL_WRITE
static uint32_t s_dlKeepN = 0, s_dlSeen = 0;
static volatile uint8_t s_dl = DL_IDLE;
static volatile uint32_t s_dlBytes = 0, s_dlFeatures = 0, s_dlKept = 0;
static char s_dlMsg[64] = "";
static double s_dlLat = 0, s_dlLon = 0;

// Unpacks and scans the file as it comes.
class MapSink {
public:
  MapSink(uint8_t* window, Record* keep) : _gz(window), _keep(keep) {}
  size_t write(const uint8_t* p, size_t n) {
    s_dlBytes += n;
    if (!_sniffed && n) { _sniffed = true; _gzip = n >= 2 ? (p[0] == 0x1f && p[1] == 0x8b) : p[0] == 0x1f; }
    auto scan = [&](const char* q, size_t k) {
      _scan.feed(q, k, [&](const Record& r) {
        if (_kept < DEVICE_MAX && within(r, s_dlLat, s_dlLon, s_radiusKm)) _keep[_kept++] = r;
      });
    };
    if (_gzip) { if (!_gz.feed(p, n, scan)) return 0; }
    else {
      scan((const char*)p, n);
      for (size_t i = 0; i < n; i++) if (p[i] > ' ') { _tail[0] = _tail[1]; _tail[1] = (char)p[i]; }
    }
    s_dlFeatures = _scan.features;
    s_dlKept = _kept;
    return n;
  }
  size_t kept() const { return _kept; }
  uint32_t features() const { return _scan.features; }
  // All of it: gzip knows its own end; plain JSON ends with the list and the object closed.
  bool complete() const { return _gzip ? _gz.done() : _tail[0] == ']' && _tail[1] == '}'; }
private:
  Gunzip _gz;
  FeatureScanner _scan;
  Record* _keep;
  size_t _kept = 0;
  bool _sniffed = false, _gzip = false;
  char _tail[2] = {0, 0};
};

static void fail(const char* why) {            // from the task: tick() logs it
  strlcpy(s_dlMsg, why, sizeof s_dlMsg);
  s_dl = DL_FAILED;
}

// One try. true: the whole map is in keep, or trying again won't help (why says so).
constexpr uint32_t MAP_STALL_MS = 20000, MAP_MAX_MS = 20UL * 60UL * 1000UL;
struct MapEnv { uint32_t now() { return millis(); } void wait(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); } };
static bool fetchMap(uint8_t* window, Record* keep, uint8_t* buf, char* why, size_t whyLen, size_t& kept, uint32_t& seen) {
  s_dlBytes = s_dlFeatures = s_dlKept = 0;
  why[0] = 0;
  std::unique_ptr<MapSink> sink(new MapSink(window, keep));
  TlsClient tls;
  tls.setInsecure();                         // public map data, checked for shape below (as Squatch's map tiles)
  tls.setHandshakeTimeout(20);               // its own limit is two minutes
  HTTPClient http;
  http.setTimeout(20000);
  http.setConnectTimeout(15000);
  http.setUserAgent(USER_AGENT);
  if (!http.begin(tls, s_canada ? URL_CA : URL_US)) { strlcpy(why, "couldn't reach the map site", whyLen); return false; }
  http.useHTTP10(true);                      // in one stream, not in chunks: read below, with a time limit
  http.addHeader("Accept-Encoding", "gzip"); // ~4 MB instead of ~39
  const int code = http.GET();
  bool settled = false;
  if (code < 0) snprintf(why, whyLen, "couldn't reach the map site (%d)", code);
  else if (code == 429 || code == 503) { strlcpy(why, "the map site is busy: try again later", whyLen); settled = true; }
  else if (code != 200) { snprintf(why, whyLen, "the map site answered %d", code); settled = code < 500; }
  else {
    // HTTPClient::writeToStream() waits with no limit when a connection goes quiet: "downloading"
    // then stayed up, and no other download could start, until a restart.
    MapEnv env;
    const updfetch::Drained r = updfetch::drain(
      [&](uint8_t* to, size_t cap) -> int {
        const int a = tls.available();
        if (a > 0) { const int n = tls.read(to, min((size_t)a, cap)); if (n > 0) return n; }
        return a < 0 || !tls.connected() ? -1 : 0;
      }, env,
      [&](const uint8_t* p, size_t n) -> int { return sink->write(p, n) != n ? -1 : sink->complete() ? 1 : 0; },
      buf, 4096, MAP_STALL_MS, MAP_MAX_MS);
    if (r == updfetch::STALLED) strlcpy(why, "the download stopped partway", whyLen);
    else if (!sink->complete()) strlcpy(why, "the download was cut short", whyLen);
    else if (sink->features() < MIN_FEATURES) { strlcpy(why, "the file didn't look right: map kept as it was", whyLen); settled = true; }
    else { kept = sink->kept(); seen = sink->features(); settled = true; }
  }
  tls.stop();                                // before end(), which would read out what's left
  http.end();
  return settled;
}

static void downloadTask(void*) {
  uint8_t* window = (uint8_t*)heap_caps_malloc(TINFL_LZ_DICT_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  Record* keep = (Record*)heap_caps_malloc(DEVICE_MAX * sizeof(Record), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  uint8_t* buf = (uint8_t*)malloc(4096);
  if (!window || !keep || !buf) { fail("out of memory"); }
  else {
    // The site packs the file as it sends it, so a broken download can't be picked up partway:
    // it starts again, three tries in all. The map on the card stays until a whole one is here.
    char why[64] = "";
    size_t kept = 0;
    uint32_t seen = 0;
    for (int attempt = 0; attempt < 3; attempt++) {
      if (attempt) {
        vTaskDelay(pdMS_TO_TICKS(3000));
        for (const uint32_t t0 = millis(); !wifi::connected() && millis() - t0 < WIFI_JOIN_MS;) vTaskDelay(pdMS_TO_TICKS(250));
        if (!wifi::connected()) { strlcpy(why, "the wifi dropped and didn't come back", sizeof why); break; }
      }
      if (fetchMap(window, keep, buf, why, sizeof why, kept, seen)) break;
    }
    if (why[0]) fail(why);
    else {
      s_dlKeepN = (uint32_t)kept;            // tick() writes it to the card
      s_dlSeen = seen;
      s_dlKeep = keep;
      keep = nullptr;
      s_dl = DL_WRITE;
    }
  }
  free(buf);
  free(window);
  free(keep);
  vTaskDelete(nullptr);
}

// Why a download can't start now, or nullptr.
static const char* downloadBlocked() {
  if (s_dl != DL_IDLE) return "already downloading";
  if (!wifi::connected() && !wifi::savedCount()) return "save a wifi network first (settings > wifi)";
  if (listeningNow()) return "stop listening first: they share the wifi radio";
  if (wifidrive::running()) return "stop the wifi + bt wardrive first: they share the radio";
  if (!sdMount()) return "needs an sd card";
  double la, lo;
  if (!wherePos(la, lo)) return "needs a gps fix or a saved position (it keeps the cameras round you)";
  const uint32_t now = nowUnix();
  if (now && s_lastTry && now - s_lastTry < (s_lastOk >= s_lastTry ? DOWNLOAD_EVERY_S : RETRY_AFTER_FAIL_S))
    return s_lastOk >= s_lastTry ? "the map was updated today: once a day" : "the last try failed: wait an hour";
  return nullptr;
}
static void beginDownload();
static void startDownload(bool quiet = false) {
  const char* why = downloadBlocked();
  if (why) { if (!quiet) nav.toast(why, 3000); return; }
  s_dlQuiet = quiet;
  if (!wifi::connected()) {                    // bring the WiFi up just for this
    if (!wifi::enabled()) { wifi::setEnabled(true, true); s_dlRaisedWifi = true; }
    s_dl = DL_WAITWIFI;
    s_dlWaitAt = millis();
    if (!quiet) nav.toast("joining wifi for the camera map...", 3000);
    return;
  }
  beginDownload();
}
static void beginDownload() {
  wherePos(s_dlLat, s_dlLon);
  s_lastTry = nowUnix();
  savePrefs();
  s_dlBytes = s_dlFeatures = s_dlKept = 0;
  s_dlMsg[0] = 0;
  s_dl = DL_RUNNING;
  if (xTaskCreatePinnedToCore(downloadTask, "alprdl", 16384, nullptr, 1, nullptr, 1) != pdPASS) fail("couldn't start the download");
}

// ---- the radio ----------------------------------------------------------------------------------
struct Heard {
  uint8_t mac[6];
  uint8_t tier;
  bool ble;
  int8_t rssi;
  uint8_t ch;
  uint32_t first, last;          // millis
  uint32_t loggedAt;             // millis of its last log row
  uint8_t loggedTier;
  float loggedLat, loggedLon;
  int mappedM;                   // the closest a mapped camera was to where it was heard, -1 none
  float seenLat, seenLon;        // where it was first heard with a fix
  bool seenHave;
  float spreadM;                 // the furthest it has been heard from there: travelling() past 600 m
  uint8_t verdict;               // what you said it is (spots.h)
  uint32_t spotAt;               // when it was last noted for "heard here before"
};
static bool rides(const Heard& h) { return travelling(h.spreadM); }
static uint8_t gradeOf(const Heard& h) {
  if (h.verdict) return h.verdict == spotcore::V_CAMERA ? (uint8_t)STRONG : (uint8_t)WEAK;    // you've seen it
  return rides(h) ? (uint8_t)WEAK : grade(h.tier, h.mac, h.ble);
}
static void wordsFor(char* out, size_t cap, const Heard& h) {
  if (h.verdict == spotcore::V_CAMERA) strlcpy(out, "a camera you confirmed", cap);
  else if (h.verdict == spotcore::V_SOUND) strlcpy(out, "a sound sensor you confirmed", cap);
  else if (h.verdict == spotcore::V_NOT) strlcpy(out, "not a camera: you said so", cap);
  else if (rides(h)) strlcpy(out, "riding with you: your own gear?", cap);
  else hitWords(out, cap, h.tier, h.mac, h.ble);
}
// The meter's order: the surest first, and anything riding along with you last.
static int rankOf(const Heard& h) {
  if (h.verdict == spotcore::V_NOT) return -2;
  if (h.verdict == spotcore::V_CAMERA) return 100;
  return rides(h) ? -1 : rank(h.tier, h.mac, h.ble);
}
constexpr size_t HEARD_MAX = 32;
static Heard s_heard[HEARD_MAX];
static size_t s_heardN = 0;
static uint32_t s_heardTotal = 0;

// frames come in on the WiFi task: a small ring, drained in tick()
struct Event { uint8_t mac[6]; uint8_t tier; int8_t rssi; uint8_t ch; bool ble; };
constexpr size_t RING = 64;
static Event s_ring[RING];
static volatile size_t s_head = 0, s_tail = 0;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static void push(const Event& e) {
  portENTER_CRITICAL_ISR(&s_mux);
  const size_t next = (s_head + 1) % RING;
  if (next != s_tail) { s_ring[s_head] = e; s_head = next; }
  portEXIT_CRITICAL_ISR(&s_mux);
}
static bool pop(Event& e) {
  bool got = false;
  portENTER_CRITICAL(&s_mux);
  if (s_tail != s_head) { e = s_ring[s_tail]; s_tail = (s_tail + 1) % RING; got = true; }
  portEXIT_CRITICAL(&s_mux);
  return got;
}

static void sniff(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (type != WIFI_PKT_MGMT && type != WIFI_PKT_DATA) return;
  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;
  if (pkt->rx_ctrl.rssi < -95) return;
  // Watch hears everything the radio does: beacons, deauths, cameras' and body cams' frames
  watch::frame(pkt->payload, (int)pkt->rx_ctrl.sig_len, (int8_t)pkt->rx_ctrl.rssi, (uint8_t)pkt->rx_ctrl.channel);
  const Hit h = classify(pkt->payload, (int)pkt->rx_ctrl.sig_len, type == WIFI_PKT_MGMT);
  if (h.tier == T_NONE) return;
  Event e;
  memcpy(e.mac, h.mac, 6);
  e.tier = h.tier; e.rssi = (int8_t)pkt->rx_ctrl.rssi; e.ch = (uint8_t)pkt->rx_ctrl.channel; e.ble = false;
  push(e);
}

static bool s_listen = false, s_weRaisedWifi = false;
static bool s_wifiListen = false;                // promiscuous WiFi too; false: Bluetooth only (the T-Deck's WiFi is on)
static uint8_t s_chIdx = 0;
static uint32_t s_hopAt = 0, s_bleAt = 0;
static bool s_bleScanning = false;
static volatile bool s_bleDone = false;
static const char* s_radioNote = "";
static const uint8_t HOP[] = {11, 6, 1};

static bool s_bleListen = false;                 // Bluetooth came up
static uint32_t s_bleOkAt = 0;                   // when a Bluetooth check last finished (or listening began)

bool listening() { return s_listen; }
// Not just switched on: the checks are coming back.
bool bluetoothListening() { return s_listen && s_bleListen && millis() - s_bleOkAt < 30000; }
// The heard ones that say camera, however surely.
static unsigned camLike() {
  unsigned n = 0;
  for (size_t i = 0; i < s_heardN; i++) if (gradeOf(s_heard[i]) >= MAYBE) n++;
  return n;
}

static void bleDone(BLEScanResults) { s_bleDone = true; }

// ---- the log ------------------------------------------------------------------------------------------
static char s_logPath[64] = "";
static String s_logBuf;
static uint32_t s_logFlushAt = 0;
static bool openLog() {
  s_logPath[0] = 0;
  if (!sdMount()) return false;
  if (!SD.exists("/rabbit")) SD.mkdir("/rabbit");
  if (!SD.exists("/rabbit/flock")) SD.mkdir("/rabbit/flock");
  if (app::timeValid()) {
    const time_t t = (time_t)app::now() + regional::offsetMin(app::now()) * 60;
    struct tm tm;
    gmtime_r(&t, &tm);
    snprintf(s_logPath, sizeof s_logPath, "/rabbit/flock/flock-%04d%02d%02d-%02d%02d%02d.csv",
             tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday, tm.tm_hour, tm.tm_min, tm.tm_sec);
  } else {
    snprintf(s_logPath, sizeof s_logPath, "/rabbit/flock/flock-up%lu.csv", (unsigned long)(millis() / 1000));
  }
  File f = SD.open(s_logPath, FILE_WRITE);
  if (!f) { s_logPath[0] = 0; return false; }
  f.println("time_utc,lat,lon,mac,tier,how,radio,rssi_dbm,channel,mapped_m,confirmed,maker_only");
  f.close();
  return true;
}
static void logFlush() {
  s_logFlushAt = millis();
  if (!s_logBuf.length()) return;
  if (s_logPath[0] && sdMounted()) {
    File f = SD.open(s_logPath, FILE_APPEND);
    if (f) { f.print(s_logBuf); f.close(); }
    else sdWriteFailed("camera log");
  }
  s_logBuf = "";
}
static void logRow(const Heard& h, double la, double lo, bool have) {
  char iso[24] = "";
  if (app::timeValid()) {
    const time_t t = (time_t)app::now();
    struct tm tm;
    gmtime_r(&t, &tm);
    strftime(iso, sizeof iso, "%Y-%m-%dT%H:%M:%SZ", &tm);
  }
  char where[32] = ",";                           // no fix: empty lat,lon rather than 0,0
  if (have) snprintf(where, sizeof where, "%.6f,%.6f", la, lo);
  char mapped[12] = "";
  if (h.mappedM >= 0) snprintf(mapped, sizeof mapped, "%d", h.mappedM);
  // maker_only: the hit says no more than whose radio it is, and laptops have them too, e.g. "Liteon"
  const SharedVendor* v = !h.ble && gradeOf(h) == WEAK ? sharedVendor(h.mac) : nullptr;
  char row[220];
  snprintf(row, sizeof row, "%s,%s,%02x:%02x:%02x:%02x:%02x:%02x,%u,%s,%s,%d,%u,%s,%s,%s\n", iso, where, h.mac[0], h.mac[1],
           h.mac[2], h.mac[3], h.mac[4], h.mac[5], h.tier, tierName(h.tier), h.ble ? "ble" : "wifi", h.rssi, h.ch, mapped,
           gradeOf(h) == STRONG && nearMapped(h.mappedM) ? "yes" : "no", v ? v->vendor : "");
  s_logBuf += row;
}

// ---- sounds -------------------------------------------------------------------------------------------
static ToneStep s_click[] = {{1200, 12}};
static const Jingle CLICK_J = {"fl-click", s_click, 1, WAVE_SQUARE, false};
static const ToneStep NEW_STEPS[] = {{1400, 60}, {0, 30}, {1800, 60}, {0, 30}, {2600, 140}};
static const Jingle NEW_J = {"fl-new", NEW_STEPS, 5, WAVE_SQUARE, false};
static const ToneStep NEAR_STEPS[] = {{880, 120}, {0, 60}, {880, 120}};
static const Jingle NEAR_J = {"fl-near", NEAR_STEPS, 3, WAVE_TRIANGLE, false};

// ---- detections ---------------------------------------------------------------------------------------
static foxcore::Meter s_meter;
static foxcore::Gradient s_grad;             // which way the followed camera is stronger
static foxcore::SmoothBearing s_gradSm;       // its bearing, steadied
static int s_lock = -1;                           // the heard camera the meter follows
static uint32_t s_clickAt = 0;

static void heard(const Event& e) {
  const uint32_t now = millis();
  double la = 0, lo = 0;
  const bool have = fix(la, lo);
  Heard* h = nullptr;
  for (size_t i = 0; i < s_heardN; i++) if (!memcmp(s_heard[i].mac, e.mac, 6)) { h = &s_heard[i]; break; }
  bool isNew = false;
  if (!h) {
    size_t slot = s_heardN < HEARD_MAX ? s_heardN++ : 0;
    if (slot == 0 && s_heardN == HEARD_MAX) {     // full: reuse the one heard longest ago
      for (size_t i = 1; i < HEARD_MAX; i++) if (s_heard[i].last < s_heard[slot].last) slot = i;
    }
    if (s_lock == (int)slot) { s_lock = -1; s_meter.clear(); s_grad.clear(); s_gradSm.clear(); }   // the meter's own was let go
    h = &s_heard[slot];
    memset(h, 0, sizeof *h);
    memcpy(h->mac, e.mac, 6);
    h->first = now;
    h->mappedM = -1;
    isNew = true;
    s_heardTotal++;
  }
  const bool upgraded = e.tier > h->tier;
  if (upgraded) h->tier = e.tier;
  h->ble = e.ble; h->rssi = e.rssi; h->ch = e.ch; h->last = now;
  h->verdict = spots::verdict(h->mac, h->ble);
  // Remembered by place, so another day can tell a pole from a passing laptop. Not a bare echo (that
  // is an access point answering), nor an address that's made up, unless it's the camera's own probe.
  if ((!h->spotAt || now - h->spotAt > 10000) && h->tier >= T_OUI &&
      (spotcore::keepsAddress(h->mac, h->ble, flockOwn(h->mac)) || h->tier == T_FINGERPRINT)) {
    h->spotAt = now ? now : 1;
    spots::heard(h->mac, h->ble, watchcore::K_FLOCK);
  }
  if (have) {
    if (!h->seenHave) { h->seenHave = true; h->seenLat = (float)la; h->seenLon = (float)lo; }
    else h->spreadM = max(h->spreadM, (float)metres(h->seenLat, h->seenLon, la, lo));
  }
  if (have && s_camN) {
    const Near n = nearestFast(s_cams, s_camN, la, lo);
    if (n.index >= 0 && (h->mappedM < 0 || n.m < h->mappedM)) h->mappedM = (int)lround(n.m);
  }
  // the meter follows the best camera heard lately (highest tier, then strongest)
  const int idx = (int)(h - s_heard);
  const Heard& cur = s_heard[s_lock < 0 ? 0 : s_lock];
  if (s_lock < 0 || s_lock == idx || now - cur.last > 15000 ||
      rankOf(*h) > rankOf(cur)) {
    if (s_lock != idx) { s_meter.clear(); s_grad.clear(); s_gradSm.clear(); }
    s_lock = idx;
    s_meter.feed(e.rssi, now);
    if (have) s_grad.add(la, lo, e.rssi, now);   // where it was heard from: which way is stronger
  }
  // log: first heard, a better tier, or a minute and 50 m on
  const bool moved = have && metres(h->loggedLat, h->loggedLon, la, lo) >= 50;
  if (isNew || upgraded || (now - h->loggedAt > 60000 && moved)) {
    logRow(*h, la, lo, have);
    h->loggedAt = now; h->loggedTier = h->tier; h->loggedLat = (float)la; h->loggedLon = (float)lo;
  }
  // the alarm: only what a camera alone sends (not a Liteon laptop looking for WiFi: flock_core.h)
  if ((isNew || upgraded) && gradeOf(*h) == STRONG) {
    if (s_sound) jingle.play(&NEW_J);
    char what[48], msg[80];
    wordsFor(what, sizeof what, *h);
    snprintf(msg, sizeof msg, "%s%s", what, nearMapped(h->mappedM) ? ": near a mapped camera" : s_camN ? ": not on the map" : "");
    nav.toast(msg, 3000);
  }
}

static void startListening(bool keep = false) {
  if (s_listen) return;
  if (wifidrive::running()) { nav.toast("stop the wifi + bt wardrive first", 3000); return; }
  // A fresh list each time: nothing heard before shows as heard now.
  if (!keep) {
    s_heardN = 0; s_heardTotal = 0; s_lock = -1;
    s_meter.clear(); s_grad.clear(); s_gradSm.clear();
    s_logBuf = "";
  }
  portENTER_CRITICAL(&s_mux);
  s_tail = s_head;
  portEXIT_CRITICAL(&s_mux);
  // The T-Deck's WiFi on (a network joined): listening would hop it off its network, so
  // Bluetooth only: trackers, skimmers, body cams and glasses still come through.
  s_wifiListen = !wifi::enabled();
  if (s_wifiListen) {
    WiFi.mode(WIFI_STA);
    WiFi.disconnect(false);
    s_weRaisedWifi = true;
    wifi_promiscuous_filter_t filt = {};
    filt.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT | WIFI_PROMIS_FILTER_MASK_DATA;
    esp_wifi_set_promiscuous_filter(&filt);
    esp_wifi_set_promiscuous_rx_cb(&sniff);
    if (esp_wifi_set_promiscuous(true) != ESP_OK) { s_wifiListen = false; WiFi.mode(WIFI_OFF); s_weRaisedWifi = false; }
    else {
      s_chIdx = 0;
      esp_wifi_set_channel(HOP[0], WIFI_SECOND_CHAN_NONE);
      s_hopAt = millis();
    }
  }
  const bool bleOk = rabbit_ble::up();
  if (!bleOk && !s_wifiListen) {
    s_radioNote = wifi::enabled() ? "wifi is on and bluetooth wouldn't start" : "neither radio would listen";
    nav.toast(s_radioNote, 3000);
    return;
  }
  s_bleListen = bleOk;
  s_bleOkAt = millis();
  if (bleOk) {
    watch::hearAdverts();
    BLEScan* sc = BLEDevice::getScan();
    sc->setActiveScan(false);
    sc->setInterval(300);
    sc->setWindow(60);                            // ~20%: the WiFi listener keeps most of the radio; trackers advertise every few seconds
  }
  if (!(keep && s_logPath[0]) && !openLog()) nav.toast((String(needs::sdShort()) + ": listening without a log").c_str(), 2500);
  s_bleAt = 0;
  s_bleScanning = false;
  s_bleDone = false;
  s_listen = true;
  s_radioNote = !bleOk ? "bluetooth wouldn't start: wifi only" : !s_wifiListen ? "wifi is on: bluetooth only" : "";
  logs.add(LOG_INFO, "watch: listening%s%s", s_logPath[0] ? ", log " : "", s_logPath);
}
static bool s_fastBle = false;
void fastBluetooth(bool on) { s_fastBle = on; }
static void stopListening();
bool listen(bool on, bool keep) {
  if (on) startListening(keep); else stopListening();
  return s_listen;
}
static void stopListening() {
  if (!s_listen) return;
  s_listen = false;
  if (s_wifiListen) { esp_wifi_set_promiscuous(false); esp_wifi_set_promiscuous_rx_cb(nullptr); }
  s_wifiListen = s_bleListen = false;
  s_radioNote = "";
  if (s_bleScanning) { BLEDevice::getScan()->stop(); BLEDevice::getScan()->clearResults(); s_bleScanning = false; }
  if (s_weRaisedWifi && !wifi::enabled()) WiFi.mode(WIFI_OFF);
  s_weRaisedWifi = false;
  logFlush();
  logs.add(LOG_INFO, "watch: stopped, %lu heard", (unsigned long)watch::total());
}

static void bleTick(uint32_t now) {
  if (!s_bleListen) return;
  BLEScan* sc = BLEDevice::getScan();
  if (s_bleScanning) {
    if (!s_bleDone) return;
    s_bleScanning = false;
    s_bleDone = false;
    s_bleOkAt = now;
    BLEScanResults res = sc->getResults();
    for (int i = 0; i < res.getCount(); i++) {
      BLEAdvertisedDevice d = res.getDevice(i);
      // Watch: trackers, body cams, glasses, Flippers, drones... from the whole advert
      const std::string nm = d.haveName() ? d.getName() : std::string();
      const bool pub = d.getAddressType() == BLE_ADDR_TYPE_PUBLIC;
      watch::seenBle((const uint8_t*)d.getAddress().getNative(), pub, nm.c_str(), d.getPayload(), d.getPayloadLength(), (int8_t)d.getRSSI());
      const watchcore::Match m = watchcore::ble((const uint8_t*)d.getAddress().getNative(), pub, nm.c_str(), d.getPayload(), d.getPayloadLength());
      if (m.kind != watchcore::K_FLOCK) continue;
      Event e;
      memcpy(e.mac, d.getAddress().getNative(), 6);
      e.tier = m.conf >= watchcore::C_MED ? T_OUI : T_ECHO; e.rssi = (int8_t)d.getRSSI(); e.ch = 0; e.ble = true;
      heard(e);
    }
    sc->clearResults();
    return;
  }
  if (now - s_bleAt < (s_fastBle ? 3500u : 8000u)) return;
  sc->setWindow(s_fastBle ? 150 : 60);           // a skimmer check listens half the time
  s_bleAt = now;
  s_bleDone = false;
  if (sc->start(3, bleDone, false)) s_bleScanning = true;
}

// ---- approach alerts (from the map, with or without listening) ------------------------------------------
struct Alerted { float lat, lon; uint32_t at; };
static Alerted s_alerted[8];
static uint32_t s_alertAt = 0;
static int s_nearIdx = -1;
static double s_nearM = 0, s_nearBearing = 0;

static void mapTick(uint32_t now) {
  if (now - s_alertAt < 2000) return;
  s_alertAt = now;
  double la, lo;
  if (!fix(la, lo)) { s_nearIdx = -1; return; }
  if (cellKey(la, lo) != s_loadedKey || (!s_camN && now - s_loadAt > 60000)) loadAround(la, lo);
  if (!s_camN) { s_nearIdx = -1; return; }
  s_passed.see(s_cams, s_camN, la, lo);
  const Near n = nearestFast(s_cams, s_camN, la, lo);
  s_nearIdx = n.index; s_nearM = n.m; s_nearBearing = n.bearing;
  if (!(s_alerts || s_driveAlerts) || n.index < 0 || n.m > ALERT_M) return;
  const Record& r = s_cams[n.index];
  for (auto& a : s_alerted)
    if (a.at && metres(a.lat, a.lon, r.lat, r.lon) < 30 && now - a.at < REALERT_S * 1000) return;
  size_t oldest = 0;
  for (size_t i = 1; i < 8; i++) if (s_alerted[i].at < s_alerted[oldest].at) oldest = i;
  s_alerted[oldest] = {r.lat, r.lon, now | 1};
  if (s_sound) jingle.play(&NEAR_J);
  char msg[72];
  static const char* C[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  // the map says it's a plate reader; when it doesn't say whose, neither do we
  snprintf(msg, sizeof msg, "%s%s %d m %s%s%s", r.brand == B_UNKNOWN ? "" : brandName(r.brand),
           r.brand == B_UNKNOWN ? "plate reader" : " camera", (int)lround(n.m), C[(int)((n.bearing + 22.5) / 45) % 8],
           r.dir >= 0 ? ", faces " : "", r.dir >= 0 ? C[((r.dir + 22) / 45) % 8] : "");
  nav.toast(msg, 4000);
}

// Camera warnings keep the GPS on (and the T-Deck awake) only while they can be used: the screen
// on, or a trip, drive or wardrive under way. Before, with the map loaded and warnings on (the
// default), the GPS ran around the clock and the T-Deck never slept, in a pocket or overnight.
bool wantsGps() {
  if (s_listen) return true;
  if (!(s_alerts || s_driveAlerts) || !mappedCount()) return false;
  return !dimmer.asleep() || deck::tripOn() || drive::on() || wifidrive::running();
}
static bool listeningNow() { return s_listen; }
void driveAlerts(bool on) {
  s_driveAlerts = s_onDrive = on;
  if (!on) return;                             // the count stays, for the summary
  static Passed::One* room = nullptr;
  if (!room) room = (Passed::One*)heap_caps_malloc(Passed::CAP * sizeof(Passed::One), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  s_passed.begin(room);
}
uint32_t camerasPassed() { return (uint32_t)s_passed.n; }

// The download's result to the card, on the main loop (see DlState).
static void writeDownloaded() {
  std::vector<Record> recs(s_dlKeep, s_dlKeep + s_dlKeepN);
  free(s_dlKeep);
  s_dlKeep = nullptr;
  bool wrote = false;
  if (sdMount()) {
    if (!SD.exists("/rabbit")) SD.mkdir("/rabbit");
    if (!SD.exists("/rabbit/alpr")) SD.mkdir("/rabbit/alpr");
    SD.remove(MAP_TMP);
    File f = SD.open(MAP_TMP, FILE_WRITE);
    if (f) {
      wrote = writeFile(recs, nowUnix(), [&](const uint8_t* p, size_t n) { return f.write(p, n) == n; });
      f.close();
    }
    if (wrote) { SD.remove(MAP_PATH); wrote = SD.rename(MAP_TMP, MAP_PATH); }
  }
  if (!wrote) { fail("couldn't write the map to the sd card"); return; }
  snprintf(s_dlMsg, sizeof s_dlMsg, "%u cameras within %u km", (unsigned)recs.size(), (unsigned)s_radiusKm);
  logs.add(LOG_INFO, "camera map: %u of %lu cameras kept (%u km)", (unsigned)recs.size(), (unsigned long)s_dlSeen,
           (unsigned)s_radiusKm);
  s_lastOk = nowUnix();
  s_dl = DL_DONE;
}

// The map's own upkeep, like the map's tiles: while the T-Deck is on WiFi, with "download map
// data on wifi" on (Settings > WiFi, the tiles' switch; on by default), it gets the camera map
// by itself the first time and refreshes it once a day, quietly - a toast only when it's done.
// It needs a position (a GPS fix or a saved one) to keep the cameras round you. Before, the first
// download waited for someone to find "update camera map", and most never did: no warnings.
static void autoRefresh(uint32_t now) {
  static uint32_t checkAt = 0;
  const uint32_t every = s_lastOk ? 10UL * 60UL * 1000UL : 60UL * 1000UL;   // no map yet: look sooner
  if (checkAt && now - checkAt < every) return;
  checkAt = now | 1;
  if (s_dl != DL_IDLE || !wifi::connected() || s_listen || !ui_settings.tileFetch) return;
  const uint32_t t = nowUnix();
  if (s_lastOk && (!t || t - s_lastOk < DOWNLOAD_EVERY_S)) return;
  static uint32_t triedAt = 0;                 // by millis too: with no clock, at most once an hour
  if (triedAt && now - triedAt < 60UL * 60UL * 1000UL) return;
  const uint8_t was = s_dl;
  startDownload(true);
  if (s_dl != was) triedAt = now | 1;          // it started (it didn't, with no position yet: look again soon)
}

void tick() {
  const uint32_t now = millis();
  if (s_dl == DL_WAITWIFI) {
    if (wifi::connected()) beginDownload();
    else if (now - s_dlWaitAt > WIFI_JOIN_MS) fail("couldn't join a saved wifi network");
  }
  if ((s_dl == DL_DONE || s_dl == DL_FAILED) && s_dlRaisedWifi) {   // this turned it on: off again
    s_dlRaisedWifi = false;
    if (wifi::enabled()) wifi::setEnabled(false);
  }
  if (s_dl == DL_IDLE) autoRefresh(now);
  if (s_dl == DL_WRITE) writeDownloaded();
  if (s_dl == DL_DONE) { s_dl = DL_IDLE; s_infoRead = false; readInfo(); s_loadedKey = INT32_MIN; nav.toast(s_dlMsg, 3500); savePrefs(); }
  if (s_dl == DL_FAILED) { s_dl = DL_IDLE; logs.add(LOG_WARN, "camera map: %s", s_dlMsg); if (!s_dlQuiet) nav.toast(s_dlMsg, 3500); savePrefs(); }
  loadPrefs();
  if (s_alerts || s_onDrive || s_listen) mapTick(now);
  if (!s_listen) return;
  if (s_wifiListen && wifi::enabled()) {         // WiFi came on: it has the radio now; keep Bluetooth
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    s_wifiListen = s_weRaisedWifi = false;
    s_radioNote = "wifi is on: bluetooth only";
    nav.toast("wifi came on: watch listens on bluetooth only", 3000);
  }
  if (s_wifiListen && now - s_hopAt >= 250) {
    s_hopAt = now;
    s_chIdx = (s_chIdx + 1) % sizeof HOP;
    esp_wifi_set_channel(HOP[s_chIdx], WIFI_SECOND_CHAN_NONE);
  }
  Event e;
  for (int k = 0; k < 32 && pop(e); k++) heard(e);
  bleTick(now);
  // it clicks for a camera, not for the laptop in the next car
  if (s_sound && s_lock >= 0 && gradeOf(s_heard[s_lock]) >= MAYBE && s_meter.fresh(now, 15000) && now - s_clickAt >= foxcore::clickGapMs(foxcore::strength(s_meter.avg))) {
    s_clickAt = now;
    s_click[0].freq = foxcore::clickHz(foxcore::strength(s_meter.avg));
    jingle.play(&CLICK_J);
  }
  if (now - s_logFlushAt > 5000 || s_logBuf.length() > 4096) logFlush();
}

// ---- screens ---------------------------------------------------------------------------------------------
static const char* compass(double deg) {
  static const char* C[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
  return C[(int)((deg + 22.5) / 45) % 8];
}

// One camera's page: what was heard, whether it was heard here before, what you say it is, and the
// fox hunt on it. By its address: the list may shuffle behind it.
static Heard* heardOne(const uint8_t* mac, bool ble) {
  for (size_t i = 0; i < s_heardN; i++) if (s_heard[i].ble == ble && !memcmp(s_heard[i].mac, mac, 6)) return &s_heard[i];
  return nullptr;
}
static void openOne(const Heard& h) {
  struct Id { uint8_t m[6]; } id;
  memcpy(id.m, h.mac, 6);
  const bool ble = h.ble;
  auto* m = new MenuView("Possible camera");
  m->rebuild = [id, ble](MenuView& v) {
    Heard* h = heardOne(id.m, ble);
    if (!h) { v.info("gone", []() -> String { return String("no longer in the list"); }); return; }
    h->verdict = spots::verdict(id.m, ble);
    v.action("walk it down (fox hunt)", [id, ble] {
      const Heard* h = heardOne(id.m, ble);
      if (!h) return;
      fox::Quarry q;
      memcpy(q.mac, id.m, 6);
      q.ble = ble; q.ch = h->ch; q.kind = watchcore::K_FLOCK;
      wordsFor(q.name, sizeof q.name, *h);
      fox::follow(q);
    });
    v.info("heard", [id, ble]() -> String { const Heard* h = heardOne(id.m, ble); char w[48] = ""; if (h) wordsFor(w, sizeof w, *h); return String(w); });
    v.info("sure?", [id, ble]() -> String {
      const Heard* h = heardOne(id.m, ble);
      if (!h) return String("");
      if (h->verdict) return String("you saw it yourself");
      const uint8_t g = gradeOf(*h);
      return String(g == STRONG ? "strong: what cameras send" : g == MAYBE ? "maybe" : "weak: mostly not cameras");
    });
    v.info("the map", [id, ble]() -> String {
      const Heard* h = heardOne(id.m, ble);
      char w[64] = "";
      if (h) verdictWords(w, sizeof w, gradeOf(*h), h->mappedM, h->spreadM, s_camN > 0);
      return String(w);
    });
    v.info("signal", [id, ble]() -> String {
      const Heard* h = heardOne(id.m, ble);
      if (!h) return String("");
      return String(h->rssi) + " dBm" + (h->ch ? String("  ch ") + h->ch : String("")) + "  " + (millis() - h->last) / 1000 + " s ago";
    });
    char a[20];
    snprintf(a, sizeof a, "%02x:%02x:%02x:%02x:%02x:%02x", id.m[0], id.m[1], id.m[2], id.m[3], id.m[4], id.m[5]);
    const String at(a);
    v.info("address", [at]() -> String { return at; });
    spots::addRows(v, id.m, ble, watchcore::K_FLOCK, gradeOf(*h) != STRONG);
  };
  m->rebuild(*m);
  nav.push(m);
}
// Everything it heard, the surest first.
static void openHeard() {
  auto* m = new MenuView("Heard so far");
  m->rebuild = [](MenuView& v) {
    int order[HEARD_MAX];
    int n = 0;
    for (size_t i = 0; i < s_heardN; i++) { s_heard[i].verdict = spots::verdict(s_heard[i].mac, s_heard[i].ble); order[n++] = (int)i; }
    for (int a = 1; a < n; a++)
      for (int b = a; b > 0 && rankOf(s_heard[order[b]]) > rankOf(s_heard[order[b - 1]]); b--) { const int x = order[b]; order[b] = order[b - 1]; order[b - 1] = x; }
    if (!n) v.info("nothing yet", []() -> String { return String(s_listen ? "listening" : "press listen first"); });
    for (int k = 0; k < n; k++) {
      struct Id { uint8_t m[6]; } id;
      memcpy(id.m, s_heard[order[k]].mac, 6);
      const bool ble = s_heard[order[k]].ble;
      char w[48];
      wordsFor(w, sizeof w, s_heard[order[k]]);
      v.submenu(w, [id, ble] { if (const Heard* h = heardOne(id.m, ble)) openOne(*h); },
                [id, ble]() -> String { const Heard* h = heardOne(id.m, ble); return h ? String(h->rssi) + " dBm" : String(""); });
    }
  };
  m->rebuild(*m);
  nav.push(m);
}

class FlockView : public View {
public:
  void tick() override { if (millis() - _at > 300) { _at = millis(); dirty = true; } }
  void draw(Canvas& g) override {
    const Theme& t = nav.theme();
    drawHeader(g, "Flock cameras", !s_listen ? "press: listen" : target() ? "press: this one" : "press: stop listening");
    const uint32_t now = millis();
    tooldraw::FlockModel m;
    m.listening = s_listen;
    m.wifi = s_wifiListen;
    m.ch = HOP[s_chIdx];
    m.heard = s_heardTotal;
    m.camLike = camLike();
    strlcpy(m.note, s_radioNote[0] ? s_radioNote : "press to listen", sizeof m.note);
    if (s_listen && s_radioNote[0]) strlcpy(m.note, s_radioNote, sizeof m.note);
    // the camera the meter follows
    if (target()) {
      const Heard& h = s_heard[s_lock];
      const bool along = rides(h);
      const uint8_t gr = gradeOf(h);
      m.target = true;
      m.level = gr;
      wordsFor(m.what, sizeof m.what, h);
      m.ble = h.ble;
      snprintf(m.mac, sizeof m.mac, "%02x:%02x:%02x:%02x:%02x:%02x", h.mac[0], h.mac[1], h.mac[2], h.mac[3], h.mac[4], h.mac[5]);
      m.dbm = (int)lroundf(s_meter.avg);
      m.agoS = (now - h.last) / 1000;
      m.strength = foxcore::strength(s_meter.avg);
      m.vLevel = gr == STRONG && nearMapped(h.mappedM) ? 2 : worthMapping(gr, nearMapped(h.mappedM), along) && s_camN ? 1 : 0;
      verdictWords(m.verdict, sizeof m.verdict, gr, h.mappedM, h.spreadM, s_camN > 0);
    }
    // the map
    m.mapped = mappedCount();
    if (!m.mapped) snprintf(m.near1, sizeof m.near1, "no camera map: menu > update camera map");
    else if (s_nearIdx >= 0) {
      const Record& r = s_cams[s_nearIdx];
      char d[16];
      deckcore::distText(d, sizeof d, s_nearM, ui_settings.miles);
      snprintf(m.near1, sizeof m.near1, "nearest %s %s%s%s", d, compass(s_nearBearing), r.brand == B_UNKNOWN ? "" : ": ",
               r.brand == B_UNKNOWN ? "" : brandName(r.brand));
      // The map file keeps 19 letters of the operator: a name that long was cut there, so say so.
      const bool cut = strnlen(r.op, sizeof r.op) >= sizeof r.op - 1;
      snprintf(m.near2, sizeof m.near2, "%s%s%s%.*s%s", r.dir >= 0 ? "faces " : "", r.dir >= 0 ? compass(r.dir) : "", r.op[0] && r.dir >= 0 ? "   " : "",
               (int)sizeof r.op, r.op, cut ? "..." : "");
    } else snprintf(m.near1, sizeof m.near1, "%lu cameras mapped: waiting for a gps fix", (unsigned long)m.mapped);
    tooldraw::drawName = drawUtf8;
    const int slot = tooldraw::flock(g, t, m);
    // which way is stronger: "GO AHEAD-RIGHT" with an arrow up your way (direction_draw.h)
    if (slot >= 0) {
      g.setFont(&fonts::Font2);
      dirdraw::draw(g, t, 10, slot, L::W - 8, s_grad, s_gradSm, gps.fresh(), s_meter.have, now, gps.heard(), gps.bestSignal());
    }
  }
  // With a camera on the meter, a press opens it (walk it down, what is it); listening is switched
  // off in the Watch menu, or here with nothing heard.
  void press() override {
    if (!s_listen) startListening();
    else if (target()) openOne(s_heard[s_lock]);
    else stopListening();
    dirty = true;
  }
  bool coasts() override { return false; }
private:
  static bool target() { return s_lock >= 0 && millis() - s_heard[s_lock].last < 60000; }
  uint32_t _at = 0;
};

static String builtText() {
  if (!s_info.built) return String("");
  const time_t t = (time_t)s_info.built;
  struct tm tm;
  gmtime_r(&t, &tm);
  char b[24];
  strftime(b, sizeof b, "%Y-%m-%d", &tm);
  return String(b);
}

void updateMap() { startDownload(); }

void openMenu() {
  loadPrefs();
  readInfo();
  auto* m = new MenuView("Watch");
  m->rebuild = [](MenuView& v) {
    v.info("to listen", []() -> String { return needs::line(needs::WIFI_OFF); });
    v.info("radio", []() -> String {
      if (s_listen) return String(!s_bleListen ? "listening (wifi only)" : !s_wifiListen ? "listening (bluetooth only)" : "listening (wifi + bluetooth)");
      if (wifidrive::running()) return String(wifidrive::paused() ? "the wardrive is paused" : "hearing through the wardrive");
      return String("idle");
    });
    v.action("listen on / off", [] { if (s_listen) stopListening(); else startListening(); });
    watch::addMenuRows(v);
    v.header("flock cameras");
    v.action("flock camera view (meter, arrow)", [] { nav.push(new FlockView()); });
    v.submenu(s_listen ? "heard so far" : "heard last time", [] { openHeard(); }, []() -> String { return String(camLike()) + " camera-like of " + s_heardTotal; });
    v.info("for the map", []() -> String { return needs::line(needs::SD_CARD) + (wifi::savedCount() ? ", wifi saved ok" : ", wifi saved NO"); });
    v.info("on the card", []() -> String {
      if (s_dl == DL_RUNNING) return String("downloading ") + (s_dlBytes / 1024) + " KB, " + s_dlKept + " kept";
      if (s_dl == DL_WRITE) return String("saving to the sd card...");
      if (s_dl == DL_WAITWIFI) return String("joining wifi...");
      const uint32_t n = mappedCount();
      return n ? String(n) + " cameras " + builtText() : String("none yet");
    });
    v.action("update camera map", [] { startDownload(); });
    v.adjust("keep cameras within", []() -> String { return String(s_radiusKm) + " km"; }, [](int d) {
      static const uint16_t R[] = {50, 100, 150, 250, 500};
      int i = 0;
      for (int k = 0; k < 5; k++) if (R[k] <= s_radiusKm) i = k;
      s_radiusKm = R[constrain(i + d, 0, 4)];
      savePrefs();
    });
    v.toggle("canada (else the us)", [] { return s_canada; }, [] { s_canada = !s_canada; savePrefs(); });
    v.toggle("warn approaching a camera", [] { return s_alerts; }, [] { s_alerts = !s_alerts; if (!s_alerts) s_driveAlerts = false; savePrefs(); });
    v.toggle("sounds", [] { return s_sound; }, [] { s_sound = !s_sound; savePrefs(); });
    v.header("about");
    v.info("map", []() -> String { return String("(c) OpenStreetMap contributors"); });
    v.info("map data", []() -> String { return String("deflock-data"); });
    v.info("signatures", []() -> String { return String("SquachWatch-CYD; flock-you"); });
    v.info("research", []() -> String { return String("NitekryDPaul, DeFlockJoplin"); });
    v.info("and", []() -> String { return String("nyanBOX"); });
    v.info("bigger map", []() -> String { return String("alpr_extract.py on a pc"); });
  };
  m->rebuild(*m);
  nav.push(m);
}

}  // namespace flockhunt
