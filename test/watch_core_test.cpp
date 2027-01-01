// Host tests for Watch's signatures (src/watch_core.h). The adverts are SquachWatch-CYD's test
// captures (test/places_test.cpp, signatures_test.cpp, remote_id_test.cpp, pwnagotchi_test.cpp,
// ibeacon_test.cpp; GPL-3.0), and its registry corrections are checked the same way.
#include <cstdio>
#include <cstring>
#include <cmath>
#include "watch_core.h"
#include "rid_frames.h"
using namespace watchcore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static Match oui(uint8_t a, uint8_t b, uint8_t c) { const uint8_t m[6] = {a, b, c, 1, 2, 3}; return byOui(m); }
static const uint8_t RND[6] = {0xC1, 0x22, 0x33, 0x44, 0x55, 0x66};   // a random BLE address
static Match bleOf(const uint8_t* p, size_t n, const char* name = nullptr) { return ble(RND, false, name, p, n); }

int main() {
  // ---- prefixes, with SquachWatch's registry corrections
  CHECK(oui(0xB4, 0x1E, 0x52).kind == K_FLOCK && oui(0xB4, 0x1E, 0x52).conf == C_HIGH);   // Flock's own block
  CHECK(oui(0x74, 0x4C, 0xA1).kind == K_FLOCK && oui(0x74, 0x4C, 0xA1).conf == C_LOW);    // a Liteon block: low
  CHECK(!oui(0x24, 0x0A, 0xC4).hit() && !oui(0x3C, 0x71, 0xBF).hit() && !oui(0xA4, 0xCF, 0x12).hit());   // Espressif: nobody's camera
  CHECK(!oui(0xBC, 0xDD, 0xC2).hit());                                                     // Espressif, once called Arlo
  CHECK(!oui(0x48, 0x27, 0xEA).hit());                                                     // Samsung, every TV
  CHECK(oui(0x00, 0x0E, 0x58).kind == K_SPEAKER);                                          // Sonos, once called an ALPR camera
  CHECK(oui(0xD4, 0x11, 0xD6).kind == K_GUNSHOT);                                          // ShotSpotter
  CHECK(oui(0x00, 0x1D, 0x96).kind == K_BODYCAM && !oui(0x00, 0x01, 0x21).hit());          // WatchGuard Video, not the firewalls
  CHECK(oui(0x38, 0x1D, 0x14).kind == K_DRONE && oui(0xAC, 0x9F, 0xC3).kind == K_RING);
  CHECK(oui(0x00, 0x04, 0x7D).kind == K_ALPR && oui(0xFC, 0x9C, 0x98).kind == K_CAMERA);
  CHECK(!oui(0x0C, 0xFA, 0x22).hit() && !oui(0x80, 0xE1, 0x26).hit());                    // Flipper's WiFi block is its desk sign
  CHECK(!oui(0xDE, 0xAD, 0xBE).hit());
  // a locally administered prefix is never graded above low
  for (size_t i = 0; i < OUI_COUNT; i++) if (OUIS[i].b[0] & 0x02) CHECK(OUIS[i].conf == C_LOW);
  // every row's kind has a group, a name and a line
  for (size_t i = 0; i < OUI_COUNT; i++) CHECK(groupOf(OUIS[i].kind) != G_NONE);
  for (uint8_t k = 1; k < K_COUNT; k++) CHECK(groupOf(k) != G_NONE && strcmp(kindName(k), "?") && kindWhat(k)[0]);

  // ---- WiFi names
  CHECK(bySsid("AB3-1234").kind == K_BODYCAM && bySsid("Flock").kind == K_FLOCK);
  CHECK(!bySsid("Flockhart Family WiFi").hit());
  CHECK(bySsid("Pineapple_A1B2").kind == K_HACKER && bySsid("pwned").kind == K_HACKER);
  CHECK(bySsid("ACCQ-123456-ABCDE").kind == K_CAMERA);
  CHECK(bySsid("ZZZZ-123456-ABCDE").kind == K_CAMERA && !strcmp(bySsid("ZZZZ-123456-ABCDE").label, "P2P camera"));
  CHECK(!bySsid("ZZZZ-12345-ABCDE").hit() && !bySsid("ZZ-123456-ABCDE").hit());
  CHECK(bySsid("MV12345678").kind == K_CAMERA && !bySsid("MV123").hit());
  CHECK(bySsid("E1 Lite_VANTRUE_1234").kind == K_CAMERA && bySsid("GoogleHome1234").kind == K_SPEAKER);
  CHECK(!bySsid("Linksys").hit() && !bySsid("").hit() && !bySsid(nullptr).hit());
  {
    const uint8_t ring[6] = {0xAC, 0x9F, 0xC3, 1, 2, 3};
    CHECK(wifi(ring, "MyHome").kind == K_RING);
    CHECK(wifi(ring, "AB2-99").kind == K_BODYCAM);      // the name before the prefix
  }

  // ---- Apple: AirTag and Find My (SquachWatch's captures)
  {
    static const uint8_t AIRPODS[] = {0x1E, 0xFF, 0x4C, 0x00, 0x07, 0x19, 0x01, 0x0E, 0x20, 0x2B, 0xB8, 0x8F, 0x00, 0x00, 0x00, 0x00};
    static const uint8_t AWAY[] = {0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x10, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF, 0x00, 0x11, 0x22};
    static const uint8_t WITH[] = {0x1E, 0xFF, 0x4C, 0x00, 0x12, 0x19, 0x30, 0xAA, 0xBB};
    static const uint8_t NEARBY[] = {0x02, 0x01, 0x1A, 0x07, 0xFF, 0x4C, 0x00, 0x12, 0x02, 0x10, 0x07};
    static const uint8_t UNPAIRED[] = {0x1E, 0xFF, 0x4C, 0x00, 0x07, 0x19, 0x05, 0x00, 0x55, 0x10, 0x00, 0x00, 0x01, 0x17, 0x17, 0xCC, 0x48};
    static const uint8_t PODS2[] = {0x1E, 0xFF, 0x4C, 0x00, 0x07, 0x19, 0x01, 0x0F, 0x20, 0x55, 0x00, 0x00};
    CHECK(!bleOf(AIRPODS, sizeof AIRPODS).hit());                       // headphones are not a tracker
    CHECK(!bleOf(PODS2, sizeof PODS2).hit());
    Match m = bleOf(AWAY, sizeof AWAY);
    CHECK(m.kind == K_AIRTAG && (m.flags & F_AWAY));                     // status 0x10: apart from its owner
    m = bleOf(WITH, sizeof WITH);
    CHECK(!m.hit());                                                     // 0x30: AirPods, not a tag
    m = bleOf(NEARBY, sizeof NEARBY);
    CHECK(m.kind == K_AIRTAG && !(m.flags & F_AWAY));                    // the short "nearby" frame
    m = bleOf(UNPAIRED, sizeof UNPAIRED);
    CHECK(m.kind == K_AIRTAG && (m.flags & F_UNPAIRED) && m.conf == C_HIGH);
    // a 30-byte Apple block of another type is nothing (it was once called a Find My tag)
    static const uint8_t OTHER30[] = {0x1E, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x01, 0x18, 0x44, 0x00, 0x00};
    CHECK(!bleOf(OTHER30, sizeof OTHER30).hit());
    // an ordinary short Apple advert (an iPhone's nearby info) is nothing
    static const uint8_t IPHONE[] = {0x02, 0x01, 0x1A, 0x0A, 0xFF, 0x4C, 0x00, 0x10, 0x05, 0x01, 0x18, 0x44, 0x00, 0x00};
    CHECK(!bleOf(IPHONE, sizeof IPHONE).hit());
  }
  // ---- other trackers
  {
    static const uint8_t FMDN[] = {0x02, 0x01, 0x06, 0x06, 0x16, 0xAA, 0xFE, 0x40, 0x11, 0x22};
    static const uint8_t UTP[] = {0x05, 0x16, 0xAA, 0xFE, 0x41, 0x11};
    static const uint8_t EDDY[] = {0x02, 0x01, 0x06, 0x03, 0x03, 0xAA, 0xFE, 0x06, 0x16, 0xAA, 0xFE, 0x10, 0x00, 0x01};
    static const uint8_t TILE[] = {0x02, 0x01, 0x06, 0x05, 0x16, 0xED, 0xFE, 0x02, 0x00};
    static const uint8_t DULT[] = {0x04, 0x16, 0xB2, 0xFC, 0x01};
    static const uint8_t SMART[] = {0x02, 0x01, 0x06, 0x05, 0x16, 0x5A, 0xFD, 0x13, 0x02};
    static const uint8_t BAD[] = {0x09, 0x16, 0xED, 0xFE};             // a length running off the end
    Match m = bleOf(FMDN, sizeof FMDN);
    CHECK(m.kind == K_FINDHUB && !(m.flags & F_AWAY));
    m = bleOf(UTP, sizeof UTP);
    CHECK(m.kind == K_FINDHUB && (m.flags & F_AWAY));                     // unwanted-tracking mode
    CHECK(!bleOf(EDDY, sizeof EDDY).hit());                               // a shop's Eddystone URL beacon
    CHECK(bleOf(TILE, sizeof TILE).kind == K_TILE);
    m = bleOf(DULT, sizeof DULT);
    CHECK(m.kind == K_TRACKER && (m.flags & F_AWAY));
    CHECK(bleOf(SMART, sizeof SMART).kind == K_SMARTTAG);
    CHECK(!bleOf(BAD, sizeof BAD).hit());
  }
  // ---- body cams, glasses, hacking tools, speakers, beacons
  {
    static const uint8_t BWC[] = {0x02, 0x01, 0x06, 0x12, 0x21, 'E','C','I','V','E','D','C','W','B','S','U','N','A','J','X','A', 0x00};
    static const uint8_t BWC_FWD[] = {0x0A, 0x09, 'B','W','C','D','E','V','I','C','E'};
    static const uint8_t NOT_BWC[] = {0x08, 0x09, 'B','W','C','D','E','V','I'};
    CHECK(bleOf(BWC, sizeof BWC).kind == K_BODYCAM && bleOf(BWC_FWD, sizeof BWC_FWD).kind == K_BODYCAM);
    CHECK(!bleOf(NOT_BWC, sizeof NOT_BWC).hit());
    static const uint8_t AXON_CO[] = {0x05, 0xFF, 0x4D, 0x03, 0x01, 0x02};
    CHECK(bleOf(AXON_CO, sizeof AXON_CO).kind == K_AXON);                 // Axon, but which product it doesn't say
    static const uint8_t RAYBAN[] = {0x02, 0x01, 0x06, 0x03, 0x03, 0x5F, 0xFD};
    Match m = bleOf(RAYBAN, sizeof RAYBAN);
    CHECK(m.kind == K_GLASSES && m.conf == C_HIGH);
    static const uint8_t QUEST[] = {0x05, 0xFF, 0x8E, 0x05, 0x01, 0x02};  // Meta's Quest id: not glasses
    CHECK(!bleOf(QUEST, sizeof QUEST).hit());
    static const uint8_t FLIPPER[] = {0x02, 0x01, 0x06, 0x03, 0x03, 0x82, 0x30, 0x08, 0x09, 'F','l','i','p','p','e','r'};
    m = bleOf(FLIPPER, sizeof FLIPPER);
    CHECK(m.kind == K_HACKER && m.conf == C_HIGH && !strcmp(m.label, "Flipper Zero"));
    m = bleOf((const uint8_t*)"", 0, "Flipper Bob");                     // the name alone: low
    CHECK(m.kind == K_HACKER && m.conf == C_LOW);
    static const uint8_t BUSYBAR[] = {0x03, 0x03, 0x8A, 0x30, 0x05, 0xFF, 0x29, 0x0E, 0x01, 0x02};
    CHECK(!bleOf(BUSYBAR, sizeof BUSYBAR).hit());                         // Flipper's desk sign
    static const uint8_t RAVEN[] = {0x03, 0x03, 0x00, 0x31};
    CHECK(bleOf(RAVEN, sizeof RAVEN).kind == K_GUNSHOT);
    static const uint8_t NOT_RAVEN[] = {0x03, 0x03, 0x01, 0x31};
    CHECK(!bleOf(NOT_RAVEN, sizeof NOT_RAVEN).hit());                     // only the five exact values
    uint8_t ib[] = {0x1A, 0xFF, 0x4C, 0x00, 0x02, 0x15, 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16, 0x00,0x0A, 0x00,0x2A, 0xC5};
    CHECK(bleOf(ib, sizeof ib).kind == K_IBEACON);
    uint8_t mfgIb[25] = {0x4C, 0x00, 0x02, 0x15};
    CHECK(isIBeacon(mfgIb, 25) && !isIBeacon(mfgIb, 24));
    uint8_t cont[25] = {0x4C, 0x00, 0x07, 0x19, 0x01, 0x0E, 0x20};
    CHECK(!isIBeacon(cont, 25));
    static const uint8_t SIRI[] = {0x0C, 0xFF, 0x4C, 0x00, 0x08, 0x07, 0x11, 0x22, 0x33, 0x44, 0x00, 0x07, 0x99};
    CHECK(bleOf(SIRI, sizeof SIRI).kind == K_SPEAKER);
  }
  // ---- Flock's BLE
  {
    CHECK(byBleName("FS-BEC46A").kind == K_FLOCK && !byBleName("FS-Living Room").hit());
    CHECK(byBleName("Penguin-1234567890").kind == K_FLOCK && byBleName("1234567890").kind == K_FLOCK);
    CHECK(!byBleName("123456789").hit() && !byBleName("Kitchen").hit());
    static const uint8_t XUNTONG[] = {0x05, 0xFF, 0xC8, 0x09, 0x01, 0x02};
    CHECK(bleOf(XUNTONG, sizeof XUNTONG).kind == K_FLOCK && bleOf(XUNTONG, sizeof XUNTONG).conf == C_LOW);
    static const uint8_t SERIAL[] = {0x14, 0xFF, 0xC8, 0x09, 0x01, 'T','N','7','2','0','0','0','0','0','0','0','0','0','0','0','1'};
    CHECK(bleOf(SERIAL, sizeof SERIAL).kind == K_FLOCK && bleOf(SERIAL, sizeof SERIAL).conf == C_HIGH);   // with its serial: sure
    static const uint8_t SHORT[] = {0x0F, 0xFF, 0xC8, 0x09, 0x01, 'T','N','7','2','0','0','A','B','C','D','E'};
    CHECK(bleOf(SHORT, sizeof SHORT).conf == C_LOW);                      // not a serial
    static const uint8_t OTHER[] = {0x14, 0xFF, 0xC9, 0x09, 0x01, 'T','N','7','2','0','0','0','0','0','0','0','0','0','0','0','1'};
    CHECK(!bleOf(OTHER, sizeof OTHER).hit());                             // the same text from another maker
    // a public address's prefix counts; a random one's doesn't
    const uint8_t pub[6] = {0xB4, 0x1E, 0x52, 9, 9, 9};
    CHECK(ble(pub, true, nullptr, nullptr, 0).kind == K_FLOCK && !ble(pub, false, nullptr, nullptr, 0).hit());
  }

  // ---- Remote ID (SquachWatch's built adverts)
  {
    auto put32 = [](uint8_t* p, int32_t v) { p[0] = v & 0xFF; p[1] = (v >> 8) & 0xFF; p[2] = (v >> 16) & 0xFF; p[3] = (v >> 24) & 0xFF; };
    uint8_t adv[64];
    size_t n = 0;
    auto frame = [&](const uint8_t* msg) {
      n = 0;
      adv[n++] = 2; adv[n++] = 0x01; adv[n++] = 0x06;
      adv[n++] = 1 + 2 + 1 + 1 + 25; adv[n++] = 0x16; adv[n++] = 0xFA; adv[n++] = 0xFF; adv[n++] = 0x0D; adv[n++] = 0x01;
      memcpy(adv + n, msg, 25); n += 25;
    };
    uint8_t m[25] = {};
    m[0] = 0x02; m[1] = 0x12; memcpy(m + 2, "SQUACH1234567890ABCD", 20);
    frame(m);
    RemoteId r;
    CHECK(ridFromBle(adv, n, r) && r.haveBasic && !strcmp(r.serial, "SQUACH1234567890ABCD") && r.uaType == 2);
    CHECK(!strcmp(uaTypeName(r.uaType), "quad"));
    CHECK(bleOf(adv, n).kind == K_DRONE);
    memset(m, 0, 25); m[0] = 0x12; put32(m + 5, (int32_t)(36.85 * 1e7)); put32(m + 9, (int32_t)(-76.29 * 1e7));
    m[15] = (uint8_t)((2000 + 60) & 0xFF); m[16] = (uint8_t)((2000 + 60) >> 8);   // (alt + 1000) * 2 = 2060 -> 30 m
    frame(m);
    CHECK(ridFromBle(adv, n, r) && r.haveLoc && fabsf(r.lat - 36.85f) < 1e-4 && fabsf(r.lon + 76.29f) < 1e-4 && fabsf(r.altM - 30.0f) < 0.6f);
    memset(m, 0, 25); m[0] = 0x42; put32(m + 2, (int32_t)(36.86 * 1e7)); put32(m + 6, (int32_t)(-76.30 * 1e7));
    frame(m);
    CHECK(ridFromBle(adv, n, r) && r.haveOperator && r.haveBasic && r.haveLoc && fabsf(r.opLat - 36.86f) < 1e-4);
    // 0,0 is "unknown", not off Africa
    RemoteId z;
    memset(m, 0, 25); m[0] = 0x12;
    frame(m);
    ridFromBle(adv, n, z);
    CHECK(!z.haveLoc);
    // the wrong application code isn't Remote ID
    adv[7] = 0x0C;
    RemoteId w;
    CHECK(!ridFromBle(adv, n, w) && !bleOf(adv, n).hit());
    // the WiFi beacon form: a pack of two after the SSID element
    uint8_t ies[96]; size_t k = 0;
    ies[k++] = 0; ies[k++] = 4; memcpy(ies + k, "RID1", 4); k += 4;
    ies[k++] = 221; ies[k++] = 3 + 1 + 1 + 3 + 2 * 25;
    ies[k++] = 0xFA; ies[k++] = 0x0B; ies[k++] = 0xBC; ies[k++] = 0x0D; ies[k++] = 0x05;
    ies[k++] = 0xF2; ies[k++] = 25; ies[k++] = 2;
    memset(ies + k, 0, 50);
    ies[k] = 0x02; ies[k + 1] = 0x12; memcpy(ies + k + 2, "BEACONDRONE-7", 13);
    ies[k + 25] = 0x12; put32(ies + k + 25 + 5, (int32_t)(51.5 * 1e7)); put32(ies + k + 25 + 9, (int32_t)(-0.12 * 1e7));
    k += 50;
    RemoteId b;
    CHECK(ridFromBeacon(ies, k, b) && b.haveBasic && !strcmp(b.serial, "BEACONDRONE-7") && b.haveLoc && fabsf(b.lat - 51.5f) < 1e-4);
    RemoteId c;
    CHECK(!ridFromBeacon(ies, k - 10, c));                              // cut short by the frame
  }

  // ---- Remote ID, in frames built by the standard's own library (rid_frames.h)
  {
    auto made = [](const RemoteId& r) {
      return r.haveBasic && r.idType == 1 && !strcmp(r.serial, "TEST0SERIAL0001") && r.uaType == 2 && r.haveLoc && fabs(r.lat - 36.8501234) < 1e-5 &&
             fabs(r.lon + 76.2901234) < 1e-5 && r.status == 2 && r.haveAlt && fabsf(r.altM - 84.5f) < 0.01f && r.haveHeight && r.heightM == 60 &&
             r.heightGround && r.haveSpeed && r.speedMs == 12.5f && r.haveDir && r.dir == 215 && r.haveOperator && r.opType == 1 && fabs(r.opLat - 36.849) < 1e-5;
    };
    bool dji = false;
    RemoteId a, n;
    CHECK(ridFromFrame(RID_BEACON, sizeof RID_BEACON, a, &dji) && made(a) && !dji);
    CHECK(ridFromFrame(RID_NAN, sizeof RID_NAN, n) && made(n));
    RemoteId y;
    CHECK(!ridFromFrame(RID_NAN_SYNC, sizeof RID_NAN_SYNC, y));           // only says the service is there
    // cut short anywhere: never read past the end, never a made-up drone
    for (int l = 0; l < (int)sizeof RID_NAN; l++) { uint8_t* c = new uint8_t[l + 1]; memcpy(c, RID_NAN, l); RemoteId r; ridFromFrame(c, l, r); CHECK(!r.haveLoc || fabs(r.lat - 36.8501234) < 1e-5); delete[] c; }
    for (int l = 0; l < (int)sizeof RID_BEACON; l++) { uint8_t* c = new uint8_t[l + 1]; memcpy(c, RID_BEACON, l); RemoteId r; ridFromFrame(c, l, r); CHECK(!r.haveLoc || fabs(r.lat - 36.8501234) < 1e-5); delete[] c; }
    // "not known" is never shown as a number: -1000 m, 255 (63 m/s), 361 degrees
    RemoteId b;
    CHECK(ridMessage(RID_LOC_BARE, b) && b.haveLoc && !b.haveAlt && !b.haveHeight && !b.haveSpeed && !b.haveDir);
    RemoteId f;
    CHECK(ridMessage(RID_LOC_FAST, f) && f.haveSpeed && fabsf(f.speedMs - 100) < 0.5f && f.dir == 10);
    RemoteId t;
    CHECK(ridMessage(RID_TAKEOFF, t) && t.haveOperator && !strcmp(ridPilotName(t.opType), "took off at") && !strcmp(ridPilotName(1), "pilot at"));
    // adding up: an empty location doesn't rub out a good one, the serial beats a session id
    RemoteId sum = a, none;
    ridAbsorb(sum, none); CHECK(made(sum));
    RemoteId sess; sess.haveBasic = true; sess.idType = 4; strcpy(sess.serial, "01AA");
    ridAbsorb(sum, sess); CHECK(sum.idType == 1);
    // a place that isn't on Earth is no place
    uint8_t m[25] = {0x12}; m[8] = 0x7F; m[12] = 0x01;
    RemoteId bad; ridMessage(m, bad); CHECK(!bad.haveLoc);
    // DJI's own, laid out as Kismet reads it
    uint8_t d[7 + 29] = {0x26, 0x37, 0x12, 0x58, 0x62, 0x13, 0x10, 2, 1, 0, 0x61, 0};
    memcpy(d + 12, "TESTDJISERIAL016", 16);
    const int32_t lo = (int32_t)lround(-76.29 * 174532.925), la = (int32_t)lround(36.85 * 174532.925);
    memcpy(d + 28, &lo, 4); memcpy(d + 32, &la, 4);
    RemoteId j;
    CHECK(djiDroneId(d, sizeof d, j) && !strcmp(j.serial, "TESTDJISERIAL016") && fabs(j.lat - 36.85) < 1e-4 && fabs(j.lon + 76.29) < 1e-4 && j.status == 2);
    d[10] = 0x00; RemoteId k;
    CHECK(djiDroneId(d, sizeof d, k) && !k.haveLoc && !k.haveBasic);      // it says neither is valid
    d[3] = 0x59; CHECK(!djiDroneId(d, sizeof d, k));
  }

  // ---- Pwnagotchi
  {
    static uint8_t f[600];
    auto build = [&](const char* body, size_t n) { memset(f, 0xAA, sizeof f); memcpy(f + 36, body, n); return 36 + n; };
    static const char REAL[] = "\xde\xfa{\"epoch\":41,\"face\":\"(^-^)\",\"identity\":\"a1b2c3\","
                               "\"name\":\"pwnimus\",\"policy\":{\"deauth\":true},\"pwnd_run\":2,"
                               "\"pwnd_tot\":137,\"session_id\":\"de:ad:be:ef\",\"uptime\":90210,\"version\":\"1.5.5\"}";
    char name[33] = "";
    size_t len = build(REAL, sizeof REAL - 1);
    CHECK(pwnagotchi(f, len, name, sizeof name) && !strcmp(name, "pwnimus"));
    static const char NOTOT[] = "\xde\x0c{\"name\":\"x\"}";
    len = build(NOTOT, sizeof NOTOT - 1);
    CHECK(!pwnagotchi(f, len, name, sizeof name));
    static const char CTRL[] = "\xde\x1b{\"pwnd_tot\":1,\"name\":\"a\x01" "b\"}";
    len = build(CTRL, sizeof CTRL - 1);
    CHECK(!pwnagotchi(f, len, name, sizeof name));
    CHECK(!pwnagotchi(nullptr, 100, name, sizeof name) && !pwnagotchi(f, 30, name, sizeof name));
  }

  // ---- deauth floods
  {
    Deauth d;
    const uint8_t a[6] = {1, 2, 3, 4, 5, 6};
    bool fired = false;
    for (int i = 0; i < 11; i++) fired |= d.frame(a, false, 1000 + i * 100);
    CHECK(!fired);                                                      // 11 in a window: not yet
    uint8_t who[6] = {}, burst = 0;
    CHECK(d.frame(a, false, 2200, who, &burst) && !memcmp(who, a, 6) && burst == 12);
    CHECK(!d.frame(a, false, 2300));                                    // quiet for 15 s after
    Deauth e;
    for (int i = 0; i < 5; i++) e.frame(a, true, 1000 + i);
    CHECK(e.frame(a, true, 1006));                                      // 6 to broadcast
    Deauth s;                                                           // a slow trickle isn't a flood
    bool any = false;
    for (int i = 0; i < 40; i++) any |= s.frame(a, false, 1000 + i * 1000);
    CHECK(!any);
    Deauth all;                                                         // "deauth all": many spoofed senders
    any = false;
    for (int i = 0; i < 24; i++) { uint8_t m[6] = {9, 9, 9, 9, 9, (uint8_t)i}; any |= all.frame(m, true, 5000 + i * 10); }
    CHECK(any);
  }

  // ---- evil twins
  {
    Twins t;
    const uint8_t home[6] = {0xAC, 0x84, 0xC6, 1, 1, 1}, other[6] = {0x02, 0x13, 0x37, 2, 2, 2};
    const uint8_t sameMaker[6] = {0xAC, 0x84, 0xC6, 9, 9, 9};
    CHECK(!t.beacon(home, "CoffeeShop", true));
    CHECK(!t.beacon(home, "CoffeeShop", true));                         // the same AP again
    CHECK(!t.beacon(sameMaker, "CoffeeShop", false));                   // a mesh node of the same maker
    uint8_t first[6] = {};
    CHECK(t.beacon(other, "CoffeeShop", false, first) && !memcmp(first, home, 6));   // another maker, open: a twin
    Twins u;
    u.beacon(home, "Net", true);
    CHECK(!u.beacon(other, "Net", true));                               // two makers, both secured: quiet
    CHECK(!u.beacon(other, "", false));                                 // hidden networks: nothing to compare
  }

  // ---- skimmers
  {
    CHECK(skimmerName("HC-08") && skimmerName("hm-10") && skimmerName("JDY-08") && skimmerName("MLT-BT05") && skimmerName("CC41-A"));
    CHECK(!skimmerName("HC-0") && !skimmerName("Bose QC") && !skimmerName("") && !skimmerName(nullptr));
    CHECK(skimmerSsid("ESP_1A2B3C") && skimmerSsid("AI-THINKER_ABCDEF") && !skimmerSsid("ESP_HOME") && !skimmerSsid("ESP_1A2B3"));
    CHECK(bySsid("ESP_A1B2C3").kind == K_SKIMMER && bySsid("ESP_A1B2C3").conf == C_LOW);
    static const uint8_t HM10[] = {0x02, 0x01, 0x06, 0x03, 0x02, 0xE0, 0xFF, 0x07, 0x09, 'H','M','S','o','f','t'};
    Match m = bleOf(HM10, sizeof HM10);
    CHECK(m.kind == K_SKIMMER && m.conf == C_MED && !strcmp(m.label, "serial module (UART)"));
    static const uint8_t UART_ONLY[] = {0x03, 0x03, 0xE0, 0xFF};
    m = bleOf(UART_ONLY, sizeof UART_ONLY);
    CHECK(m.kind == K_SKIMMER && m.conf == C_LOW);
    uint8_t nus[18] = {0x11, 0x07};
    memcpy(nus + 2, NUS_UUID, 16);
    CHECK(!bleOf(nus, sizeof nus).hit());                                // every MeshCore radio sends this one
    static const uint8_t NAMED[] = {0x05, 0x09, 'B','T','0','5'};
    CHECK(bleOf(NAMED, sizeof NAMED).kind == K_SKIMMER);
    // a tracker or a Flipper that also has a UART is what it is first
    static const uint8_t FLIP_UART[] = {0x05, 0x03, 0x82, 0x30, 0xE0, 0xFF};
    CHECK(bleOf(FLIP_UART, sizeof FLIP_UART).kind == K_HACKER);
    CHECK(skimmerCloseness(-45) == CL_HERE && skimmerCloseness(-65) == CL_NEAR && skimmerCloseness(-85) == CL_FAR);
    CHECK(groupOf(K_SKIMMER) == G_SKIMMER && !strcmp(groupName(G_SKIMMER), "serial modules"));
  }

  // ---- following
  {
    // 36.85,-76.29 is Norfolk; 0.005 deg of latitude is ~556 m
    Trail t;
    t.add(36.850, -76.29, 1000);
    t.add(36.851, -76.29, 1060);                 // ~111 m on: the same place
    CHECK(t.n == 1);
    t.add(36.855, -76.29, 1300);                 // ~556 m: a second place
    CHECK(t.n == 2 && !following(K_TILE, 0, t));
    t.add(36.860, -76.29, 1700);                 // a third, 11.7 min after the first
    CHECK(t.n == 3 && following(K_TILE, 0, t) && following(K_SMARTTAG, F_AWAY, t) && !following(K_SMARTTAG, 0, t));
    CHECK(t.spreadM() > 1000 && t.spreadM() < 1200);
    CHECK(!following(K_AIRTAG, 0, t));            // an AirTag with its owner: the owner's business
    CHECK(following(K_AIRTAG, F_AWAY, t) && following(K_FINDHUB, F_AWAY, t));
    CHECK(!following(K_RING, F_AWAY, t));         // only trackers
    Trail q;                                      // two places, away, but only 3 minutes: not yet
    q.add(36.850, -76.29, 1000); q.add(36.860, -76.29, 1180);
    CHECK(!following(K_AIRTAG, F_AWAY, q));
    q.add(36.861, -76.29, 1300);                  // 5 min, still two places (this one's near the second)
    CHECK(q.n == 2 && following(K_AIRTAG, F_AWAY, q));
    Trail h;                                      // with you at home for an hour: one place, never "following"
    for (int i = 0; i < 60; i++) h.add(36.850 + (i % 3) * 0.0005, -76.29, 1000 + i * 60);
    CHECK(h.n == 1 && !following(K_TILE, F_AWAY, h));
    Trail nofix;                                  // no fix: time only
    nofix.heard(10); nofix.heard(4000);
    CHECK(nofix.n == 0 && nofix.spanS() == 3990 && !following(K_TILE, F_AWAY, nofix));
    CHECK(fabs(metresBetween(36.85, -76.29, 36.86, -76.29) - 1112) < 5);
  }

  if (fails) { printf("%d watch_core test(s) failed\n", fails); return 1; }
  printf("all watch_core tests passed\n");
  return 0;
}
