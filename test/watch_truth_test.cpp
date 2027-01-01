// Host tests for what Watch must NOT say (src/watch_core.h): everyday things that look a little like
// a tracker, a camera, a skimmer or a hacking tool, and the real ones beside them.
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include "watch_core.h"
using namespace watchcore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)
typedef std::vector<uint8_t> V;
static const uint8_t RND[6] = {0xC1, 0x22, 0x33, 0x44, 0x55, 0x66};
static Match adv(const V& v, const char* name = nullptr) { return ble(RND, false, name, v.data(), v.size()); }
static Match pub(uint8_t a, uint8_t b, uint8_t c) { const uint8_t m[6] = {a, b, c, 1, 2, 3}; return ble(m, true, nullptr, nullptr, 0); }
// Apple's Find My frames: long (apart from its owner) and short (near), with a status byte.
static V longFrame(uint8_t st) { V v = {0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, st}; v.resize(31, 0xAB); return v; }
static V shortFrame(uint8_t st, bool pods = false) {
  V v = {0x02, 0x01, 0x1A, (uint8_t)(pods ? 0x0A : 0x07), 0xFF, 0x4C, 0x00, 0x12, 0x02, st, 0x00};
  if (pods) { v.push_back(0x07); v.push_back(0x01); v.push_back(0x05); }
  return v;
}

// A Pwnagotchi's JSON as pwngrid sends it: elements numbered 222, cut at every 255th byte.
static V pwnBeacon(const std::string& j) {
  V f(36, 0xAA);
  for (size_t i = 0; i < j.size() || !i; i += 255) {
    const size_t k = j.size() - i < 255 ? j.size() - i : 255;
    f.push_back(222); f.push_back((uint8_t)k);
    f.insert(f.end(), j.begin() + i, j.begin() + i + k);
    if (k < 255) break;
  }
  return f;
}

int main() {
  // ---- phones, laptops and headphones aren't trackers
  for (uint8_t st : {0x00, 0x04, 0x40, 0xC0}) CHECK(!adv(longFrame(st)).hit() && !adv(shortFrame(st)).hit());   // iPhone, iPad, Mac
  CHECK(!adv(longFrame(0x30)).hit() && !adv(shortFrame(0x30)).hit());        // AirPods
  CHECK(!adv(shortFrame(0x20, true)).hit());                                  // headphones on Find My
  CHECK(!adv({0x1E, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x01, 0x18, 0x44, 0x00, 0x00}).hit());   // any 30-byte Apple advert
  Match m = adv(longFrame(0x10));
  CHECK(m.kind == K_AIRTAG && !strcmp(m.label, "AirTag") && (m.flags & F_AWAY));
  m = adv(shortFrame(0x10));
  CHECK(m.kind == K_AIRTAG && !(m.flags & F_AWAY));
  m = adv(longFrame(0x20));                                                  // another brand's Find My tag, away
  CHECK(m.kind == K_AIRTAG && strcmp(m.label, "AirTag") && (m.flags & F_AWAY));
  m = adv(shortFrame(0x20));
  CHECK(m.kind == K_AIRTAG && !(m.flags & F_AWAY));
  // Find Hub: a phone sends the tags' frame, its flags not saying "no classic Bluetooth"
  CHECK(!adv({0x02, 0x01, 0x02, 0x06, 0x16, 0xAA, 0xFE, 0x40, 0x11, 0x22}).hit());
  CHECK(adv({0x02, 0x01, 0x06, 0x06, 0x16, 0xAA, 0xFE, 0x40, 0x11, 0x22}).kind == K_FINDHUB);
  // a SmartTag says whether its owner is near
  auto smart = [](uint8_t s) { return V{0x02, 0x01, 0x04, 0x05, 0x16, 0x5A, 0xFD, s, 0x02}; };
  CHECK((adv(smart(0x13)).flags & F_AWAY) && (adv(smart(0x12)).flags & F_AWAY));
  CHECK(adv(smart(0x15)).kind == K_SMARTTAG && !(adv(smart(0x15)).flags & F_AWAY) && !(adv(smart(0x11)).flags & F_AWAY));
  CHECK(!adv({0x05, 0x16, 0x5A, 0xFD, 0x42, 0x09}).hit());                    // a Galaxy phone on the same service
  CHECK(reportsOwner(K_SMARTTAG) && !reportsOwner(K_TILE));

  // ---- the serial link of mesh radios and gadgets isn't a skimmer
  V nus = {0x11, 0x07}; nus.insert(nus.end(), NUS_UUID, NUS_UUID + 16);
  CHECK(!adv(nus, "MeshCore-Rabbit").hit() && !adv(nus).hit());
  m = adv({0x03, 0x03, 0xE0, 0xFF});                                         // FFE0 alone: smart bulbs have it too
  CHECK(!m.hit() || m.conf == C_LOW);
  // a gunshot microphone is never a Flock camera, nor counted with the cameras
  CHECK(adv({0x03, 0x03, 0x00, 0x31}).kind == K_GUNSHOT && groupOf(K_GUNSHOT) == G_SOUND && groupOf(K_GUNSHOT) != groupOf(K_FLOCK));
  CHECK(byOui((const uint8_t*)"\xD4\x11\xD6\x00\x00\x01").kind == K_GUNSHOT);
  for (uint8_t k = 1; k < K_COUNT; k++) CHECK(strcmp(kindName(k), "?") && kindWhat(k)[0] && groupOf(k) != G_NONE);
  CHECK(adv({0x05, 0x09, 'B', 'T', '0', '5'}).kind == K_SKIMMER);
  CHECK(!strstr(kindName(K_SKIMMER), "skimmer") && !strstr(groupName(G_SKIMMER), "skimmer"));   // a module, not a verdict
  CHECK(skimmerVerdict(-45, C_LOW) < CL_HERE && skimmerVerdict(-45, C_MED) == CL_HERE);

  // ---- Flipper Zero
  CHECK(adv({0x05, 0x03, 0xE0, 0xFF, 0x82, 0x30}).kind == K_HACKER);          // its service second in the list
  CHECK(adv({0x05, 0x03, 0x07, 0xFE, 0x82, 0x30}).kind == K_HACKER);
  CHECK(byBleName("Flipper Bob").kind == K_HACKER && !byBleName("Pinball Flipper Lamp").hit() && !byBleName("Flippers").hit());
  CHECK(!bySsid("pwned by cats").hit() && bySsid("pwned").kind == K_HACKER);

  // ---- Flock: names that only contain the word
  CHECK(!byBleName("Flockhart's iPhone").hit() && !byBleName("Penguin Lamp").hit() && !byBleName("Emperor Penguin").hit());
  CHECK(byBleName("Penguin-1234567890").conf == C_MED && byBleName("FS Ext Battery").conf == C_MED);
  CHECK(byBleName("1234567890").conf == C_LOW && !byBleName("DfuTarg").hit());
  CHECK(!adv({0x11, 0x07, 0x23, 0xd1, 0xbc, 0xea, 0x5f, 0x78, 0x23, 0x15, 0xde, 0xef, 0x12, 0x12, 0x30, 0x15, 0x00, 0x00}).hit());   // Nordic's update service
  CHECK(adv({0x11, 0x07, 0x6f, 0x2e, 0x17, 0xdf, 0x14, 0x18, 0xe5, 0x9f, 0xa8, 0x46, 0x32, 0x95, 0x38, 0xbb, 0xcc, 0xe8}).kind == K_FLOCK);

  // ---- prefixes that belong to chip makers, not to the product
  CHECK(!pub(0xA4, 0xC1, 0x38).hit() && !pub(0x00, 0xE0, 0x4C).hit() && !pub(0xB8, 0xD7, 0xAF).hit());   // Telink, Realtek, Murata
  CHECK(!pub(0x28, 0x24, 0xFF).hit() && !pub(0x70, 0x1A, 0xD5).hit() && !pub(0x00, 0xA0, 0xD8).hit());   // WNC, a door reader, Spectra-Tek
  CHECK(pub(0x4C, 0xCC, 0x34).conf < C_MED && pub(0x00, 0xBF, 0x15).conf < C_HIGH);   // Motorola Solutions makes radios too
  // what isn't certain is said as "possible"
  CHECK(!strcmp(saidAs(K_ALPR, C_LOW), "possible plate reader") && !strcmp(saidAs(K_EVILTWIN, C_MED), "possible evil twin wifi"));
  CHECK(!strcmp(saidAs(K_FLOCK, C_HIGH), "Flock camera") && !strcmp(saidAs(K_TILE, C_MED), "Tile tracker"));
  for (uint8_t k = 1; k < K_COUNT; k++) CHECK(strlen(saidAs(k, C_LOW)) < 24);   // tooldraw::WatchRow::kind

  // ---- a real Pwnagotchi: pwnd_tot past byte 600, cut by element headers
  {
    const std::string real = std::string("{\"epoch\":41,\"face\":\"(\xe2\x97\x95\xe2\x80\xbf\xe2\x80\xbf\xe2\x97\x95)\",\"grid_version\":\"1.10.3\",\"identity\":\"") +
      "a1b2c3d4e5f60718293a4b5c6d7e8f90a1b2c3d4e5f60718293a4b5c6d7e8f90\",\"name\":\"pwnimus\",\"policy\":{\"advertise\":true,"
      "\"ap_ttl\":120,\"associate\":true,\"bored_num_epochs\":15,\"channels\":[],\"deauth\":true,\"excited_num_epochs\":10,"
      "\"hop_recon_time\":10,\"idle_num_epochs\":50,\"max_inactive_scale\":2,\"max_interactions\":3,\"max_misses_for_recon\":5,"
      "\"min_recon_time\":5,\"min_rssi\":-200,\"recon_inactive_multiplier\":2,\"recon_time\":30,\"sad_num_epochs\":25,"
      "\"sta_ttl\":300},\"pwnd_run\":2,\"pwnd_tot\":137,\"session_id\":\"a2:00:64:e6:0b:8b\",\"timestamp\":1700000000,\"uptime\":90210,\"version\":\"1.5.5\"}";
    char n[33] = "";
    V f = pwnBeacon(real);
    uint8_t id[6] = {};
    CHECK(f.size() > 640 && pwnagotchi(f.data(), f.size(), n, sizeof n, id) && !strcmp(n, "pwnimus"));
    CHECK(id[0] == 0xa2 && id[1] == 0xb2 && id[5] == 0xf6);
    n[0] = 0;
    CHECK(pwnagotchi(f.data(), 600, n, sizeof n) && !strcmp(n, "pwnimus"));    // cut short by the radio
    f = pwnBeacon("{\"name\":\"x\",\"uptime\":5}");
    CHECK(!pwnagotchi(f.data(), f.size(), n, sizeof n));
    V ap(36, 0xAA);                                                            // a network named like one
    const char* s = "{\"name\":\"x\",\"pwnd_tot\":1}";
    ap.push_back(0); ap.push_back((uint8_t)strlen(s)); ap.insert(ap.end(), s, s + strlen(s));
    CHECK(!pwnagotchi(ap.data(), ap.size(), n, sizeof n));
    for (size_t cut = 0; cut <= pwnBeacon(real).size(); cut++) { V g = pwnBeacon(real); g.resize(cut); pwnagotchi(g.data(), cut, n, sizeof n); }   // no overrun
  }

  // ---- evil twins: only when both are there together
  {
    const uint8_t shop[6] = {0xAC, 0x84, 0xC6, 1, 1, 1}, other[6] = {0x3C, 0x37, 0x86, 2, 2, 2};
    Twins t;
    t.beacon(shop, "Guest", true, nullptr, 1000);
    CHECK(!t.beacon(other, "Guest", false, nullptr, 1000 + 10 * 60000));       // another shop, ten minutes on
    Twins u;
    u.beacon(shop, "Guest", true, nullptr, 1000);
    CHECK(u.beacon(other, "Guest", false, nullptr, 9000));
  }

  // ---- a tracker heard this morning isn't following you now
  {
    Trail t;
    t.add(40.0, -75.0, 100); t.add(40.02, -75.0, 700);
    CHECK(followingNow(K_AIRTAG, F_AWAY, t, 800) && followingNow(K_AIRTAG, F_AWAY, t, 700 + FOLLOW_LAPSE_S));
    CHECK(!followingNow(K_AIRTAG, F_AWAY, t, 701 + FOLLOW_LAPSE_S));
  }

  // ---- counting a drive: each device once, in the group it turned out to be, nothing from before
  {
    Tally t; TallyMark a, b;
    t.begin();
    t.note(a, G_ROOM); t.note(a, G_ROOM); t.note(b, G_TRACKER);
    CHECK(t.n[G_ROOM] == 1 && t.n[G_TRACKER] == 1);
    t.note(a, G_SURVEIL);
    CHECK(t.n[G_ROOM] == 0 && t.n[G_SURVEIL] == 1);
    t.begin();                                                                 // the next drive
    CHECK(t.n[G_SURVEIL] == 0 && t.n[G_TRACKER] == 0 && !t.has(a));
    t.note(a, G_SURVEIL);                                                      // heard again on it: it counts
    CHECK(t.n[G_SURVEIL] == 1 && t.has(a) && !t.has(b));
  }
  if (fails) { printf("%d watch_truth test(s) failed\n", fails); return 1; }
  printf("all watch_truth tests passed\n");
  return 0;
}
