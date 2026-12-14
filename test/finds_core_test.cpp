// Host tests for reading a drive's WiGLE CSV back (src/finds_core.h): rows written by
// wigle_core.h, one entry per address, the strongest reading kept, open networks picked out,
// quoted names, a full table, and junk lines.
#include <cstdio>
#include <cstring>
#include <vector>
#include "wigle_core.h"
#include "finds_core.h"
using namespace findscore;
static int fails = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static std::vector<Find> store(64);
static uint16_t index_[128];

static void feed(Finds& t, const char* mac, const char* name, uint8_t auth, int ch, int rssi, double la, double lo,
                 bool ble = false, int mfgr = -1, const char* when = "2026-12-14 15:31:02") {
  char line[256];
  wiglecore::row(line, sizeof line, mac, name, ble ? wiglecore::BLE_CAPS : wiglecore::authString(auth), when, ble ? 0 : ch,
                 ble ? 0 : wiglecore::wifiFreqMHz(ch), rssi, la, lo, 600, 12.5f, mfgr, ble);
  t.line(line);
}

int main() {
  // security from the capabilities
  CHECK(secOf("[ESS]") == OPEN);
  CHECK(secOf(wiglecore::authString(wiglecore::AUTH_WEP)) == WEP);
  CHECK(secOf(wiglecore::authString(wiglecore::AUTH_WPA_PSK)) == WPA);
  CHECK(secOf(wiglecore::authString(wiglecore::AUTH_WPA2_PSK)) == WPA2);
  CHECK(secOf(wiglecore::authString(wiglecore::AUTH_WPA_WPA2_PSK)) == WPA2);
  CHECK(secOf(wiglecore::authString(wiglecore::AUTH_WPA2_WPA3_PSK)) == WPA2_3);
  CHECK(secOf(wiglecore::authString(wiglecore::AUTH_WPA3_PSK)) == WPA3);
  CHECK(secOf(wiglecore::authString(wiglecore::AUTH_WPA2_ENTERPRISE)) == ENTERPRISE);
  CHECK(secOf(wiglecore::BLE_CAPS) == NONE);

  int64_t e = 0;
  CHECK(epochOf("1970-01-01 00:00:00", e) && e == 0);
  CHECK(epochOf("2026-12-14 15:31:02", e) && e == 1797262262LL);
  CHECK(epochOf("2024-02-29 12:00:00", e) && e == 1709208000LL);
  CHECK(!epochOf("", e) && !epochOf("2026-13-01 00:00:00", e));

  // quoted fields with commas and doubled quotes
  {
    char s[] = "aa:bb:cc:dd:ee:01,\"Joe's, \"\"free\"\" wifi\",[ESS],2026-12-14 15:31:02,6,2437,-70,1,2,3,4,,,WIFI\r\n";
    char* f[14];
    CHECK(split(s, f, 14) == 14);
    CHECK(!strcmp(f[1], "Joe's, \"free\" wifi"));
    CHECK(!strcmp(f[2], "[ESS]"));
    CHECK(!strcmp(f[13], "WIFI"));
  }

  Finds t;
  t.begin(store.data(), 64, index_, 128);
  char pre[300];
  wiglecore::preHeader(pre, sizeof pre, "0.3.3", "v4.4");
  CHECK(!t.line(pre));
  char hdr[200];
  snprintf(hdr, sizeof hdr, "%s\n", wiglecore::HEADER);
  CHECK(!t.line(hdr));

  feed(t, "aa:bb:cc:dd:ee:01", "Coffee, Free", wiglecore::AUTH_OPEN, 6, -80, 47.1, -117.1);
  feed(t, "aa:bb:cc:dd:ee:01", "Coffee, Free", wiglecore::AUTH_OPEN, 6, -55, 47.2, -117.2, false, -1, "2026-12-14 15:40:00");
  feed(t, "aa:bb:cc:dd:ee:01", "Coffee, Free", wiglecore::AUTH_OPEN, 6, -70, 47.3, -117.3);
  feed(t, "aa:bb:cc:dd:ee:02", "", wiglecore::AUTH_WPA2_PSK, 11, -60, 47.0, -117.0);   // hidden
  feed(t, "aa:bb:cc:dd:ee:03", "Home", wiglecore::AUTH_WPA2_WPA3_PSK, 1, -40, 47.0, -117.0);
  feed(t, "aa:bb:cc:dd:ee:04", "Library", wiglecore::AUTH_OPEN, 1, -90, 47.0, -117.0);
  feed(t, "11:22:33:44:55:66", "", 0, 0, -75, 47.0, -117.0, true, 76);              // an Apple device, no name
  feed(t, "11:22:33:44:55:66", "", 0, 0, -65, 47.5, -117.5, true, 76);
  feed(t, "aa:bb:cc:dd:ee:01", "", 0, 0, -50, 47.0, -117.0, true, -1);               // same address on Bluetooth: its own entry
  char junk[] = "not,a,row\n";
  t.line(junk);
  char badmac[] = "zz:bb:cc:dd:ee:01,x,[ESS],2026-12-14 15:31:02,6,2437,-70,1,2,3,4,,,WIFI\n";
  t.line(badmac);

  CHECK(t.rows == 9);
  CHECK(t.bad == 2);
  CHECK(t.n == 6);
  CHECK(t.wifi == 4);
  CHECK(t.open == 2);
  CHECK(t.ble == 2);
  uint8_t m1[6] = {0xaa, 0xbb, 0xcc, 0xdd, 0xee, 0x01};
  Find* c = t.lookup(m1, WIFI, false);
  CHECK(c && !strcmp(c->name, "Coffee, Free"));
  CHECK(c && c->best == -55 && c->rows == 3 && c->ch == 6);
  CHECK(c && c->lat > 47.19f && c->lat < 47.21f);                  // where it was strongest
  CHECK(c && !strcmp(c->first, "2026-12-14 15:31:02"));             // the first row's time
  CHECK(c && c->sec == OPEN);
  uint8_t mb[6] = {0x11, 0x22, 0x33, 0x44, 0x55, 0x66};
  Find* b = t.lookup(mb, BLE, false);
  CHECK(b && b->mfgr == 76 && b->best == -65 && b->rows == 2 && b->sec == NONE);
  CHECK(t.lookup(m1, BLE, false) != nullptr);

  uint16_t out[64];
  uint32_t k = build(t, L_WIFI, out, 64);
  CHECK(k == 4);
  CHECK(!strcmp(t.f[out[0]].name, "Home"));                          // strongest first
  CHECK(!strcmp(t.f[out[3]].name, "Library"));
  k = build(t, L_OPEN, out, 64);
  CHECK(k == 2 && !strcmp(t.f[out[0]].name, "Coffee, Free") && !strcmp(t.f[out[1]].name, "Library"));
  k = build(t, L_BLE, out, 64);
  CHECK(k == 2 && t.f[out[0]].best == -50);

  // a full table: rows still counted, the rest dropped and said
  Find small[3];
  uint16_t sidx[8];
  Finds s;
  s.begin(small, 3, sidx, 8);
  char mac[18];
  for (int i = 0; i < 5; i++) { snprintf(mac, sizeof mac, "00:00:00:00:00:%02x", i); feed(s, mac, "n", wiglecore::AUTH_OPEN, 6, -70, 1, 1); }
  feed(s, "00:00:00:00:00:00", "n", wiglecore::AUTH_OPEN, 6, -40, 1, 1);        // one already in: still merged
  CHECK(s.n == 3 && s.full == 2 && s.rows == 6);
  CHECK(s.f[0].best == -40);

  if (fails) { printf("%d failed\n", fails); return 1; }
  printf("all finds_core tests passed\n");
  return 0;
}
