// The real watch.cpp, spots.cpp and fox.cpp, end to end, on a pretend street (see finds_mock/stubs.h;
// run.sh takes their own includes out): a drone heard four ways, a camera heard on three days and then
// seen, a passing laptop's kin, a tag that changes its address, and something only a listener can follow.
#include "stubs.h"
#include "watch_core.h"
#include "spots_core.h"
#include "fox_core.h"
#include "watch.inc.h"
#include "spots.inc.h"
#include "fox.inc.h"
namespace tooldraw { void (*drawName)() = nullptr; FoxModel shown; int fox(Canvas&, const Theme&, const FoxModel& m) { shown = m; return 100; } }
namespace dirdraw { int draw(Canvas&, const Theme&, int, int, int, const foxcore::Gradient&, foxcore::SmoothBearing&, bool, bool, uint32_t, int, int) { return 0; } }
#include "spots.inc"
#include "watch.inc"
#include "fox.inc"
#include "rid_frames.h"

static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
#define HAS(s, t) do { const std::string v_ = (s); if (v_.find(t) == std::string::npos) { printf("FAIL %s:%d  \"%s\" has no \"%s\"\n", __FILE__, __LINE__, v_.c_str(), t); fails++; } } while (0)

static void wait(uint32_t ms) { g_ms += ms; watch::tick(); spots::tick(); }
static void advert(const uint8_t* mac, const uint8_t* msg, int rssi) {      // a Bluetooth Remote ID advert, as the stack hands it over
  esp_ble_gap_cb_param_t p = {};
  p.scan_rst.search_evt = ESP_GAP_SEARCH_INQ_RES_EVT;
  memcpy(p.scan_rst.bda, mac, 6);
  p.scan_rst.ble_addr_type = BLE_ADDR_TYPE_RANDOM; p.scan_rst.rssi = rssi;
  const uint8_t head[6] = {30, 0x16, 0xFA, 0xFF, 0x0D, 1};
  memcpy(p.scan_rst.ble_adv, head, 6); memcpy(p.scan_rst.ble_adv + 6, msg, 25);
  p.scan_rst.adv_data_len = 31;
  BLEDevice::h(ESP_GAP_BLE_SCAN_RESULT_EVT, &p);
}
static void air(const uint8_t* f, int len, int rssi, int ch) {               // a WiFi frame, to whoever is listening on that channel
  static wifi_promiscuous_pkt_t p;
  if (!g_ear || !g_promisc || g_channel != ch) return;
  memcpy(p.payload, f, len); p.rx_ctrl.rssi = rssi; p.rx_ctrl.sig_len = len; p.rx_ctrl.channel = ch;
  g_ear(&p, WIFI_PKT_MGMT);
}
static void home() { while (!nav.st.empty()) { delete nav.st.back(); nav.st.pop_back(); } }
static const double DEG = 1 / 111195.0;

int main() {
  gps.ok = true; gps.f = {36.8470, -76.2901};
  watch::hearAdverts();

  // ---- a drone, one message at a time on Bluetooth
  const uint8_t D1[6] = {0x4A, 1, 2, 3, 4, 5};
  const uint8_t* pack = RID_BEACON + sizeof RID_BEACON - 4 - 5 * 25;          // who, session, where, ... (the library's own)
  const uint8_t *who = nullptr, *where = nullptr, *pilot = nullptr;
  for (const uint8_t* m = RID_BEACON + 36; m + 25 + 4 <= RID_BEACON + sizeof RID_BEACON; m++) {
    if (!who && m[0] >> 4 == 0 && m[1] == 0x12 && !memcmp(m + 2, "TEST0", 5)) { who = m; where = m + 50; pilot = m + 75; }
  }
  (void)pack;
  CHECK(who && where[0] >> 4 == 1 && pilot[0] >> 4 == 4);
  advert(D1, pilot, -70); wait(100);
  CHECK(watch::count(watchcore::G_DRONE) == 1 && nav.banners.empty());        // it waits a moment, to say who and where
  advert(D1, who, -70); advert(D1, where, -70); wait(600);
  CHECK(nav.banners.size() == 1);
  HAS(nav.banners[0], "TEST0SERIAL0001"); HAS(nav.banners[0], "N"); HAS(nav.banners[0], "60 m up");
  watch::openFind(0);
  MenuView* m = nav.menu();
  CHECK(m->title == "drone");
  HAS(m->at("serial"), "TEST0SERIAL0001"); HAS(m->at("aircraft"), "quad, in the air"); HAS(m->at("height"), "60 m above the ground");
  HAS(m->at("going"), "45 km/h SW"); HAS(m->at("drone at"), "m N"); CHECK(m->at("pilot at") != "(none)"); HAS(m->at("is it true?"), "faked");
  CHECK(m->at("what is it?") == "(none)");                                    // the camera questions are for cameras
  home();
  // the same one on WiFi (a beacon, then NAN) and from a new Bluetooth address: still one drone, one alert
  watch::frame(RID_BEACON, sizeof RID_BEACON, -60, 6); wait(1500);
  watch::frame(RID_NAN, sizeof RID_NAN, -60, 6); wait(1500);
  const uint8_t D2[6] = {0x4B, 9, 9, 9, 9, 9};
  advert(D2, who, -50); advert(D2, where, -50); wait(6000);
  CHECK(watch::count(watchcore::G_DRONE) == 1 && nav.banners.size() == 1);
  int rows[watch::CAP];
  CHECK(watch::listOf(watchcore::G_DRONE, rows, watch::CAP) == 1 && watch::s_seen[rows[0]].rssi == -50);
  int shown = 0; float at = 0;
  struct Got { int* n; float* la; } got = {&shown, &at};
  watch::eachPlace([](void* c, float la, float, uint8_t g, bool, int, int) { if (g == watchcore::G_DRONE) { ++*((Got*)c)->n; *((Got*)c)->la = la; } }, &got);
  CHECK(shown == 1 && fabsf(at - 36.8501234f) < 1e-4);                       // on the map where it says it is, once
  // the fox hunt goes after the address it was heard from last
  watch::walkDown(rows[0]);
  auto* fx = dynamic_cast<fox::FoxView*>(nav.st.back());
  CHECK(fx && !memcmp(fx->_aps[0].bssid, D2, 6) && fx->_mode == fox::BT);
  BLEAdvertisedDevice dv; memcpy(dv.a.m, D2, 6); dv.pub = false; dv.rssi = -48;
  g_scan.r.v = {dv};
  for (int i = 0; i < 20; i++) { advert(D2, where, -48); wait(200); fx->tick(); }
  Canvas cv; fx->draw(cv);
  CHECK(tooldraw::shown.have && tooldraw::shown.avg == -48); HAS(tooldraw::shown.note, "it says: "); HAS(tooldraw::shown.note, "60 m up");
  home();
  // a drone maker's radio with no ID: possible, and no alert
  const uint8_t dji[6] = {0x60, 0x60, 0x1F, 1, 1, 1};
  watch::seenWifi(dji, "RC-thing", true, -70, 1); wait(6000);
  CHECK(!strcmp(watch::labelFor(dji, false), "possible drone") && nav.banners.size() == 1);

  // ---- a camera: the same spot three days running, then you walk up and look
  watch::clear(); nav.banners.clear();
  const uint8_t moto[6] = {0x00, 0x1F, 0x92, 7, 7, 7};                        // a plate-reader maker's prefix
  const bool known = watchcore::byOui(moto).hit();
  const uint8_t* cam = moto;
  uint8_t any[6] = {0, 0, 0, 7, 7, 7};
  if (!known || watchcore::groupOf(watchcore::byOui(moto).kind) != watchcore::G_SURVEIL)
    for (auto& o : watchcore::OUIS) if (o.kind == watchcore::K_ALPR) { memcpy(any, o.b, 3); cam = any; break; }
  CHECK(watchcore::groupOf(watchcore::byOui(cam).kind) == watchcore::G_SURVEIL);
  uint8_t fr[40] = {0x08}; memcpy(fr + 10, cam, 6);                            // a data frame: no scan would ever list it
  gps.f = {36.90, -76.30};
  for (int day = 0; day < 3; day++) {
    watch::clear();
    watch::frame(fr, sizeof fr, -70, 6); wait(1000);
    g_now += 86400; wait(61000);
  }
  CHECK(watch::listOf(watchcore::G_SURVEIL, rows, watch::CAP) == 1);
  const int ci = rows[0];
  watch::openDetail(ci);
  m = nav.menu();
  HAS(m->at("heard here before"), "3 days"); HAS(m->at("what is it?"), "not said"); HAS(m->title, "possible");
  HAS(g_files["/rabbit/watch/spots.csv"], "36.90000");
  // "not a camera": out of the count, off the map, no more alerts
  const uint32_t before = watch::count(watchcore::G_SURVEIL);
  CHECK(before == 1);
  CHECK(m->go("what is it?") && nav.menu()->go("not a camera"));
  CHECK(nav.menu()->title == "not a camera" && watch::count(watchcore::G_SURVEIL) == 0 && watch::listOf(watchcore::G_SURVEIL, rows, watch::CAP) == 0);
  // changed your mind, at the pole: a camera, and it's here
  gps.f = {36.90 + 50 * DEG, -76.30};
  CHECK(nav.menu()->go("what is it?") && nav.menu()->go("yes, it's a camera"));
  HAS(nav.toasted, "marked on the map"); HAS(nav.menu()->at("confidence"), "you saw it");
  CHECK(nav.menu()->title == "confirmed camera" && watch::count(watchcore::G_SURVEIL) == 1);
  int conf = 0;
  spots::eachConfirmed([](void* c, float, float, bool sound) { *(int*)c += sound ? 100 : 1; }, &conf);
  CHECK(conf == 1);
  // and a sound sensor counts as one
  CHECK(nav.menu()->go("what is it?") && nav.menu()->go("it's a sound sensor"));
  CHECK(watch::count(watchcore::G_SOUND) == 1 && watch::count(watchcore::G_SURVEIL) == 0);
  HAS(g_files["/rabbit/watch/spots.csv"], ",2,");
  // switched off and on again: read back from the card, and alerted as what you said
  home();
  for (int i = 0; i < spots::CAP; i++) spots::s_book.s[i] = spotcore::Spot();
  spots::s_read = false; spots::s_triedAt = 0; watch::clear(); nav.banners.clear();
  watch::frame(fr, sizeof fr, -70, 6); wait(1000);
  CHECK(nav.banners.size() == 1); HAS(nav.banners[0], "confirmed sound sensor nearby");
  spots::openAnswers(); CHECK(nav.menu()->rows.size() == 1); home();
  // no card: it says it can't keep the answer, and the card's file isn't touched
  const std::string kept = g_files["/rabbit/watch/spots.csv"];
  g_card = false;
  watch::openDetail(0); CHECK(nav.menu()->go("what is it?") && nav.menu()->go("not a camera"));
  HAS(nav.toasted, "no sd card"); CHECK(g_files["/rabbit/watch/spots.csv"] == kept);
  g_card = true; home();
  // no fix or no clock: nothing is learnt, nothing made up
  {
    const uint8_t c2[6] = {cam[0], cam[1], cam[2], 8, 8, 8};
    memcpy(fr + 10, c2, 6);
    gps.ok = false; watch::frame(fr, sizeof fr, -70, 6); wait(1000);
    gps.ok = true; g_clock = false; wait(11000); watch::frame(fr, sizeof fr, -70, 6); wait(1000);
    CHECK(!spots::s_book.find(c2, false)); g_clock = true;
    memcpy(fr + 10, cam, 6);
  }

  // ---- the fox hunt on it: by listening, since no scan lists it; round the channels when it moves
  flockhunt::on = true;
  watch::listOf(watchcore::G_NONE, rows, watch::CAP);
  int w = -1; for (int i = 0; i < watch::CAP; i++) if (watch::s_seen[i].used && !memcmp(watch::s_seen[i].mac, cam, 6)) w = i;
  watch::walkDown(w);
  fx = dynamic_cast<fox::FoxView*>(nav.st.back());
  CHECK(!flockhunt::on && flockhunt::kept && fx->_ear);
  auto run = [&](int n, int ch, int rssi) { for (int i = 0; i < n; i++) { g_ms += 50; if (i % 2 == 0 && ch) air(fr, sizeof fr, rssi, ch); fx->tick(); } fx->draw(cv); };
  run(60, 6, -75);
  CHECK(WiFi.scans == 0 && g_promisc && g_channel == 6 && tooldraw::shown.have && tooldraw::shown.avg == -75);
  run(80, 6, -50); CHECK(tooldraw::shown.avg > -53 && tooldraw::shown.peak == tooldraw::shown.avg);
  run(600, 9, -60); CHECK(g_channel == 9 && tooldraw::shown.avg == -60 && tooldraw::shown.fresh);   // it went to channel 9
  run(300, 0, 0); CHECK(!tooldraw::shown.fresh); HAS(tooldraw::shown.note, "every channel");
  { uint8_t other[40] = {0x08}; memcpy(other + 10, cam, 6); other[15] ^= 1; const uint32_t n0 = fx->_m.n;    // next door's isn't it
    for (int i = 0; i < 300; i++) { g_ms += 50; for (int c = 1; c < 14; c++) air(other, sizeof other, -40, c); fx->tick(); } CHECK(fx->_m.n == n0); }
  wifi::on = true; fx->tick(); fx->draw(cv); CHECK(!g_promisc); HAS(tooldraw::shown.note, "turn wifi off");
  wifi::on = false; g_ms += 2000; fx->tick(); CHECK(g_promisc);
  home();
  CHECK(!g_promisc && !g_ear && WiFi.md == WIFI_OFF && flockhunt::on && flockhunt::kept);              // everything put back

  // ---- a tag that changes its address, with a neighbour's tag about
  {
    auto tag = [](uint8_t id, int rssi) { BLEAdvertisedDevice d; const uint8_t a[6] = {0xC0, 0, 0, 0, 0, id}; memcpy(d.a.m, a, 6); d.pub = false; d.rssi = rssi;
      std::string v("\x1E\xFF\x4C\x00\x12\x19\x10", 7); v.resize(31, 'x'); d.adv = v; return d; };
    BLEAdvertisedDevice t1 = tag(1, -60);
    const watchcore::Match tm = watchcore::ble(t1.a.m, false, "", t1.getPayload(), t1.getPayloadLength());
    CHECK(tm.kind == watchcore::K_AIRTAG);
    fox::Quarry q; q.ble = q.changes = true; memcpy(q.mac, t1.a.m, 6); q.kind = tm.kind; q.label = tm.label; strcpy(q.name, "AirTag");
    fox::follow(q);
    fx = dynamic_cast<fox::FoxView*>(nav.st.back());
    auto go = [&](std::vector<BLEAdvertisedDevice> v, int n) { g_scan.r.v = v; for (int i = 0; i < n; i++) { g_ms += 1000; fx->tick(); } fx->draw(cv); };
    go({t1, tag(2, -80)}, 10);
    CHECK(tooldraw::shown.avg == -60);
    go({tag(2, -80)}, 40);                                                   // gone: the neighbour's isn't taken for it
    CHECK(fx->_aps[0].bssid[5] == 1 && !tooldraw::shown.fresh); HAS(tooldraw::shown.note, "changed");
    go({tag(2, -80), tag(3, -58)}, 10);
    CHECK(fx->_aps[0].bssid[5] == 3 && tooldraw::shown.fresh); HAS(tooldraw::shown.note, "new address"); HAS(tooldraw::shown.target, "0003");
    go({tag(4, -58), tag(5, -58)}, 60);                                      // two new ones: it asks
    CHECK(fx->_aps[0].bssid[5] == 3); HAS(tooldraw::shown.note, "press to list");
    fx->press(); go({tag(4, -58), tag(5, -70)}, 2);
    CHECK(fx->_aps.size() == 2 && fx->_aps[0].bssid[5] == 4);
    home();
  }
  printf(fails ? "finds: %d FAILED\n" : "finds: all ok\n", fails);
  return fails ? 1 : 0;
}
